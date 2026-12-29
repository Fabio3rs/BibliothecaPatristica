export module pdfocr.ocr.kg_index;
import std;
import nlohmann_json;
import pdfocr.ocr.cache_digest;
import pdfocr.ocr.kg_contract;
import pdfocr.ocr.kg_provider;
import pdfocr.ocr.kg_reconcile;
import pdfocr.ocr.kg_single;
import pdfocr.ocr.kg_unicode;

namespace pdfocr::ocr::kg {
namespace indexing {
using J = nlohmann::json;
using S = std::string;
using IdSet = std::set<S>;
using Map = std::map<S, const J *>;

void require(bool ok, const S &reason) {
    if (!ok) {
        throw std::invalid_argument(reason);
    }
}

J payload(const J &request) {
    return parse_json(request.at("body")
                          .at("messages")
                          .at(1)
                          .at("content")
                          .get_ref<const S &>());
}

Map by_id(const J &items) {
    Map ids;
    for (const auto &item : items) {
        const auto id = item.at("id").get<S>();
        require(ids.emplace(id, &item).second, "ID duplicado: " + id);
    }
    return ids;
}

// Closed KG contracts, including nullable IDs and alternative evidence forms.
void shape(const J &value, const J &schema, const S &path) {
    if (schema.contains("const")) {
        require(value == schema.at("const"), path + ": contrato incompatível");
        return;
    }
    if (schema.contains("anyOf")) {
        for (const auto &option : schema.at("anyOf")) {
            try {
                shape(value, option, path);
                return;
            } catch (const std::invalid_argument &) {
                // A different branch can still match.
            }
        }
        throw std::invalid_argument(path + ": nenhuma alternativa válida");
    }
    const auto &type = schema.at("type");
    if (type == "null") {
        require(value.is_null(), path + ": esperado null");
    } else if (type == "integer") {
        require(value.is_number_integer(), path + ": esperado inteiro");
    } else if (type == "object") {
        const auto &properties = schema.at("properties");
        require(value.is_object(), path + ": esperado objeto");
        for (auto it = properties.begin(); it != properties.end(); ++it) {
            require(value.contains(it.key()), path + ": falta " + it.key());
            shape(value.at(it.key()), it.value(), path + "." + it.key());
        }
        require(properties.size() == value.size(),
                path + ": campos adicionais");
    } else if (type == "array") {
        require(value.is_array() &&
                    value.size() >= schema.at("minItems").get<std::size_t>(),
                path + ": lista ausente ou curta");
        IdSet seen;
        for (std::size_t i = 0; i < value.size(); ++i) {
            const auto &item = value.at(i);
            require(seen.insert(item.dump()).second,
                    path + ": valor duplicado");
            shape(item, schema.at("items"), std::format("{}[{}]", path, i));
        }
    } else {
        require(type == "string" && value.is_string(),
                path + ": esperada string");
        const auto &text = value.get_ref<const S &>();
        require(!blank(text) && !corrupt(text), path + ": texto inválido");
        if (schema.contains("enum")) {
            const auto &values = schema.at("enum");
            require(std::ranges::find(values, value) != values.end(),
                    path + ": valor fora do contrato");
        }
    }
}

IdSet focus_ids(const J &input) {
    const auto args = by_id(input.at("arguments"));
    IdSet ids;
    if (input.contains("focus_argument_ids")) {
        for (const auto &id : input.at("focus_argument_ids")) {
            const auto key = id.get<S>();
            require(args.contains(key) && ids.insert(key).second,
                    "Argumento ausente ou repetido: " + key);
        }
    } else {
        for (const auto &[id, item] : args) {
            ids.insert(id);
        }
    }
    require(!ids.empty(), "Nenhum argumento disponível para indexar");
    return ids;
}

J make_input(const J &record, const J &reconciled, const J &bounds,
             const std::vector<S> &focus) {
    auto original = payload(record.at("request"));
    const auto &ex = reconciled.at("extraction");
    const auto &pending = reconciled.at("summary").at("pending");
    const auto excluded = pending.get<IdSet>();
    J evidence = J::array();
    for (const auto &ev : ex.at("evidence")) {
        if (!excluded.contains(ev.at("id").get<S>())) {
            evidence.push_back(ev);
        }
    }
    J input = {
        {"blocks", std::move(original.at("blocks"))},
        {"arguments", ex.at("arguments")},
        {"concepts", ex.at("concepts")},
        {"evidence", std::move(evidence)},
        {"unresolved_evidence_ids", pending},
        {"reference_candidates", J::array()},
        {"response_schema",
         parse_json(read_kg_input(
             "tools/knowledge_graph/schemas/kg-work-index-v1.schema.json"))}};
    if (!focus.empty()) {
        input["focus_argument_ids"] = focus;
    }
    focus_ids(input);
    if (!bounds.is_null()) {
        require(bounds.at("schema_version") == "kg-boundaries-v1" &&
                    bounds.at("manifest") == record.at("prompt").at("manifest"),
                "Manifesto de fronteiras divergente");
        const auto blocks = by_id(input.at("blocks"));
        auto &refs = input.at("reference_candidates");
        for (const auto &ref : bounds.at("cross_references").at("scripture")) {
            const auto locator = ref.at("locator").get<S>();
            // An isolated section can be a subset of the boundaries report.
            if (!blocks.contains(locator)) {
                require(record.at("prompt").at("isolated").get<bool>(),
                        "Bloco bíblico fora da obra");
                continue;
            }
            const auto raw = ref.at("raw").get<S>();
            const auto &text =
                blocks.at(locator)->at("text").get_ref<const S &>();
            auto start = text.find(raw);
            require(!blank(raw) && start != S::npos &&
                        text.find(raw, start + 1) == S::npos,
                    "Referência ausente ou ambígua: " + locator);
            refs.push_back({{"id", std::format("R{}", refs.size() + 1)},
                            {"locator", locator},
                            {"raw", raw}});
        }
    }
    return input;
}

struct Span {
    S locator;
    std::size_t start, end;
    bool overlaps(const Span &other) const {
        return locator == other.locator && start < other.end &&
               other.start < end;
    }
};

class Audit {
    const J &input;
    const J &answer;
    Map blocks, arguments, refs, entities, issues, evidence;
    IdSet focus, reserved;
    std::map<S, Span> positions;
    J matches = J::array(), review = J::array();

