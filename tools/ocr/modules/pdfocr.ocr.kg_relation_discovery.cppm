export module pdfocr.ocr.kg_relation_discovery;
import std;
import nlohmann_json;
import pdfocr.ocr.cache_digest;
import pdfocr.ocr.kg_contract;
import pdfocr.ocr.kg_consolidation;
import pdfocr.ocr.kg_index;
import pdfocr.ocr.kg_single;
import pdfocr.ocr.kg_provider;
import pdfocr.ocr.kg_relation_judge;
import pdfocr.ocr.kg_volume;

namespace pdfocr::ocr::kg::discovery {
using J = nlohmann::json;
using S = std::string;
using N = std::size_t;
using Pair = std::pair<S, S>;

void require(bool ok, const S &message) {
    if (!ok) {
        throw std::invalid_argument(message);
    }
}
S str(const J &v) { return v.get<S>(); }
N tokens(const S &v) { return count_kg_tokens({v}).at(0); }
J input(const J &req) {
    return parse_json(str(req.at("body").at("messages").at(1).at("content")));
}
Pair key(S a, S b) {
    if (b < a) {
        std::swap(a, b);
    }
    return {a, b};
}
Pair key(const J &pair) {
    return key(str(pair.at("left")), str(pair.at("right")));
}
S section(const J &p) {
    auto arg = str(p.at("argument_id"));
    return arg.substr(0, arg.find(':'));
}
const J &contract(bool enhanced = false) {
    if (enhanced) {
        static const auto newer =
            parse_json(read_kg_input("tools/knowledge_graph/schemas/"
                                     "kg-relation-discovery-v1.1.schema.json"));
        return newer;
    }
    static const auto schema = parse_json(read_kg_input(
        "tools/knowledge_graph/schemas/kg-relation-discovery-v1.schema.json"));
    return schema;
}
S dimension(const S &pred) {
    static const std::map<S, std::set<S>> groups = {
        {"logical",
         {"EQUIVALENT", "CONTRADICTORY", "PARTIAL_AGREEMENT", "ENTAILS"}},
        {"argumentative", {"SUPPORTS", "OBJECTS_TO", "REFUTES", "QUALIFIES"}},
        {"discursive",
         {"REPLIES_TO", "INTERPRETS", "COMMENTS_ON", "QUOTES", "PARAPHRASES"}},
        {"attribution",
         {"CONFLICTING_ATTRIBUTION", "CORROBORATING_ATTRIBUTION",
          "DISPUTED_ATTRIBUTION"}},
        {"terminological",
         {"LEXICAL_PARALLEL", "CONTEXTUAL_EQUIVALENCE",
          "TERMINOLOGICAL_DIVERGENCE", "TRANSLATION_PARALLEL"}}};
    for (const auto &[name, preds] : groups) {
        if (preds.contains(pred)) {
            return name;
        }
    }
    throw std::invalid_argument("Predicado desconhecido: " + pred);
}
bool directed(const S &pred) {
    auto d = dimension(pred);
    return d == "argumentative" || d == "discursive" || pred == "ENTAILS" ||
           pred == "DISPUTED_ATTRIBUTION";
}

void check_decision(const J &data, const J &pair, const J &row, bool enhanced) {
    check_kg_shape(
        row, contract(enhanced).at("properties").at("decisions").at("items"));
    auto outcome = str(row.at("outcome"));
    require((outcome == "LINKED") == !row.at("relations").empty(),
            "Estado incompatível com relações");
    require(
        (outcome != "INSUFFICIENT_CONTEXT" && outcome != "POSITION_CONFLICT") ||
            !row.at("note").is_null(),
        "Falta nota de revisão");
    if (enhanced) {
        const auto &asks = row.at("context_requests");
        require(outcome != "INSUFFICIENT_CONTEXT" || !asks.empty(),
                "Solicitação de contexto ausente");
        for (const auto &ask : asks) {
            const auto &ids = data.at("positions")
                                  .at(str(pair.at(str(ask.at("side")))))
                                  .at("evidence_ids");
            require(std::ranges::find(ids, ask.at("evidence_id")) != ids.end(),
                    "Âncora de contexto incompatível");
        }
    }
    std::set<Pair> links;
    for (const auto &r : row.at("relations")) {
        auto pred = str(r.at("predicate"));
        const auto &from = r.at("from_position_id");
        require(directed(pred)
                    ? (from == pair.at("left") || from == pair.at("right"))
                    : from.is_null(),
                "Origem incompatível: " + pred);
        auto origin = from.dump();
        require(links.emplace(pred, origin).second,
                "Relação duplicada: " + pred);
        require(!(links.contains({"OBJECTS_TO", origin}) &&
                  links.contains({"REFUTES", origin})),
                "Objeção e refutação redundantes");
        for (auto side : {"left", "right"}) {
            const auto &pos = data.at("positions").at(str(pair.at(side)));
            for (const auto &id : r.at(S(side) + "_evidence_ids")) {
                const auto &ids = pos.at("evidence_ids");
                require(data.at("evidence").contains(str(id)) &&
                            std::find(ids.begin(), ids.end(), id) != ids.end(),
                        S(side) + " evidência incompatível: " + str(id));
            }
        }
    }
}

// Count IDs before accepting anything. A later duplicate invalidates both
// copies.
export J validate(const J &request, const J &answer, bool truncated = false) {
    auto data = input(request);
    const auto &pairs = data.at("pairs");
    J errors = J::array(), accepted = J::array(), retry = J::array();
    std::map<S, std::vector<const J *>> rows;
    const bool enhanced = data.contains("source_units");
    bool envelope = !truncated && answer.is_object() && answer.size() == 2 &&
                    answer.contains("schema_version") &&
                    answer.at("schema_version") ==
                        (enhanced ? "kg-relation-discovery-v1.1"
                                  : "kg-relation-discovery-v1") &&
                    answer.contains("decisions") &&
                    answer.at("decisions").is_array();
    if (!envelope) {
        errors.push_back(truncated ? "Resposta truncada"
                                   : "Envelope incompatível");
    } else {
        for (const auto &row : answer.at("decisions")) {
            if (!row.contains("pair_id") || !row.at("pair_id").is_string() ||
                !pairs.contains(str(row.at("pair_id")))) {
                errors.push_back("Decisão sem par conhecido");
                continue;
            }
            rows[str(row.at("pair_id"))].push_back(&row);
        }
    }
    for (auto it = pairs.begin(); it != pairs.end(); ++it) {
        auto &items = rows[it.key()];
        try {
            require(items.size() == 1,
                    items.empty() ? "Par omitido" : "Par duplicado");
            check_decision(data, it.value(), *items.front(), enhanced);
            accepted.push_back(*items.front());
        } catch (const std::exception &e) {
            retry.push_back(it.key());
            errors.push_back(it.key() + ": " + e.what());
        }
    }
    return {{"valid", errors.empty()},
            {"errors", errors},
            {"accepted", accepted},
            {"retry", retry}};
}

export J evaluate(const J &request, const S &raw) {
    auto result = decode_chat(request, raw, "discovery",
                              [&](const J &answer, bool truncated) {
                                  return validate(request, answer, truncated);
                              });
    if (!result.contains("validation")) {
        result["validation"] =
            validate(request, nullptr, result.at("status") == "truncated");
    }
    return result;
}

export struct Options {
    bool pilot = false, reverse = false, judge = false, enhanced = false;
    bool affected = false;
    N budget = 16000, max_pairs = 12, margin = 500;
    S issue, follow;
};

export struct Source {
    J data, positions = J::object(), entities = J::object();
    std::map<S, std::vector<S>> members;
    std::map<Pair, J> prior;
    S digest, request_digest;
    Source(const J &record) {
        const auto &req = record.at("request");
        require(sha256_hex(req.dump()) == str(record.at("request_sha256")),
                "Hash do pedido E2 divergente");
        data = input(req);
        require(data.at("compact") == false && !data.contains("focus"),
                "Informe E2 completo com citações");
        const auto &result = record.at("result"),
                   &answer = result.at("consolidation");
        auto check = consolidation::validate(
            req, answer, result.at("finish_reason") != "stop");
        require(check.at("valid") == true,
                "Consolidação inválida: " + check.at("errors").dump());
        if (result.contains("raw_response")) {
            auto decoded =
                consolidation::evaluate(req, str(result.at("raw_response")));
            require(decoded.contains("consolidation") &&
                        decoded.at("valid") == true &&
                        decoded.at("consolidation") == answer,
                    "Consolidação divergente do envelope salvo");
        }
        digest = sha256_hex(answer.dump());
        if (record.contains("revision")) {
            require(record.at("schema_version") == "kg-position-revision-v1" &&
                        str(record.at("revision").at("consolidation_sha256")) ==
                            digest,
                    "Hash da revisão E2-R divergente");
        }
        request_digest = str(record.at("request_sha256"));
        for (const auto &entity : answer.at("entities")) {
            entities[str(entity.at("id"))] = {{"label", entity.at("label")},
                                              {"type", entity.at("type")}};
        }
        for (const auto &p : answer.at("positions")) {
            auto id = str(p.at("id"));
            positions[id] = p;
            members[str(p.at("issue_id"))].push_back(id);
        }
        for (const auto &r : answer.at("relations")) {
            auto k = key(str(r.at("source")), str(r.at("target")));
            prior[k].push_back({{"id", r.at("id")},
                                {"predicate", r.at("predicate")},
                                {"source", r.at("source")},
                                {"target", r.at("target")}});
        }
    }
    J make(const J &issue, std::span<const Pair> keys, const Options &opt,
           const relation_judge::Context *context) const {
        J data_out = {{"work", data.at("work")},
                      {"positions", J::object()},
                      {"arguments", J::object()},
                      {"pairs", J::object()},
                      {"evidence", J::object()}};
        if (!opt.judge) {
            data_out["issue"] = {{"id", issue.at("id")},
                                 {"question", issue.at("question")},
                                 {"scope", issue.at("scope")}};
            data_out["entities"] = J::object();
        }
        N n = 0;
        for (const auto &[a, b] : keys) {
            data_out["pairs"]["b" + std::to_string(++n)] = {
                {"left", opt.reverse ? b : a}, {"right", opt.reverse ? a : b}};
            for (const auto &id : {a, b}) {
                if (data_out.at("positions").contains(id)) {
                    continue;
                }
                auto p = positions.at(id);
                auto arg = str(p.at("argument_id"));
                const auto &original = data.at("arguments").at(arg);
                for (auto role : {"holder", "presenter"}) {
                    auto field = S(role) + "_id";
                    auto entity = p.at(field);
                    if (opt.judge) {
                        p[role] = entity.is_null() ? J(nullptr)
                                                   : entities.at(str(entity));
                        p.erase(field);
                    } else if (!entity.is_null()) {
                        data_out["entities"][str(entity)] =
                            entities.at(str(entity));
                    }
                }
                if (opt.enhanced) {
                    p["source_unit"] = section(p);
                    data_out["source_units"][section(p)] = {
                        {"work", data.at("work")}};
                }
                if (opt.judge || opt.enhanced) {
                    if (opt.judge) {
                        p.erase("issue_id");
                        p.erase("id");
                    }
                    for (auto f :
                         {"text", "speaker", "stance", "evidence_ids"}) {
                        data_out["arguments"][arg][f] = original.at(f);
                    }
                } else {
                    data_out["arguments"][arg] = original.at("text");
                }
                for (const auto &ref :
                     ((opt.judge || opt.enhanced) ? original : p)
                         .at("evidence_ids")) {
                    auto ev = str(ref);
                    const auto &item = data.at("evidence").at(ev);
                    if (context) {
                        context->add(data_out, ev, item);
                    } else {
                        data_out["evidence"][ev] = item;
                    }
                }
                data_out["positions"][id] = std::move(p);
            }
        }
        return data_out;
    }
};

struct Selection {
    std::map<Pair, J> wanted;
    S parent;
    std::map<S, N> retry_caps;
    // Follow-ups carry position IDs, never batch-local IDs across requests.
    Selection(const J &history, const Source &src, const Options &opt) {
        if (opt.follow.empty()) {
            return;
        }
        require(history.at("schema_version") == "kg-discovery-report-v1" &&
                    history.at("kind") == "discovery" &&
                    str(history.at("consolidation_sha256")) == src.digest &&
                    history.at("work") == src.data.at("work"),
                "Histórico E3-C incompatível");
        require(str(history.at("prompt").at("source_request_sha256")) ==
                    src.request_digest,
                "Entrada E2 divergente");
        parent = sha256_hex(history.dump());
        const J original = {{"positions", src.positions},
                            {"evidence", src.data.at("evidence")}};
        for (const auto &b : history.at("batches")) {
            if (!b.contains("validation")) {
                continue;
            }
            const auto &v = b.at("validation");
            const auto &pairs = b.at("pair_map");
            auto q = str(b.at("issue"));
            if (opt.follow == "retry" && v.at("accepted").empty() &&
                !v.at("retry").empty()) {
                auto cap = (pairs.size() + 1) / 2;
                auto [it, inserted] = retry_caps.emplace(q, cap);
                if (!inserted) {
                    it->second = std::min(it->second, cap);
                }
            }
            auto select = [&](const S &id, const J &decision) {
                auto k = key(pairs.at(id));
                require(src.positions.at(k.first).at("issue_id") ==
                                b.at("issue") &&
                            src.positions.at(k.second).at("issue_id") ==
                                b.at("issue"),
                        "Questão de histórico divergente");
                if (!decision.is_null()) {
                    check_decision(original, pairs.at(id), decision,
                                   history.value("variant", "") == "e3-c.1");
                }
                require(wanted.emplace(k, decision).second,
                        "Par repetido no histórico");
            };
            if (opt.follow == "retry") {
                for (const auto &id : v.at("retry")) {
                    select(str(id), nullptr);
                }
            } else {
                for (const auto &item : v.at("accepted")) {
                    bool expand = item.at("outcome") == "INSUFFICIENT_CONTEXT";
                    if (item.contains("context_requests")) {
                        expand = std::ranges::any_of(
                            item.at("context_requests"), [](const J &ask) {
                                return ask.at("reason") != "ocr_corruption";
                            });
                    }
                    if (opt.judge || expand) {
                        select(str(item.at("pair_id")), item);
                    }
                }
            }
        }
        require(!wanted.empty(), "Nenhum par para esta etapa");
    }
};

export J plan(const ProviderConfig &cfg, const J &record,
              const Options &opt = {}, const J &history = nullptr,
              const J &blocks = nullptr) {
    require(opt.budget && opt.max_pairs && opt.max_pairs <= 12 &&
                cfg.format == "schema" && cfg.provider != "ollama",
            "Confira orçamento, limite de pares (1–12) e provedor");
    require(opt.judge == (opt.follow == "judge") &&
                (opt.follow.empty() || opt.follow == "retry" ||
                 opt.follow == "expand" || opt.judge),
            "Etapa inválida");
    Source src(record);
    Selection selection(history, src, opt);
    std::set<S> affected;
    if (opt.affected) {
        require(record.contains("revision") && opt.follow.empty() &&
                    !opt.pilot && opt.issue.empty(),
                "--affected requer uma revisão E2-R sem outro recorte");
        for (const auto &patch : record.at("revision").at("changes")) {
            const auto id = str(patch.at("position_id"));
            require(str(patch.at("position_sha256")) ==
                            sha256_hex(src.positions.at(id).dump()) &&
                        affected.insert(id).second,
                    "Posição revisada divergente ou repetida");
        }
        require(!affected.empty(), "Revisão sem mudanças");
    }
    J pilot = nullptr;
    if (opt.pilot) {
        auto spec = parse_json(read_kg_input(
            "tools/knowledge_graph/works/PL010-discovery-pilot.json"));
        require(spec.at("work") == src.data.at("work") &&
                    str(spec.at("consolidation_sha256")) == src.digest,
                "O piloto requer o E2.1 Astra de referência do PL010");
        pilot = spec.at("issues");
    }
    std::optional<relation_judge::Context> context;
    if (opt.judge || opt.enhanced || opt.follow == "expand") {
        require(blocks.is_array() && !blocks.empty(),
                "Informe blocos de contexto");
        context.emplace(blocks, opt.margin);
    }
    const S root = "tools/knowledge_graph/prompts/";
    auto system =
        opt.judge
            ? read_kg_input(root + "judge_positions.system.txt") +
                  read_kg_input(root +
                                (opt.enhanced
                                     ? "judge_relations_v2.4.system.txt"
                                     : "judge_relations_v2.2.system.txt")) +
                  read_kg_input(root + "document_voice_v1.system.txt")
            : read_kg_input(root + (opt.enhanced
                                        ? "discover_relations_v1.1.system.txt"
                                        : "discover_relations_v1.system.txt"));
    if (opt.enhanced) {
        system += read_kg_input(root + "relation_sources_v1.system.txt");
    }
    if (opt.follow == "expand") {
        system += S(opt.enhanced ? "\nExpanded" : "\nEach") +
                  " evidence includes ordered context block IDs. Consult "
                  "the corresponding OCR blocks to resolve missing context. "
                  "Cite only the supplied evidence IDs.\n";
    }
    auto schema =
        opt.judge ? parse_json(read_kg_input(
                        S("tools/knowledge_graph/schemas/") +
                        (opt.enhanced ? "kg-relation-judge-v2.4.schema.json"
                                      : "kg-relation-judge-v2.2.schema.json")))
                  : contract(opt.enhanced);
    S name = opt.judge ? "kg_relation_judge_v22" : "kg_relation_discovery_v1";
    if (opt.enhanced) {
        name =
            opt.judge ? "kg_relation_judge_v24" : "kg_relation_discovery_v11";
    }
    auto sample = chat_request(cfg, system, "", schema, name);
    auto fixed =
        tokens(system) + tokens(sample.at("body").at("response_format").dump());
    J meta = {{"kind", opt.judge ? "kg-discovery-judge-v1"
                                 : "kg-relation-discovery-v1"},
              {"work", src.data.at("work")},
              {"consolidation_sha256", src.digest},
              {"source_request_sha256", record.at("request_sha256")},
              {"system_sha256", sha256_hex(system)},
              {"schema_sha256", sha256_hex(schema.dump())}};
    if (!selection.parent.empty()) {
        meta["parent_sha256"] = selection.parent;
    }
    std::map<S, N> openings;
    if (opt.enhanced) {
        for (N i = 0; i < blocks.size(); ++i) {
            openings.try_emplace(str(blocks.at(i).at("section")), i);
        }
    }
    J batches = J::array();
    N total = 0, count = 0, linked = 0, issues = 0;
    std::set<S> seen;
    for (const auto &issue :
         record.at("result").at("consolidation").at("issues")) {
        auto q = str(issue.at("id"));
        if ((!opt.issue.empty() && opt.issue != q) ||
            (opt.pilot && !pilot.contains(q))) {
            continue;
        }
        std::vector<Pair> pairs;
        auto &members = src.members[q];
        auto include = [&](const S &id) {
            return !opt.pilot || pilot.at(q).empty() ||
                   std::find(pilot.at(q).begin(), pilot.at(q).end(), J(id)) !=
                       pilot.at(q).end();
        };
        for (N i = 0; i < members.size(); ++i) {
            const auto &a = members[i];
            if (!include(a)) {
                continue;
            }
            for (N j = i + 1; j < members.size(); ++j) {
                const auto &b = members[j];
                if (!include(b) ||
                    (opt.affected && !affected.contains(a) &&
                     !affected.contains(b)) ||
                    section(src.positions.at(a)) ==
                        section(src.positions.at(b)) ||
                    (!opt.follow.empty() &&
                     !selection.wanted.contains(key(a, b)))) {
                    continue;
                }
                pairs.emplace_back(a, b);
                seen.insert(a);
                seen.insert(b);
                linked += src.prior.contains(key(a, b));
            }
        }
        if (pairs.empty()) {
            continue;
        }
        ++issues;
        count += pairs.size();
        for (N start = 0; start < pairs.size();) {
            N n = std::min(opt.max_pairs, pairs.size() - start);
            if (selection.retry_caps.contains(q)) {
                n = std::min(n, selection.retry_caps.at(q));
            }
            J data;
            N cost = 0;
            while (n) {
                data = src.make(
                    issue, std::span<const Pair>(pairs).subspan(start, n), opt,
                    context && (!opt.enhanced || opt.judge) ? &*context
                                                            : nullptr);
                if (opt.enhanced) {
                    for (auto it = data.at("evidence").begin();
                         it != data.at("evidence").end(); ++it) {
                        auto id = it.key();
                        auto &ev = it.value();
                        const auto &block =
                            blocks.at(context->index.at(str(ev.at("locator"))));
                        require(
                            str(block.at("text")).contains(str(ev.at("quote"))),
                            "Citação ausente: " + id);
                        const auto &opening =
                            blocks.at(openings.at(str(block.at("section"))));
                        auto &unit = data.at("source_units")
                                         .at(id.substr(0, id.find(':')));
                        unit["openings"][str(block.at("section"))] =
                            opening.at("id");
                        ev["section"] = block.at("section");
                        data["blocks"][str(opening.at("id"))] =
                            opening.at("text");
                        if (opt.judge) {
                            auto &ids = ev.at("context");
                            if (std::ranges::find(ids, opening.at("id")) ==
                                ids.end()) {
                                ids.insert(ids.begin(), opening.at("id"));
                            }
                        }
                    }
                    if (opt.follow == "expand") {
                        std::map<S, std::pair<bool, bool>> windows;
                        for (const auto &pair : data.at("pairs")) {
                            const auto &decision =
                                selection.wanted.at(key(pair));
                            if (!decision.contains("context_requests")) {
                                for (auto side : {"left", "right"}) {
                                    for (const auto &ev :
                                         data.at("positions")
                                             .at(str(pair.at(side)))
                                             .at("evidence_ids")) {
                                        windows[str(ev)] = {true, true};
                                    }
                                }
                                continue;
                            }
                            for (const auto &ask :
                                 decision.at("context_requests")) {
                                auto reason = str(ask.at("reason"));
                                if (reason == "ocr_corruption") {
                                    continue;
                                }
                                auto &w = windows[str(ask.at("evidence_id"))];
                                w.first |= reason != "missing_following_text";
                                w.second |= reason != "missing_preceding_text";
                            }
                        }
                        for (const auto &[id, w] : windows) {
                            auto section_id =
                                data["evidence"].at(id).at("section");
                            data["evidence"].erase(id);
                            context->add(data, id,
                                         src.data.at("evidence").at(id),
                                         w.first, w.second);
                            data["evidence"][id]["section"] = section_id;
                        }
                    }
                }
                cost = fixed + tokens(data.dump());
                if (cost <= opt.budget) {
                    break;
                }
                --n;
            }
            require(n > 0, "Par excede orçamento em " + q + ": " +
                               std::to_string(cost));
            auto req = chat_request(cfg, system, data.dump(), schema, name);
            J refs = J::object();
            const auto &map = data.at("pairs");
            for (auto it = map.begin(); it != map.end(); ++it) {
                auto k = key(it.value());
                refs[it.key()] = {{"e2", src.prior.contains(k) ? src.prior.at(k)
                                                               : J::array()}};
                if (opt.enhanced) {
                    std::set<S> sections;
                    for (const auto &pid : {k.first, k.second}) {
                        for (const auto &ev :
                             src.positions.at(pid).at("evidence_ids")) {
                            sections.insert(str(
                                data.at("evidence").at(str(ev)).at("section")));
                        }
                    }
                    refs[it.key()]["ocr_sections"] = sections;
                }
                if (opt.judge) {
                    refs[it.key()]["discovery"] = selection.wanted.at(k);
                }
            }
            batches.push_back({{"batch", batches.size() + 1},
                               {"issue", q},
                               {"input_tokens", cost},
                               {"pairs", n},
                               {"pair_map", map},
                               {"references", refs},
                               {"request_sha256", sha256_hex(req.dump())},
                               {"request", std::move(req)}});
            total += cost;
            start += n;
        }
    }
    require(count > 0, "Sem pares elegíveis");
    require(opt.follow.empty() || count == selection.wanted.size(),
            "Par de histórico inexistente ou fora do recorte");
    return {{"schema_version", "kg-discovery-report-v1"},
            {"kind", opt.judge ? "judge" : "discovery"},
            {"variant", opt.judge ? (opt.enhanced ? "j2.4" : "j2.3")
                                  : (opt.enhanced ? "e3-c.1" : "e3-c")},
            {"model", cfg.model},
            {"stage", opt.follow.empty() ? "discovery" : opt.follow},
            {"work", src.data.at("work")},
            {"consolidation_sha256", src.digest},
            {"prompt", meta},
            {"reverse", opt.reverse},
            {"encoding", "o200k_base"},
            {"input_budget", opt.budget},
            {"totals",
             {{"requests", batches.size()},
              {"issues", issues},
              {"positions", seen.size()},
              {"pairs", count},
              {"linked_before", linked},
              {"without_prior", count - linked},
              {"fixed_per_request", fixed},
              {"input_tokens", total}}},
            {"batches", std::move(batches)}};
}

S canonical(const S &p) {
    if (p == "PARTIALLY_AGREES") {
        return "PARTIAL_AGREEMENT";
    }
    if (p == "CONTRADICTS") {
        return "CONTRADICTORY";
    }
    if (p == "EQUIVALENT_TO") {
        return "EQUIVALENT";
    }
    return p;
}

export J edges(const J &batch, const J &accepted, const S &digest) {
    J out = J::array();
    for (const auto &row : accepted) {
        auto id = str(row.at("pair_id"));
        const auto &pair = batch.at("pair_map").at(id);
        for (auto r : row.at("relations")) {
            auto pred = str(r.at("predicate"));
            auto [source, target] = key(pair);
            if (directed(pred) && str(r.at("from_position_id")) != source) {
                std::swap(source, target);
            }
            bool forward = source == str(pair.at("left"));
            r["id"] =
                sha256_hex(J::array({digest, source, target, pred}).dump());
            r["pair_id"] = id;
            r["dimension"] = dimension(pred);
            r["issue_id"] = batch.at("issue");
            r["source"] = source;
            r["target"] = target;
            r["source_evidence_ids"] =
                r.at(forward ? "left_evidence_ids" : "right_evidence_ids");
            r["target_evidence_ids"] =
                r.at(forward ? "right_evidence_ids" : "left_evidence_ids");
            r.erase("left_evidence_ids");
            r.erase("right_evidence_ids");
            r["matches_e2"] = false;
            for (const auto &old : batch.at("references").at(id).at("e2")) {
                if (canonical(str(old.at("predicate"))) == pred &&
                    (!directed(pred) || old.at("source") == r.at("source"))) {
                    r["matches_e2"] = true;
                }
            }
            out.push_back(std::move(r));
        }
    }
    return out;
}

// J2.4 may return the same directed predicate in opposite directions.
bool dependencies_ok(const J &audit, const J &pair, const J &j) {
    std::set<S> fields = {"sufficiency"};
    const auto axis = str(j.at("dimension"));
    if (j.at("predicate") != "LEXICAL_PARALLEL") {
        fields.insert({"fidelity", "polarity", "scope"});
    }
    if (axis == "attribution" || axis == "discursive") {
        fields.insert(
            {"holder", "presentation", "presenter", "document_identity"});
    }
    for (const auto &field : j.at("depends_on")) {
        fields.insert(str(field));
    }
    for (const auto &p : audit.at("positions")) {
        if (p.at("position_id") != pair.at("left") &&
            p.at("position_id") != pair.at("right")) {
            continue;
        }
        for (const auto &f : fields) {
            if (p.at(f) != "supported" && p.at(f) != "not_applicable") {
                return false;
            }
        }
    }
    return true;
}
export J compare(const J &batch, const J &audit) {
    J comparisons = J::array();
    std::map<S, S> cohorts;
    for (const auto &pos : audit.at("positions")) {
        cohorts.emplace(str(pos.at("position_id")),
                        relation_judge::cohort(pos));
    }
    for (const auto &judgment : audit.at("judgments")) {
        auto id = str(judgment.at("pair_id"));
        const auto &decision = batch.at("references").at(id).at("discovery");
        const auto &pair = batch.at("pair_map").at(id);
        const auto &left = cohorts.at(str(pair.at("left"))),
                   &right = cohorts.at(str(pair.at("right")));
        J matches = J::array();
        for (const auto &rel : decision.at("relations")) {
            auto pred = str(rel.at("predicate")), axis = dimension(pred);
            J result = {{"predicate", pred},
                        {"from_position_id", rel.at("from_position_id")},
                        {"match", false},
                        {"supported", false},
                        {"multiple_in_dimension",
                         std::ranges::count_if(
                             decision.at("relations"), [&](const J &r) {
                                 return dimension(str(r.at("predicate"))) ==
                                        axis;
                             }) > 1}};
            for (const auto &j : judgment.at("relations")) {
                if (result.at("match") == true ||
                    j.at("predicate") != rel.at("predicate")) {
                    continue;
                }
                result["match"] =
                    !directed(pred) ||
                    rel.at("from_position_id") ==
                        pair.at(j.at("direction") == "left_to_right" ? "left"
                                                                     : "right");
                result["predicate_support"] = j.at("predicate_support");
                result["direction_support"] = j.at("direction_support");
                result["semantic_support"] =
                    result.at("match") == true &&
                    judgment.at("sufficiency") == "supported" &&
                    j.at("predicate_support") == "supported" &&
                    (!directed(pred) ||
                     j.at("direction_support") == "supported");
                result["supported"] = result.at("semantic_support") == true &&
                                      left == "control" && right == "control";
                if (j.contains("depends_on")) {
                    result["required_support"] =
                        result.at("semantic_support") == true &&
                        dependencies_ok(audit, pair, j);
                }
            }
            matches.push_back(std::move(result));
        }
        comparisons.push_back(
            {{"pair_id", id},
             {"outcome", decision.at("outcome")},
             {"left_assessment", left},
             {"right_assessment", right},
             {"linked_before", !batch.at("references").at(id).at("e2").empty()},
             {"matches", matches},
             {"judgment", judgment}});
    }
    return comparisons;
}

// A local pair ID only has meaning within its own batch. Preserve observations
// in input order but join on E2 position IDs, independently of side or run.
struct MergedPair {
    J history = J::array(), audit = nullptr, orientation, provenance;
    std::map<S, J> links;
    bool needs_context = false, ocr_review = false;
};

export J merge(const J &record, const J &reports) {
    Source src(record);
    const J original = {{"positions", src.positions},
                        {"evidence", src.data.at("evidence")}};
    std::map<Pair, MergedPair> pairs;
    std::set<S> seen, uncertain, rejected, usage_seen;
    std::set<Pair> retries;
    std::map<S, N> summary;
    J result = {{"schema_version", "kg-relation-merge-v1"},
                {"work", src.data.at("work")},
                {"consolidation_sha256", src.digest},
                {"source_request_sha256", src.request_digest},
                {"pairs", J::array()},
                {"edges", J::array()},
                {"judge_only", J::array()}};
    for (const auto &report : reports) {
        const bool judge = report.at("kind") == "judge";
        require((judge || report.at("kind") == "discovery") &&
                    report.at("schema_version") == "kg-discovery-report-v1" &&
                    report.at("consolidation_sha256").get<S>() == src.digest &&
                    report.at("work") == src.data.at("work") &&
                    str(report.at("prompt").at("source_request_sha256")) ==
                        src.request_digest,
                "Relatório de outra extração");
        auto variant = report.value("variant", judge ? "j2.3" : "e3-c");
        require(judge ? (variant == "j2.3" || variant == "j2.4")
                      : (variant == "e3-c" || variant == "e3-c.1"),
                "Variante incompatível");
        for (const auto &batch : report.at("batches")) {
            require(batch.contains("status") && batch.contains("validation"),
                    "Informe um resultado, não um plano de execução");
            const bool partial = !judge && batch.at("status") == "review" &&
                                 !batch.at("validation").at("retry").empty();
            require(partial || (batch.at("status") == "valid" &&
                                batch.at("validation").at("valid") == true),
                    "Lote incompleto ou em revisão");
            J trace = {
                {"variant", variant},
                {"batch", batch.at("batch")},
                {"request_sha256", batch.at("request_sha256")},
                {"response_sha256", batch.at("response_sha256")},
                {"stage", report.value("stage", judge ? "judge"
                                                : report.at("prompt").contains(
                                                      "parent_sha256")
                                                    ? "follow_up"
                                                    : "discovery")}};
            for (auto name : {"model", "run_id"}) {
                if (report.contains(name)) {
                    trace[name] = report.at(name);
                }
                if (batch.contains(name)) {
                    trace[name] = batch.at(name);
                }
            }
            if (batch.contains("usage") && batch.at("usage").is_object() &&
                usage_seen
                    .insert(trace.at("request_sha256").dump() +
                            trace.at("response_sha256").dump())
                    .second) {
                summary["reported_tokens"] +=
                    batch.at("usage").value("total_tokens", N(0));
            }
            auto pending = batch.at("pair_map");
            if (partial) {
                for (const auto &id : batch.at("validation").at("retry")) {
                    auto k = key(pending.at(str(id)));
                    retries.insert(k);
                    pending.erase(str(id));
                }
            }
            const auto &rows = judge ? batch.at("comparisons")
                                     : batch.at("validation").at("accepted");
            if (judge) {
                J audit = {{"schema_version", variant == "j2.4"
                                                  ? "kg-relation-judge-v2.4"
                                                  : "kg-relation-judge-v2.2"},
                           {"positions", batch.at("positions")},
                           {"judgments", J::array()}};
                for (const auto &r : rows) {
                    audit["judgments"].push_back(r.at("judgment"));
                }
                check_kg_shape(
                    audit,
                    parse_json(read_kg_input(
                        S("tools/knowledge_graph/schemas/kg-relation-judge-") +
                        (variant == "j2.4" ? "v2.4" : "v2.2") +
                        ".schema.json")));
            }
            for (const auto &row : rows) {
                const auto id = str(row.at("pair_id"));
                auto pair = pending.at(id);
                pending.erase(id);
                auto k = key(pair);
                const auto &left = src.positions.at(k.first),
                           &right = src.positions.at(k.second);
                require(section(left) != section(right) &&
                            left.at("issue_id") == batch.at("issue") &&
                            right.at("issue_id") == batch.at("issue"),
                        "Par incompatível");
                auto &p = pairs[k];
                const auto &item = judge ? row.at("judgment") : row;
                const auto fingerprint = sha256_hex(
                    J::array({trace.at("request_sha256"),
                              trace.at("response_sha256"), pair, item})
                        .dump());
                if (!seen.insert(fingerprint).second) {
                    continue;
                }
                J event = trace;
                event["pair_id"] = id;
                event["orientation"] = pair;
                const auto &ref = batch.at("references").at(id);
                if (ref.contains("ocr_sections")) {
                    event["ocr_sections"] = ref.at("ocr_sections");
                }
                if (judge) {
                    require(p.audit.is_null() &&
                                item.at("pair_id") == row.at("pair_id"),
                            "Julgamento duplicado ou divergente");
                    p.orientation = pair;
                    p.provenance = event;
                    p.audit = {{"positions", J::array()},
                               {"judgments", J::array({item})}};
                    std::set<S> endpoints = {k.first, k.second};
                    for (const auto &pos : batch.at("positions")) {
                        auto pid = str(pos.at("position_id"));
                        if (pid != k.first && pid != k.second) {
                            continue;
                        }
                        require(endpoints.erase(pid) == 1,
                                "Posição de juiz repetida");
                        const auto &ids =
                            src.positions.at(pid).at("evidence_ids");
                        for (const auto &ev : pos.at("evidence_ids")) {
                            require(std::ranges::find(ids, ev) != ids.end(),
                                    "Evidência do juiz incompatível");
                        }
                        if (variant == "j2.4") {
                            relation_judge::validate_roles(pos);
                        }
                        auto state = relation_judge::cohort(pos);
                        if (state == "uncertain") {
                            uncertain.insert(pid);
                        }
                        if (state == "rejected") {
                            rejected.insert(pid);
                        }
                        p.audit["positions"].push_back(pos);
                    }
                    require(endpoints.empty(), "Juiz omitiu uma posição");
                    relation_judge::validate_axes(original, pair, item, id,
                                                  variant == "j2.4");
                    continue;
                }
                check_decision(original, pair, item, variant == "e3-c.1");
                event["decision"] = item;
                p.history.push_back(event);
                p.needs_context = item.at("outcome") == "INSUFFICIENT_CONTEXT";
                for (const auto &ask :
                     item.value("context_requests", J::array())) {
                    if (ask.at("reason") == "ocr_corruption") {
                        p.ocr_review = true;
                    } else {
                        p.needs_context = true;
                    }
                }
                J one = {{"issue", batch.at("issue")},
                         {"pair_map", {{id, pair}}},
                         {"references",
                          {{id,
                            {{"e2", src.prior.contains(k) ? src.prior.at(k)
                                                          : J::array()}}}}}};
                for (auto edge : edges(one, J::array({item}), src.digest)) {
                    edge.erase("pair_id");
                    auto [it, added] =
                        p.links.try_emplace(str(edge.at("id")), edge);
                    if (added) {
                        it->second["discovered_by"] = J::array();
                    }
                    it->second["discovered_by"].push_back(trace);
                }
            }
            require(pending.empty(), "Par omitido do lote");
        }
    }
    for (const auto &k : retries) {
        require(pairs.contains(k) && !pairs.at(k).history.empty(),
                "Par ainda pendente de retry");
    }
    require(!pairs.empty(), "Sem pares");
    for (auto &[k, p] : pairs) {
        require(!p.history.empty(), "Julgamento sem descoberta");
        J pair = {{"positions", {k.first, k.second}},
                  {"history", p.history},
                  {"needs_context", p.needs_context},
                  {"ocr_review", p.ocr_review}};
        if (p.needs_context) {
            ++summary["pairs_needing_context"];
        }
        if (p.ocr_review) {
            ++summary["ocr_review"];
        }
        if (!p.links.empty()) {
            ++summary["linked_pairs"];
            if (!src.prior.contains(k)) {
                ++summary["newly_linked_pairs"];
            }
        }
        J matches = J::array();
        if (!p.audit.is_null()) {
            ++summary["judged"];
            pair["judge"] = p.provenance;
            pair["audit"] = p.audit;
            const auto &judgment = p.audit.at("judgments").at(0);
            const auto id = str(judgment.at("pair_id"));
            J rels = J::array();
            for (const auto &[hash, edge] : p.links) {
                rels.push_back(edge);
            }
            J local = {
                {"pair_map", {{id, p.orientation}}},
                {"references",
                 {{id,
                   {{"e2", J::array()},
                    {"discovery",
                     {{"relations", rels},
                      {"outcome",
                       rels.empty()
                           ? p.history.back().at("decision").at("outcome")
                           : J("LINKED")}}}}}}}};
            matches = compare(local, p.audit).at(0).at("matches");
            for (const auto &r : judgment.at("relations")) {
                bool found = false;
                for (const auto &edge : rels) {
                    if (edge.at("predicate") == r.at("predicate") &&
                        (r.at("direction") == "symmetric" ||
                         edge.at("source") ==
                             p.orientation.at(r.at("direction") ==
                                                      "left_to_right"
                                                  ? "left"
                                                  : "right"))) {
                        found = true;
                    }
                }
                if (!found) {
                    result["judge_only"].push_back({{"pair", p.orientation},
                                                    {"relation", r},
                                                    {"status", "judge_only"},
                                                    {"judge", p.provenance}});
                }
            }
        }
        N index = 0;
        for (auto &[hash, edge] : p.links) {
            S status = "proposed";
            if (!p.audit.is_null()) {
                auto m = matches.at(index++);
                edge["judgment"] = m;
                edge["judge"] = p.provenance;
                const auto &j = p.audit.at("judgments").at(0);
                if (m.at("match") == true) {
                    ++summary["predicate_direction_match"];
                }
                if (m.value("semantic_support", false)) {
                    ++summary["semantic_support"];
                }
                if (m.value("required_support", false)) {
                    ++summary["required_support"];
                }
                if (m.at("supported") == true) {
                    status = "confirmed";
                } else if (m.value("semantic_support", false)) {
                    status = "conditional";
                    if (!m.value("required_support", false)) {
                        for (const auto &pos : p.audit.at("positions")) {
                            if (relation_judge::cohort(pos) == "rejected") {
                                status = "invalid_endpoint";
                            }
                        }
                    }
                } else if (m.value("predicate_support", "") == "unsupported") {
                    status = "rejected";
                } else if (std::ranges::find(j.at("insufficient"),
                                             edge.at("dimension")) !=
                           j.at("insufficient").end()) {
                    status = "needs_context";
                } else {
                    status = "disputed";
                }
            }
            edge["status"] = status;
            ++summary[status];
            for (auto field : {"predicate", "dimension"}) {
                auto &stats = result[S("by_") + field][str(edge.at(field))];
                if (stats.is_null()) {
                    stats = J::object();
                }
                stats[status] = stats.value(status, 0) + 1;
            }
            result["edges"].push_back(edge);
        }
        result["pairs"].push_back(pair);
    }
    summary["pairs"] = pairs.size();
    summary["edges"] = result.at("edges").size();
    summary["judge_only"] = result.at("judge_only").size();
    result["summary"] = summary;
    result["uncertain_positions"] = uncertain;
    result["rejected_positions"] = rejected;
    return result;
}
} // namespace pdfocr::ocr::kg::discovery
