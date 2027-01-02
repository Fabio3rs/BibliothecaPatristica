export module pdfocr.ocr.kg_position_review;
import std;
import nlohmann_json;
import pdfocr.ocr.cache_digest;
import pdfocr.ocr.kg_contract;
import pdfocr.ocr.kg_consolidation;
import pdfocr.ocr.kg_index;
import pdfocr.ocr.kg_provider;
import pdfocr.ocr.kg_relation_discovery;
import pdfocr.ocr.kg_relation_judge;
import pdfocr.ocr.kg_single;
import pdfocr.ocr.kg_volume;

namespace pdfocr::ocr::kg::position_review {
using J = nlohmann::json;
using S = std::string;
using Ids = std::set<S>;
void require(bool ok, const S &why) {
    if (!ok) {
        throw std::invalid_argument(why);
    }
}
S str(const J &j) { return j.get<S>(); }
S digest(const J &j) { return sha256_hex(j.dump()); }
const J &schema() {
    static const auto s = parse_json(read_kg_input(
        "tools/knowledge_graph/schemas/kg-position-review-v1.schema.json"));
    return s;
}
J input(const J &req) {
    return parse_json(str(req.at("body").at("messages").at(1).at("content")));
}
S unit(const J &p) {
    auto arg = str(p.at("argument_id"));
    return arg.substr(0, arg.find(':'));
}

export J validate(const J &request, const J &answer, bool truncated = false) {
    J report = {{"valid", false}, {"errors", J::array()}};
    try {
        require(!truncated, "Resposta truncada");
        check_kg_shape(answer, schema());
        auto data = input(request);
        const auto &p = data.at("position");
        require(p.at("id") == answer.at("position_id"), "Posição divergente");
        auto decision = str(answer.at("decision"));
        require((decision == "REVISE") == !answer.at("changes").empty(),
                "Decisão incompatível com mudanças");
        require((decision == "NEEDS_CONTEXT") ==
                    !answer.at("missing_context").empty(),
                "Contexto faltante incompatível");
        const auto &allowed = p.at("evidence_ids");
        auto check_blocks = [&](const J &ids, const J &refs) {
            bool anchored = false;
            for (const auto &id : ids) {
                require(data.at("blocks").contains(str(id)),
                        "Bloco desconhecido: " + str(id));
                for (const auto &ref : refs) {
                    anchored |=
                        data.at("evidence").at(str(ref)).at("locator") == id;
                }
            }
            require(anchored, "Cite o bloco da evidência");
        };
        check_blocks(answer.at("context_ids"), allowed);
        Ids fields;
        bool editorial = false;
        for (const auto &change : answer.at("changes")) {
            auto f = str(change.at("field"));
            require(fields.insert(f).second, "Campo duplicado: " + f);
            const auto &value = change.at("proposed");
            require(p.at(f) == change.at("previous") && p.at(f) != value,
                    "Valor anterior divergente ou mudança vazia: " + f);
            if (f == "presentation") {
                static const Ids modes = {"reported", "quotation", "editorial",
                                          "direct", "uncertain"};
                require(value.is_string() && modes.contains(str(value)),
                        "Apresentação desconhecida");
            } else if (f == "proposition") {
                require(value.is_string(), "Proposição ausente");
            } else {
                require(value.is_null() ||
                            data.at("entities").contains(str(value)),
                        "Entidade desconhecida");
            }
            editorial |= f != "presentation";
            for (const auto &ref : change.at("evidence_ids")) {
                require(std::ranges::find(allowed, ref) != allowed.end(),
                        "Evidência alheia à posição");
            }
            check_blocks(change.at("context_ids"), change.at("evidence_ids"));
        }
        report["requires_human_review"] =
            editorial || decision == "HUMAN_REVIEW";
        report["valid"] = true;
    } catch (const std::exception &e) {
        report["errors"].push_back(e.what());
    }
    return report;
}
export J evaluate(const J &request, const S &raw) {
    return decode_chat(request, raw, "review", [&](const J &a, bool truncated) {
        return validate(request, a, truncated);
    });
}

// A different consolidation can inherit a review queue, never a verdict.
export J diagnose(const J &record, const J &merged, const J &reference,
                  const J &alignment, const Ids &selected) {
    discovery::Source src(record);
    std::map<S, S> mapping;
    std::map<S, Ids> risks;
    std::map<S, S> source_ids;
    std::map<S, Ids> fields;
    if (!merged.is_null()) {
        require(reference.is_null() == alignment.is_null(),
                "Informe referência e alinhamento juntos");
        const discovery::Source origin(reference.is_null() ? record
                                                           : reference);
        require(merged.at("schema_version") == "kg-relation-merge-v1" &&
                    merged.at("work") == src.data.at("work") &&
                    origin.data == src.data &&
                    str(merged.at("consolidation_sha256")) == origin.digest &&
                    str(merged.at("source_request_sha256")) ==
                        origin.request_digest,
                "Origem E3-M incompatível");
        if (!alignment.is_null()) {
            Ids targets;
            for (const auto &row : alignment.at("positions")) {
                const auto &a = row.at("low"), &b = row.at("medium");
                auto from = str(a.at("id")), to = str(b.at("id"));
                require(origin.positions.at(from) == a &&
                            src.positions.at(to) == b &&
                            a.at("argument_id") == b.at("argument_id") &&
                            a.at("evidence_ids").get<Ids>() ==
                                b.at("evidence_ids").get<Ids>() &&
                            mapping.emplace(from, to).second &&
                            targets.insert(to).second,
                        "Alinhamento de posições inválido");
            }
        }
        for (auto group : {"uncertain_positions", "rejected_positions"}) {
            for (const auto &id : merged.at(group)) {
                auto from = str(id);
                require(origin.positions.contains(from),
                        "Posição ausente no E2 de origem");
                auto to = alignment.is_null() ? from : mapping.at(from);
                source_ids[to] = from;
                risks[to].insert(group);
            }
        }
        // Keep diagnostics out of the material supplied to the reviewer.
        for (const auto &pair : merged.at("pairs")) {
            if (!pair.contains("audit")) {
                continue;
            }
            for (const auto &p : pair.at("audit").at("positions")) {
                const auto from = str(p.at("position_id"));
                for (auto field :
                     {"fidelity", "polarity", "scope", "holder", "presenter",
                      "presentation", "sufficiency", "document_identity"}) {
                    if (p.contains(field) && p.at(field) != "supported" &&
                        p.at(field) != "not_applicable") {
                        fields[from].insert(field);
                    }
                }
            }
        }
    } else {
        require(!selected.empty() && reference.is_null() && alignment.is_null(),
                "Informe --merged ou --positions");
    }
    Ids ids = selected;
    if (ids.empty()) {
        for (const auto &[id, _] : risks) {
            ids.insert(id);
        }
    }
    J rows = J::array();
    for (const auto &id : ids) {
        const auto &p = src.positions.at(id);
        J adjacent = J::array();
        for (const auto &other : src.members.at(str(p.at("issue_id")))) {
            if (unit(p) != unit(src.positions.at(other))) {
                adjacent.push_back(other);
            }
        }
        J siblings = J::array();
        for (const auto &q : src.positions) {
            if (q.at("argument_id") == p.at("argument_id") &&
                q.at("id") != p.at("id")) {
                siblings.push_back(q.at("id"));
            }
        }
        rows.push_back(
            {{"position_id", id},
             {"position_sha256", digest(p)},
             {"issue_id", p.at("issue_id")},
             {"argument_id", p.at("argument_id")},
             {"signals", risks[id]},
             {"diagnostic_position_id",
              source_ids.contains(id) ? J(source_ids.at(id)) : J(nullptr)},
             {"diagnostic_fields",
              source_ids.contains(id) ? fields[source_ids.at(id)] : Ids{}},
             {"affected_neighbors", adjacent},
             {"same_argument", siblings}});
    }
    auto priority = [](const J &r) {
        auto ids = r.at("signals").get<Ids>();
        return std::tuple{ids.contains("rejected_positions"),
                          r.at("affected_neighbors").size()};
    };
    std::stable_sort(rows.begin(), rows.end(), [&](const J &a, const J &b) {
        return priority(a) > priority(b);
    });
    return {{"schema_version", "kg-position-review-report-v1"},
            {"work", src.data.at("work")},
            {"consolidation_sha256", src.digest},
            {"source_request_sha256", src.request_digest},
            {"diagnostic_source",
             merged.is_null() ? J(nullptr) : merged.at("consolidation_sha256")},
            {"queue", rows}};
}

export J plan(const ProviderConfig &cfg, const J &record, J report,
              const J &blocks, std::size_t margin, std::size_t budget) {
    discovery::Source src(record);
    require(str(report.at("consolidation_sha256")) == src.digest &&
                str(report.at("source_request_sha256")) == src.request_digest,
            "Fila incompatível");
    relation_judge::Context context(blocks, margin);
    auto system =
        read_kg_input(
            "tools/knowledge_graph/prompts/position_review_v1.system.txt") +
        read_kg_input(
            "tools/knowledge_graph/prompts/document_voice_v1.system.txt");
    J batches = J::array();
    std::size_t total = 0;
    const auto &answer = record.at("result").at("consolidation");
    for (const auto &row : report.at("queue")) {
        auto id = str(row.at("position_id"));
        const auto &pos = src.positions.at(id);
        const auto &arg =
            src.data.at("arguments").at(str(pos.at("argument_id")));
        J data = {{"work", src.data.at("work")},
                  {"position", pos},
                  {"argument", arg},
                  {"entities", src.entities},
                  {"evidence", J::object()},
                  {"blocks", J::object()},
                  {"section_openings", J::object()}};
        for (const auto &issue : answer.at("issues")) {
            if (issue.at("id") == pos.at("issue_id")) {
                data["issue"] = {{"question", issue.at("question")},
                                 {"scope", issue.at("scope")}};
            }
        }
        for (const auto &ref : arg.at("evidence_ids")) {
            auto ev = str(ref);
            const auto &item = src.data.at("evidence").at(ev);
            context.add(data, ev, item);
            auto i = context.index.at(str(item.at("locator")));
            const auto &section = blocks.at(i).at("section");
            while (i && blocks.at(i - 1).at("section") == section) {
                --i;
            }
            const auto &opening = blocks.at(i);
            data["section_openings"][str(section)] = opening.at("id");
            data["blocks"][str(opening.at("id"))] = opening.at("text");
            data["evidence"][ev]["section"] = section;
        }
        auto req = chat_request(cfg, system, data.dump(), schema(),
                                "kg_position_review_v1");
        auto costs = count_kg_tokens(
            {system, data.dump(), req.at("body").at("response_format").dump()});
        auto tokens = costs.at(0) + costs.at(1) + costs.at(2);
        require(tokens <= budget, "Posição excede orçamento: " + id + " (" +
                                      std::to_string(tokens) + ")");
        J meta = {{"kind", "kg-position-review-v1"},
                  {"position_id", id},
                  {"position_sha256", digest(pos)},
                  {"ocr_sha256", digest(data.at("blocks"))},
                  {"work", src.data.at("work")},
                  {"source_request_sha256", src.request_digest},
                  {"consolidation_sha256", src.digest}};
        batches.push_back({{"position_id", id},
                           {"input_tokens", tokens},
                           {"prompt", meta},
                           {"request_sha256", digest(req)},
                           {"request", std::move(req)}});
        total += tokens;
    }
    report["batches"] = std::move(batches);
    report["margin"] = margin;
    report["selected"] = {{"requests", report.at("batches").size()},
                          {"input_tokens", total}};
    return report;
}

// Rebuild the request from the original OCR before accepting a named patch.
// The derived record is local, never an edited provider response.
export J approve(const J &record, const J &plan, const J &report) {
    discovery::Source src(record);
    for (auto key : {"schema_version", "work", "source_request_sha256",
                     "consolidation_sha256", "margin"}) {
        require(plan.at(key) == report.at(key), "Revisão de outra origem");
    }
    require(!plan.at("batches").empty(), "Aprovação sem posições");
    auto answer = record.at("result").at("consolidation");
    J changes = J::array(), removed = J::array();
    Ids changed;
    for (const auto &expected : plan.at("batches")) {
        auto id = str(expected.at("position_id"));
        const J *batch = nullptr;
        for (const auto &item : report.at("batches")) {
            if (item.at("position_id") == expected.at("position_id")) {
                require(!batch, "Revisão duplicada");
                batch = &item;
            }
        }
        require(batch && batch->at("status") == "valid" &&
                    batch->at("prompt") == expected.at("prompt") &&
                    batch->at("request_sha256") ==
                        expected.at("request_sha256"),
                "Pedido ou OCR divergente: " + id);
        const auto &review = batch->at("review");
        require(review.at("decision") == "REVISE" &&
                    str(batch->at("review_sha256")) == digest(review) &&
                    validate(expected.at("request"), review).at("valid") ==
                        true,
                "Proposta inválida: " + id);
        for (auto &pos : answer.at("positions")) {
            if (pos.at("id") != review.at("position_id")) {
                continue;
            }
            for (const auto &change : review.at("changes")) {
                pos[str(change.at("field"))] = change.at("proposed");
            }
            changed.insert(id);
            changes.push_back(
                {{"position_id", id},
                 {"review", review},
                 {"review_sha256", digest(review)},
                 {"request_sha256", batch->at("request_sha256")},
                 {"position_sha256", digest(pos)},
                 {"ocr_sha256", batch->at("prompt").at("ocr_sha256")}});
        }
    }
    J retained = J::array();
    for (const auto &rel : answer.at("relations")) {
        if (changed.contains(str(rel.at("source"))) ||
            changed.contains(str(rel.at("target")))) {
            removed.push_back(rel.at("id"));
        } else {
            retained.push_back(rel);
        }
    }
    answer["relations"] = retained;
    auto check = consolidation::validate(record.at("request"), answer);
    require(check.at("valid") == true, "Revisão incompatível: " + check.dump());
    J revision = {{"parent_sha256", src.digest},
                  {"consolidation_sha256", digest(answer)},
                  {"changes", changes},
                  {"invalidated_relation_ids", removed},
                  {"review_mode", report.at("mode")}};
    return {{"schema_version", "kg-position-revision-v1"},
            {"mode", "editorial_revision"},
            {"prompt", record.at("prompt")},
            {"request", record.at("request")},
            {"request_sha256", src.request_digest},
            {"revision", revision},
            {"result",
             {{"consolidation", answer},
              {"finish_reason", "stop"},
              {"status", "valid"},
              {"validation", check}}}};
}
} // namespace pdfocr::ocr::kg::position_review