    void reserve(const S &id) {
        require(reserved.insert(id).second, "ID em colisão: " + id);
    }
    void locate(const J &item, bool extra) {
        const auto id = item.at("id").get<S>();
        const auto locator = item.at("locator").get<S>();
        require(blocks.contains(locator), "Bloco desconhecido: " + locator);
        const auto &text = blocks.at(locator)->at("text").get_ref<const S &>();
        const auto &quote = item.at("quote").get_ref<const S &>();
        const auto start = text.find(quote);
        require(start != S::npos && text.find(quote, start + 1) == S::npos,
                "Citação ausente ou ambígua: " + id);
        const auto end = start + quote.size();
        const auto cuts = grapheme_boundaries(text);
        require(cuts.at(start) && cuts.at(end), "Grafema parcial: " + id);
        positions.emplace(id, Span{locator, start, end});
        if (extra) {
            const auto at = locator.rfind('@');
            require(at != S::npos, "Localizador sem base UTF-8");
            const auto base = std::stoull(locator.substr(at + 1));
            matches.push_back({{"evidence_id", id},
                               {"locator", locator},
                               {"prepared_block",
                                {{"locator", locator.substr(0, at)},
                                 {"start_byte", base + start},
                                 {"end_byte", base + end}}}});
        }
    }
    void check_refs(const J &ids, const Map &allowed) const {
        for (const auto &id : ids) {
            const auto key = id.get<S>();
            require(allowed.contains(key),
                    "Referência ausente ou pendente: " + key);
        }
    }
    void terms(const J &item, const char *field, J &report) const {
        const auto &ids = item.at("evidence_ids");
        check_refs(ids, evidence);
        for (const auto &term : item.at(field)) {
            const auto word = term.get<S>();
            auto contains = [&](const J &source, const char *key) {
                return source.at(key).get_ref<const S &>().contains(word);
            };
            if (std::ranges::any_of(ids, [&](const J &id) {
                    return contains(*evidence.at(id.get<S>()), "quote");
                })) {
                continue;
            }
            J candidates = J::array(), locators = J::array();
            for (const auto &[id, ev] : evidence) {
                if (contains(*ev, "quote")) {
                    candidates.push_back(id);
                }
            }
            for (const auto &[id, block] : blocks) {
                if (contains(*block, "text")) {
                    locators.push_back(id);
                }
            }
            const auto id = item.at("id").get<S>();
            report["errors"].push_back(id +
                                       ": Termo sem apoio literal: " + word);
            report["unsupported_terms"].push_back(
                {{"id", id},
                 {"field", field},
                 {"term", word},
                 {"evidence_ids", ids},
                 {"candidate_evidence_ids", candidates},
                 {"candidate_blocks", locators}});
        }
    }
    void actor(const S &id) const {
        require(entities.contains(id), "Entidade desconhecida: " + id);
        const auto &kind = entities.at(id)->at("kind");
        require(kind == "PERSON" || kind == "GROUP",
                "Titular ou apresentador inválido: " + id);
    }
    void entry(const J &item) {
        const auto arg = item.at("argument_id").get<S>();
        check_refs(item.at("issue_ids"), issues);
        check_refs(item.at("discussed_entity_ids"), entities);
        for (const auto &id : item.at("holder_ids")) {
            actor(id.get<S>());
        }
        const auto &presenter = item.at("presenter_id");
        if (!presenter.is_null()) {
            actor(presenter.get<S>());
        }
        const auto &support = item.at("attribution_evidence_ids");
        check_refs(support, evidence);
        require((presenter.is_null() && item.at("holder_ids").empty()) ||
                    !support.empty(),
                "Atribuição sem evidência: " + arg);
        if (item.at("issue_ids").empty() || item.at("holder_ids").empty() ||
            presenter.is_null()) {
            require(!answer.at("warnings").empty(),
                    "Atribuição ou questão incompleta sem aviso: " + arg);
            review.push_back("incomplete_entry:" + arg);
        }
    }
    void reference(const J &ref) {
        const auto id = ref.at("reference_id").get<S>();
        require(refs.contains(id), "Referência bíblica desconhecida: " + id);
        const auto &candidate = *refs.at(id);
        const auto &ids = ref.at("evidence_ids");
        check_refs(ids, evidence);
        require(std::ranges::any_of(
                    ids,
                    [&](const J &ev) {
                        const auto &source = *evidence.at(ev.get<S>());
                        return source.at("locator") ==
                                   candidate.at("locator") &&
                               source.at("quote").get_ref<const S &>().contains(
                                   candidate.at("raw").get<S>());
                    }),
                "Referência sem citação literal no trecho: " + id);
    }
    void link(const J &item, const J *sides, std::size_t index, J &report) {
        const auto a = item.at("source").get<S>(),
                   b = item.at("target").get<S>();
        require(a != b && focus.contains(a) && focus.contains(b),
                "Vínculo reflexivo ou fora do foco: " + a + " → " + b);
        const auto &ids = item.at("evidence_ids");
        check_refs(ids, evidence);
        for (const auto *side : {"source", "target"}) {
            const auto arg = item.at(side).get<S>();
            // v1 has only the union. v2 retains the evidence IDs for each side.
            const auto &own = sides ? sides->at(index).at(side) : ids;
            const auto &support = arguments.at(arg)->at("evidence_ids");
            bool overlap = false;
            J nearest = nullptr;
            for (const auto &id : support) {
                auto it = positions.find(id.get<S>());
                if (it == positions.end()) {
                    continue;
                }
                const auto &span = it->second;
                for (const auto &ev : own) {
                    const auto &anchor = positions.at(ev.get<S>());
                    if (anchor.locator != span.locator) {
                        continue;
                    }
                    const bool hit = span.overlaps(anchor);
                    const auto gap = hit ? 0
                                         : std::max(span.start, anchor.start) -
                                               std::min(span.end, anchor.end);
                    if (nearest.is_null() || (!overlap && hit) ||
                        gap < nearest.at("gap_bytes").get<std::size_t>()) {
                        nearest = {{"id", id}, {"gap_bytes", gap}};
                    }
                    overlap = overlap || hit;
                }
            }
            if (sides) {
                report["endpoints"].push_back({{"link", index},
                                               {"source", a},
                                               {"target", b},
                                               {"side", side},
                                               {"argument", arg},
                                               {"evidence_ids", own},
                                               {"overlap", overlap},
                                               {"nearest", nearest}});
            }
            if (!overlap) {
                report["errors"].push_back(
                    a + " → " + b + " (" + side +
                    "): Vínculo sem evidência sobreposta ao argumento: " + arg);
            }
        }
        if (item.at("grounding") == "inferred") {
            review.push_back("inferred:" + a + ":" +
                             item.at("predicate").get<S>() + ":" + b);
        }
    }

