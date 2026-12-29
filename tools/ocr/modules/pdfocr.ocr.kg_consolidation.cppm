export module pdfocr.ocr.kg_consolidation;
import std;
import nlohmann_json;
import pdfocr.ocr.cache_digest;
import pdfocr.ocr.kg_contract;
import pdfocr.ocr.kg_index;
import pdfocr.ocr.kg_provider;
import pdfocr.ocr.kg_single;
import pdfocr.ocr.kg_volume;

namespace pdfocr::ocr::kg::consolidation {
using J = nlohmann::json;
using S = std::string;
using Ids = std::set<S>;

void require(bool ok, const S &message) {
    if (!ok) {
        throw std::invalid_argument(message);
    }
}
S text(const J &v) { return v.get<S>(); }
bool has(const J &list, const J &id) {
    return std::find(list.begin(), list.end(), id) != list.end();
}
J schema() {
    return parse_json(read_kg_input(
        "tools/knowledge_graph/schemas/kg-consolidation-v1.schema.json"));
}

// Only copy extraction fields. Reference links must remain blind to the model.
J payload(const J &graph, bool compact, const J &focus) {
    J data = {{"schema_version", "kg-consolidation-input-v1"},
              {"work", graph.at("work")},
              {"compact", compact},
              {"arguments", J::object()},
              {"concepts", J::object()},
              {"warnings", J::object()}};
    if (!compact) {
        data["evidence"] = J::object();
    }
    if (!focus.is_null()) {
        data["focus"] = focus;
    }
    const auto &units = graph.at("units");
    require(units.is_object() && units.size() >= 2,
            "Esperadas duas ou mais unidades");
    for (const auto &[section, unit] : units.get_ref<const J::object_t &>()) {
        auto qualify = [&](const S &id) {
            require(!id.empty() && !id.contains(':'),
                    "ID local inválido: " + id);
            return section + ":" + id;
        };
        qualify(section);
        Ids concepts, evidence;
        Ids local_ids;
        for (const auto key : {"arguments", "concepts", "evidence"}) {
            const auto &nodes = unit.at(key);
            require(nodes.is_object(), "Coleção inválida: " + S(key));
            for (const auto &[id, node] :
                 nodes.get_ref<const J::object_t &>()) {
                require(node.at("id") == id, "ID divergente: " + id);
                const auto full = qualify(id);
                require(local_ids.insert(id).second,
                        "ID local repetido: " + full);
                const bool arg = S(key) == "arguments",
                           term = S(key) == "concepts";
                if (!focus.is_null() &&
                    !(arg    ? has(focus.at("argument_ids"), full)
                      : term ? concepts.contains(id)
                             : evidence.contains(id))) {
                    continue;
                }
                auto item = node;
                item.erase("id");
                if (arg || term) {
                    auto prefix = [&](const S &field, const S &collection,
                                      Ids &used) {
                        auto &refs = item.at(field);
                        require(refs.is_array() &&
                                    (field != "evidence_ids" || !refs.empty()),
                                "Referências inválidas: " + full);
                        for (auto &ref : refs) {
                            const auto local = text(ref);
                            require(unit.at(collection).contains(local),
                                    "Referência ausente: " + qualify(local));
                            used.insert(local);
                            ref = qualify(local);
                        }
                    };
                    prefix("evidence_ids", "evidence", evidence);
                    if (arg) {
                        prefix("concept_ids", "concepts", concepts);
                    }
                } else {
                    require(!text(item.at("quote")).empty() &&
                                !text(item.at("locator")).empty(),
                            "Evidência vazia: " + full);
                    if (compact) {
                        continue;
                    }
                }
                data[key][full] = std::move(item);
            }
        }
        if (focus.is_null() || !evidence.empty()) {
            data["warnings"][section] = unit.at("warnings");
        }
    }
    require(!data.at("arguments").empty(), "Sem argumentos");
    return data;
}

void check_answer(const J &data, const J &answer, J *report = nullptr) {
    const auto &args = data.at("arguments");
    Ids originals, used, grouped, flagged;
    for (const auto key : {"arguments", "concepts"}) {
        for (const auto &[id, item] :
             data.at(key).get_ref<const J::object_t &>()) {
            originals.insert(id);
            for (const auto &ev : item.at("evidence_ids")) {
                originals.insert(text(ev));
            }
        }
    }
    J index = J::object();
    for (const auto key :
         {"entities", "concept_groups", "issues", "positions", "relations"}) {
        index[key] = J::object();
        for (const auto &row : answer.at(key)) {
            auto id = text(row.at("id"));
            require(!id.contains(':') && used.insert(id).second,
                    "ID inválido ou duplicado: " + id);
            index[key][id] = row;
        }
    }
    for (const auto &w : answer.at("warnings")) {
        for (const auto &id : w.at("source_ids")) {
            // A warning can point out a quotation with no argument link.
            require(originals.contains(text(id)) ||
                        (data.contains("evidence") &&
                         data.at("evidence").contains(text(id))),
                    "Aviso sem fonte: " + text(id));
            flagged.insert(text(id));
        }
    }
    for (const auto &entity : answer.at("entities")) {
        for (const auto &id : entity.at("source_mentions")) {
            require(args.contains(text(id)),
                    "Menção sem argumento: " + text(id));
        }
    }
    const auto &terms = data.at("concepts");
    for (const auto &group : answer.at("concept_groups")) {
        for (const auto &id : group.at("members")) {
            require(terms.contains(text(id)) && grouped.insert(text(id)).second,
                    "Conceito ausente ou repetido: " + text(id));
        }
        for (const auto &link : group.at("links")) {
            require(link.at("target") != group.at("id") &&
                        index.at("concept_groups")
                            .contains(text(link.at("target"))),
                    "Destino conceitual inválido");
        }
    }
    require(grouped.size() == terms.size(), "Conceitos omitidos");
    auto subset = [](const J &refs, const J &allowed) {
        for (const auto &id : refs) {
            require(has(allowed, id), "Evidência incompatível: " + text(id));
        }
    };
    std::set<std::pair<S, S>> assignments;
    for (const auto &issue : answer.at("issues")) {
        for (const auto &arg : issue.at("argument_ids")) {
            require(args.contains(text(arg)),
                    "Argumento inexistente: " + text(arg));
            assignments.emplace(text(issue.at("id")), text(arg));
        }
    }
    Ids covered;
    for (const auto &p : answer.at("positions")) {
        const auto arg = text(p.at("argument_id")),
                   issue = text(p.at("issue_id"));
        require(has(index.at("issues").at(issue).at("argument_ids"), arg),
                "Posição fora da questão: " + arg);
        assignments.erase({issue, arg});
        covered.insert(arg);
        subset(p.at("evidence_ids"), args.at(arg).at("evidence_ids"));
        for (const auto field : {"holder_id", "presenter_id"}) {
            const auto &id = p.at(field);
            if (!id.is_null()) {
                require(index.at("entities").contains(text(id)),
                        "Entidade ausente: " + text(id));
            }
        }
    }
    require(!covered.empty(), "Nenhum argumento classificado");
    require(assignments.empty(), "Questão com argumento sem posição");
    for (const auto &[id, node] : args.get_ref<const J::object_t &>()) {
        require(covered.contains(id) || flagged.contains(id),
                "Argumento omitido: " + id);
    }
    std::set<std::tuple<S, S, S>> edges;
    auto check_relation = [&](const J &r) {
        auto from = text(r.at("source")), to = text(r.at("target"));
        require(index.at("positions").contains(from) &&
                    index.at("positions").contains(to),
                "Posição inexistente: " + from + " ou " + to);
        const auto &a = index.at("positions").at(from),
                   &b = index.at("positions").at(to);
        auto section = [](const J &p) {
            auto id = text(p.at("argument_id"));
            return id.substr(0, id.find(':'));
        };
        require(a.at("issue_id") == r.at("issue_id") &&
                    b.at("issue_id") == r.at("issue_id"),
                std::format("Questão {} incompatível com {} e {}",
                            text(r.at("issue_id")), text(a.at("issue_id")),
                            text(b.at("issue_id"))));
        subset(r.at("source_evidence_ids"), a.at("evidence_ids"));
        subset(r.at("target_evidence_ids"), b.at("evidence_ids"));
        require(!data.at("compact").get<bool>() || r.at("basis") == "inferred",
                "Relação explícita sem citações");
        const auto pred = text(r.at("predicate"));
        if (pred == "CONFLICTING_ATTRIBUTION") {
            require(!a.at("holder_id").is_null() &&
                        a.at("holder_id") == b.at("holder_id"),
                    "Atribuição sem titular comum");
        }
        if (pred == "CONFLICTING_ATTRIBUTION" || pred == "CONTRADICTS" ||
            pred == "EQUIVALENT_TO" || pred == "PARTIALLY_AGREES" ||
            pred == "LEXICAL_PARALLEL") {
            if (from > to) {
                std::swap(from, to);
            }
        }
        require(section(a) != section(b),
                "Mesma seção: " + text(a.at("argument_id")) + " e " +
                    text(b.at("argument_id")));
        require(edges.emplace(from, to, pred).second, "Relação repetida");
    };
    if (report) {
        (*report)["eligible_relation_ids"] = J::array();
        (*report)["rejected_relations"] = J::array();
    }
    for (const auto &r : answer.at("relations")) {
        try {
            check_relation(r);
        } catch (const std::invalid_argument &e) {
            const auto error = text(r.at("id")) + ": " + e.what();
            if (!report) {
                throw std::invalid_argument(error);
            }
            (*report)["errors"].push_back(error);
            (*report)["rejected_relations"].push_back(
                {{"relation", r}, {"reason", e.what()}});
            continue;
        }
        if (report) {
            (*report)["eligible_relation_ids"].push_back(r.at("id"));
        }
    }
}

export J validate(const J &request, const J &answer, bool truncated = false) {
    J report = {
        {"valid", false}, {"review_required", true}, {"errors", J::array()}};
    try {
        require(!truncated, "Resposta truncada");
        check_kg_shape(answer, schema());
        const auto input = parse_json(
            text(request.at("body").at("messages").at(1).at("content")));
        check_answer(input, answer, &report);
        report["valid"] = report.at("errors").empty();
    } catch (const std::exception &e) {
        report["errors"].push_back(e.what());
    }
    return report;
}
export J evaluate(const J &request, const S &raw) {
    return decode_chat(request, raw, "consolidation",
                       [&](const J &answer, bool truncated) {
                           return validate(request, answer, truncated);
                       });
}

export J prepare(const ProviderConfig &config, const J &graph, bool compact,
                 const S &mode, const J &topics = nullptr, const S &issue = "",
                 bool document_voice = false) {
    require(!document_voice || (!compact && topics.is_null() && issue.empty()),
            "Voz documental requer E2");
    require(config.format == "schema" && config.provider != "ollama",
            "Use resposta estruturada via chat/completions");
    const auto contract = schema();
    J focus = nullptr;
    if (!topics.is_null() || !issue.empty()) {
        require(!compact && !issue.empty() && !topics.is_null(),
                "Informe a resposta compacta e a questão");
        check_kg_shape(topics, contract);
        check_answer(payload(graph, true, nullptr), topics);
        for (const auto &row : topics.at("issues")) {
            if (row.at("id") == issue) {
                focus = row;
            }
        }
        require(!focus.is_null(), "Questão inexistente: " + issue);
    }
    const auto data = payload(graph, compact, focus);
    auto system = read_kg_input(
        "tools/knowledge_graph/prompts/consolidation_v1.system.txt");
    if (document_voice) {
        system += read_kg_input(
            "tools/knowledge_graph/prompts/document_voice_v1.system.txt");
    }
    const auto user = data.dump();
    auto request =
        chat_request(config, system, user, contract, "kg_consolidation_v1");
    const auto format = request.at("body").at("response_format").dump();
    const auto sizes = count_kg_tokens({system, user, format});
    const auto total = sizes.at(0) + sizes.at(1) + sizes.at(2);
    J sources = J::object();
    for (const auto &[id, unit] :
         graph.at("units").get_ref<const J::object_t &>()) {
        sources[id] = {{"run", unit.at("run")},
                       {"request_sha256", unit.at("sha256")},
                       {"unit_sha256", sha256_hex(unit.dump())}};
    }
    J meta = {{"kind", "kg-consolidation-v1"},
              {"work", data.at("work")},
              {"sources", sources},
              {"variant", document_voice    ? "E2.1"
                          : compact         ? "E1"
                          : focus.is_null() ? "E2"
                                            : "E3"},
              {"issue", issue},
              {"system_sha256", sha256_hex(system)},
              {"user_sha256", sha256_hex(user)},
              {"schema_sha256", sha256_hex(contract.dump())}};
    if (!topics.is_null()) {
        meta["topics_sha256"] = sha256_hex(topics.dump());
    }
    J estimate = {{"encoding", "o200k_base"},
                  {"system", sizes.at(0)},
                  {"user", sizes.at(1)},
                  {"response_format", sizes.at(2)},
                  {"input", total},
                  {"output_limit", config.max_tokens},
                  {"input_plus_limit", total + config.max_tokens}};
    return {{"mode", mode},
            {"prompt", meta},
            {"tokens", estimate},
            {"counts",
             {{"arguments", data.at("arguments").size()},
              {"concepts", data.at("concepts").size()},
              {"evidence", compact ? 0 : data.at("evidence").size()}}},
            {"request_sha256", sha256_hex(request.dump())},
            {"request", std::move(request)}};
}
} // namespace pdfocr::ocr::kg::consolidation