  public:
    Audit(const J &src, const J &result)
        : input(src), answer(result), blocks(by_id(src.at("blocks"))),
          arguments(by_id(src.at("arguments"))),
          refs(by_id(src.at("reference_candidates"))),
          entities(by_id(result.at("entities"))),
          issues(by_id(result.at("issues"))),
          evidence(by_id(src.at("evidence"))), focus(focus_ids(src)) {}
    void run(J &report, const J *sides) {
        for (const auto &id : input.at("unresolved_evidence_ids")) {
            reserve(id.get<S>());
        }
        for (const auto &field : {"blocks", "concepts", "arguments",
                                  "reference_candidates", "evidence"}) {
            for (const auto &item : input.at(field)) {
                reserve(item.at("id").get<S>());
            }
        }
        for (const auto &[id, item] : evidence) {
            locate(*item, false);
        }
        for (const auto &ev : answer.at("extra_evidence")) {
            auto id = ev.at("id").get<S>();
            reserve(id);
            locate(ev, true);
            evidence.emplace(id, &ev);
        }
        for (const auto &[id, item] : entities) {
            reserve(id);
            terms(*item, "forms", report);
        }
        for (const auto &[id, item] : issues) {
            reserve(id);
            terms(*item, "source_terms", report);
        }
        auto missing = focus;
        for (const auto &item : answer.at("entries")) {
            auto id = item.at("argument_id").get<S>();
            require(missing.erase(id) == 1,
                    "Argumento repetido ou fora do foco: " + id);
            try {
                entry(item);
            } catch (const std::invalid_argument &e) {
                report["errors"].push_back(id + ": " + e.what());
            }
            for (const auto &ref : item.at("references")) {
                try {
                    reference(ref);
                } catch (const std::invalid_argument &e) {
                    report["errors"].push_back(id + " [" +
                                               ref.at("reference_id").get<S>() +
                                               "]: " + e.what());
                }
            }
        }
        if (!missing.empty()) {
            throw std::invalid_argument("Argumento omitido: " +
                                        *missing.begin());
        }
        if (sides) {
            report["endpoints"] = J::array();
        }
        for (std::size_t i = 0; i < answer.at("links").size(); ++i) {
            const auto &item = answer.at("links").at(i);
            try {
                link(item, sides, i, report);
            } catch (const std::invalid_argument &e) {
                report["errors"].push_back(
                    std::format("{} → {}: {}", item.at("source").get<S>(),
                                item.at("target").get<S>(), e.what()));
            }
        }
        report["extra_evidence_matches"] = std::move(matches);
        report["review"] = std::move(review);
    }
};
} // namespace indexing

// Closed KG schemas with the same restricted vocabulary as the work index.
export void check_kg_shape(const nlohmann::json &value,
                           const nlohmann::json &schema) {
    indexing::shape(value, schema, "$");
}

export nlohmann::json prepare_index(const ProviderConfig &config,
                                    const nlohmann::json &record,
                                    const nlohmann::json &bounds,
                                    const std::vector<std::string> &focus,
                                    const std::string &mode) {
    using namespace indexing;
    auto reconciled = reconcile_work(record);
    auto input = make_input(record, reconciled, bounds, focus);
    const auto system =
        read_kg_input("tools/knowledge_graph/prompts/index_work_v1.system.txt");
    const auto user = input.dump();
    const auto &schema = input.at("response_schema");
    auto request =
        chat_request(config, system, user, schema, "kg_work_index_v1");
    J meta = {{"kind", "kg-work-index-v1"},
              {"source_run_id", record.at("run_id")},
              {"work_key", reconciled.at("work_key")},
              {"source_sha256", reconciled.at("source_sha256")},
              {"source_request_sha256", record.at("request_sha256")},
              {"raw_response_sha256", reconciled.at("raw_response_sha256")},
              {"reconciliation", reconciled.at("summary")},
              {"policy", reconciled.at("policy")},
              {"focus_argument_ids", focus_ids(input)},
              {"system_sha256", sha256_hex(system)},
              {"user_sha256", sha256_hex(user)},
              {"schema_sha256", sha256_hex(schema.dump())}};
    return {{"mode", mode},
            {"prompt", std::move(meta)},
            {"request_sha256", sha256_hex(request.dump())},
            {"request", std::move(request)}};
}

export nlohmann::json validate_index(const nlohmann::json &request,
                                     const nlohmann::json &answer,
                                     bool truncated = false,
                                     const nlohmann::json *sides = nullptr) {
    using namespace indexing;
    J report = {{"valid", false},
                {"schema_valid", false},
                {"truncated", truncated},
                {"semantic_support", "not_evaluated"},
                {"publication_status", "candidate"},
                {"unsupported_terms", J::array()},
                {"errors", J::array()}};
    try {
        const auto input = payload(request);
        shape(answer, input.at("response_schema"), "$");
        report["schema_valid"] = true;
        Audit(input, answer).run(report, sides);
        report["valid"] = !truncated && report.at("errors").empty();
    } catch (const std::invalid_argument &e) {
        report["errors"].push_back(e.what());
    } catch (const J::exception &e) {
        report["errors"].push_back(e.what());
    }
    if (truncated) {
        report["errors"].push_back("provider_output_limit_reached");
    }
    return report;
}

export nlohmann::json evaluate_index(const nlohmann::json &request,
                                     const std::string &raw) {
    return decode_chat(request, raw, "index",
                       [&](const nlohmann::json &answer, bool truncated) {
                           return validate_index(request, answer, truncated);
                       });
}
} // namespace pdfocr::ocr::kg
