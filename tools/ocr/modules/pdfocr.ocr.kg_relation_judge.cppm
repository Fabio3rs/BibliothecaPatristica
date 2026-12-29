export module pdfocr.ocr.kg_relation_judge;
import std;
import nlohmann_json;
import pdfocr.ocr.cache_digest;
import pdfocr.ocr.kg_contract;
import pdfocr.ocr.kg_consolidation;
import pdfocr.ocr.kg_index;
import pdfocr.ocr.kg_single;
import pdfocr.ocr.kg_provider;
import pdfocr.ocr.kg_volume;
import pdfocr.ocr.kg_spans;

namespace pdfocr::ocr::kg::relation_judge {
using J = nlohmann::json;
using S = std::string;
using N = std::size_t;
using Pair = std::pair<S, S>;
void require(bool ok, const S &why) {
    if (!ok) {
        throw std::invalid_argument(why);
    }
}
S str(const J &v) { return v.get<S>(); }
bool has(const J &list, const J &value) {
    return std::find(list.begin(), list.end(), value) != list.end();
}
J input(const J &request) {
    return parse_json(
        str(request.at("body").at("messages").at(1).at("content")));
}
J schema(const S &version) {
    return parse_json(
        read_kg_input("tools/knowledge_graph/schemas/kg-relation-judge-" +
                      version + ".schema.json"));
}
N tokens(const S &text) { return count_kg_tokens({text}).at(0); }

const std::map<S, std::set<S>> dimensions = {
    {"logical",
     {"EQUIVALENT", "CONTRADICTORY", "PARTIAL_AGREEMENT", "ENTAILS",
      "COMPATIBLE"}},
    {"argumentative", {"SUPPORTS", "OBJECTS_TO", "REFUTES", "QUALIFIES"}},
    {"discursive",
     {"REPLIES_TO", "INTERPRETS", "COMMENTS_ON", "QUOTES", "PARAPHRASES"}},
    {"attribution",
     {"CONFLICTING_ATTRIBUTION", "CORROBORATING_ATTRIBUTION",
      "DISPUTED_ATTRIBUTION"}},
    {"terminological",
     {"LEXICAL_PARALLEL", "CONTEXTUAL_EQUIVALENCE", "TERMINOLOGICAL_DIVERGENCE",
      "TRANSLATION_PARALLEL"}},
};

void citations(const J &data, const J &endpoint, const J &row, const S &id) {
    std::set<S> allowed;
    for (const auto &ref : row.at("evidence_ids")) {
        require(has(endpoint.at("evidence_ids"), ref),
                id + " evidência incompatível: " + str(ref));
        for (const auto &block :
             data.at("evidence").at(str(ref)).at("context")) {
            allowed.insert(str(block));
        }
    }
    for (const auto &block : row.at("context_ids")) {
        require(allowed.contains(str(block)),
                id + " contexto incompatível: " + str(block));
    }
}

export void validate_roles(const J &row) {
    for (const auto &ids : row.at("evidence_roles")) {
        for (const auto &id : ids) {
            require(has(row.at("context_ids"), id),
                    "Bloco de proveniência sem citação");
        }
    }
}

export void validate_axes(const J &data, const J &pair, const J &row,
                          const S &id, bool multiple) {
    std::set<S> seen;
    std::set<std::pair<S, S>> links;
    for (auto field : {"none", "insufficient"}) {
        for (const auto &axis : row.at(field)) {
            require(seen.insert(str(axis)).second, id + " dimensão repetida");
        }
    }
    require(row.at("insufficient").empty() ||
                !row.at("missing_context").empty(),
            id + " contexto faltante não indicado");
    const auto unavailable = seen;
    for (const auto &rel : row.at("relations")) {
        auto axis = str(rel.at("dimension")), pred = str(rel.at("predicate")),
             dir = str(rel.at("direction"));
        require(!unavailable.contains(axis) &&
                    (multiple || !seen.contains(axis)) &&
                    dimensions.at(axis).contains(pred) &&
                    links.emplace(pred, dir).second,
                id + " dimensão incompatível ou repetida");
        seen.insert(axis);
        if (multiple) {
            require(!(links.contains({"OBJECTS_TO", dir}) &&
                      links.contains({"REFUTES", dir})) &&
                        !(links.contains({"EQUIVALENT", dir}) &&
                          links.contains({"PARTIAL_AGREEMENT", dir})),
                    id + " relações redundantes");
        }
        bool directed = axis == "argumentative" || axis == "discursive" ||
                        pred == "ENTAILS" || pred == "DISPUTED_ATTRIBUTION";
        require((directed ? dir == "left_to_right" || dir == "right_to_left"
                          : dir == "symmetric") &&
                    directed !=
                        (rel.at("direction_support") == "not_applicable"),
                id + " direção incompatível");
        for (auto side : {"left", "right"}) {
            const auto &pos = data.at("positions").at(str(pair.at(side)));
            for (const auto &ev : rel.at(S(side) + "_evidence_ids")) {
                require(has(pos.at("evidence_ids"), ev),
                        id + " evidência de relação incompatível");
            }
        }
    }
    require(seen.size() == dimensions.size(), id + " dimensão omitida");
}

export J validate(const J &request, const J &answer, bool truncated = false) {
    J report = {{"valid", false}, {"errors", J::array()}};
    try {
        require(!truncated, "Resposta truncada");
        auto name = str(request.at("body")
                            .at("response_format")
                            .at("json_schema")
                            .at("name"));
        const bool multiple = name == "kg_relation_judge_v24";
        const bool multi = multiple || name == "kg_relation_judge_v22";
        const bool positions = multi || name == "kg_relation_judge_v21";
        check_kg_shape(answer, schema(multiple    ? "v2.4"
                                      : multi     ? "v2.2"
                                      : positions ? "v2.1"
                                                  : "v1"));
        const auto data = input(request);
        if (positions) {
            auto remaining = data.at("positions");
            for (const auto &row : answer.at("positions")) {
                auto id = str(row.at("position_id"));
                require(remaining.contains(id),
                        "Posição desconhecida ou repetida: " + id);
                citations(data, remaining.at(id), row, id);
                if (multiple) {
                    validate_roles(row);
                }
                for (auto field : {"holder", "presenter"}) {
                    require(row.at(field) != "not_applicable" ||
                                remaining.at(id).at(field).is_null(),
                            id + " entidade não avaliada");
                }
                remaining.erase(id);
            }
            require(remaining.empty(), "Posições omitidas");
        }
        auto pending = data.at("pairs");
        for (const auto &row : answer.at("judgments")) {
            auto id = str(row.at("pair_id"));
            require(pending.contains(id),
                    "Par desconhecido ou repetido: " + id);
            if (multi) {
                validate_axes(data, pending.at(id), row, id, multiple);
                pending.erase(id);
                continue;
            }
            if (!positions) {
                for (const auto side : {"left", "right"}) {
                    citations(
                        data,
                        data.at("arguments").at(str(pending.at(id).at(side))),
                        row.at(side), id);
                }
            }
            const auto pred = str(row.at("predicate")),
                       dir = str(row.at("direction"));
            const bool directed = pred == "SUPPORTS" || pred == "OBJECTS_TO" ||
                                  pred == "REPLIES_TO" ||
                                  pred == "INTERPRETS" || pred == "QUALIFIES";
            const bool none = pred == "SAME_TOPIC_ONLY" ||
                              pred == "NO_RELATION" ||
                              pred == "INSUFFICIENT_EVIDENCE";
            require(directed
                        ? (dir == "left_to_right" || dir == "right_to_left")
                        : dir == (none ? "not_applicable" : "symmetric"),
                    id + " direção inválida");
            require(directed !=
                        (row.at("direction_support") == "not_applicable"),
                    id + " avaliação de direção incompatível");
            require(pred != "INSUFFICIENT_EVIDENCE" ||
                        !row.at("missing_context").empty(),
                    id + " contexto faltante não indicado");
            pending.erase(id);
        }
        require(pending.empty(),
                "Pares omitidos: " + std::to_string(pending.size()));
        report["valid"] = true;
    } catch (const std::exception &e) {
        report["errors"].push_back(e.what());
    }
    return report;
}

export J evaluate(const J &request, const S &raw) {
    return decode_chat(request, raw, "audit",
                       [&](const J &answer, bool truncated) {
                           return validate(request, answer, truncated);
                       });
}

struct Candidate {
    J refs = J::array();
    S group;
};
struct Pool {
    std::map<Pair, Candidate> pairs;
    bool precise = false;
    J positions = J::object();
    std::map<S, std::vector<S>> revised;
    std::map<S, S> issues;
    J unresolved = J::array();
    N control_count = 0;
    J data;
    J excluded = J::array();
    Pair key(S a, S b, bool arguments = false) const {
        const auto &index =
            precise && !arguments ? positions : data.at("arguments");
        require(a != b && index.contains(a) && index.contains(b),
                "Par inválido: " + a + " / " + b);
        if (b < a) {
            std::swap(a, b);
        }
        return {a, b};
    }
    void collect(const J &record, const S &source) {
        const auto &req = record.at("request");
        require(sha256_hex(req.dump()) == str(record.at("request_sha256")),
                "Hash de requisição divergente");
        auto payload = input(req);
        require(payload.at("compact") == false &&
                    (data.is_null() || payload == data),
                "Entradas E2 divergentes");
        data = std::move(payload);
        const auto &result = record.at("result");
        const auto &answer = result.at("consolidation");
        auto audit = consolidation::validate(
            req, answer, result.at("finish_reason") != "stop");
        require(audit.contains("eligible_relation_ids"),
                source + " inválida: " + audit.at("errors").dump());
        for (const auto &error : audit.at("errors")) {
            excluded.push_back({{"source", source}, {"reason", error}});
        }
        std::map<S, J> entities;
        for (const auto &entity : answer.at("entities")) {
            entities[str(entity.at("id"))] = {{"label", entity.at("label")},
                                              {"type", entity.at("type")}};
        }
        auto entity = [&](const J &id) -> J {
            return id.is_null() ? J(nullptr) : entities.at(str(id));
        };
        std::map<S, S> args;
        for (const auto &p : answer.at("positions")) {
            auto id = str(p.at("id")), endpoint = source + ":" + id;
            args.emplace(id, precise ? endpoint : str(p.at("argument_id")));
            if (precise) {
                if (source == "new") {
                    revised[str(p.at("argument_id"))].push_back(endpoint);
                    issues[endpoint] = str(p.at("issue_id"));
                }
                positions[endpoint] = {
                    {"argument_id", p.at("argument_id")},
                    {"proposition", p.at("proposition")},
                    {"presentation", p.at("presentation")},
                    {"holder", entity(p.at("holder_id"))},
                    {"presenter", entity(p.at("presenter_id"))},
                    {"evidence_ids", p.at("evidence_ids")}};
            }
        }
        for (const auto &r : answer.at("relations")) {
            if (!has(audit.at("eligible_relation_ids"), r.at("id"))) {
                continue;
            }
            auto from = args.at(str(r.at("source"))),
                 to = args.at(str(r.at("target")));
            auto &item = pairs[key(from, to)];
            item.refs.push_back({{"source", source},
                                 {"id", r.at("id")},
                                 {"from", from},
                                 {"to", to},
                                 {"predicate", r.at("predicate")}});
            item.group = source + "/" + str(r.at("issue_id"));
        }
    }
    void extras(const J &manual, const J &controls, const J &latest) {
        auto add = [&](S a, S b, J ref, S ea = "", S eb = "") {
            auto k = key(a, b, true);
            bool control = ref.at("source") == "control";
            if (precise) {
                std::vector<Pair> choices, shared;
                for (const auto &left : revised[a]) {
                    if (!ea.empty() &&
                        !has(positions.at(left).at("evidence_ids"), ea)) {
                        continue;
                    }
                    for (const auto &right : revised[b]) {
                        if (!eb.empty() &&
                            !has(positions.at(right).at("evidence_ids"), eb)) {
                            continue;
                        }
                        choices.push_back(key(left, right));
                        if (issues.at(left) == issues.at(right)) {
                            shared.push_back(choices.back());
                        }
                    }
                }
                if (!shared.empty()) {
                    choices = std::move(shared);
                }
                if (choices.size() != 1) {
                    unresolved.push_back({{"arguments", {a, b}},
                                          {"reference", ref},
                                          {"candidates", choices}});
                    return;
                }
                k = choices.front();
            }
            if (control) {
                require(!pairs.contains(k),
                        "Controle já presente: " + a + " / " + b);
                ++control_count;
            }
            pairs[k].refs.push_back(ref);
        };
        if (!manual.is_null()) {
            require(manual.at("work") == data.at("work"),
                    "Outra obra no plano de referência");
            for (const auto &link : manual.at("links")) {
                auto endpoint = [&](const J &v) {
                    auto prefix = str(v.at(0)) + ":";
                    auto arg = prefix + str(v.at(1));
                    require(has(data.at("arguments").at(arg).at("evidence_ids"),
                                prefix + str(v.at(2))),
                            "Evidência manual incompatível");
                    return arg;
                };
                auto evidence = [](const J &v) {
                    return str(v.at(0)) + ":" + str(v.at(2));
                };
                add(endpoint(link.at("from")), endpoint(link.at("to")),
                    {{"source", "manual"}, {"label", link.at("relation")}},
                    evidence(link.at("from")), evidence(link.at("to")));
            }
        }
        require(controls.is_array(), "Controles inválidos");
        for (const auto &c : controls) {
            require(c.is_array() && c.size() == 2, "Controle inválido");
            add(str(c.at(0)), str(c.at(1)), {{"source", "control"}});
        }
        for (auto &[k, item] : pairs) {
            if (precise) {
                if (item.group.empty()) {
                    const auto &issue = issues.at(k.first);
                    item.group =
                        issue == issues.at(k.second) ? "new/" + issue : "mixed";
                }
                continue;
            }
            if (item.group.starts_with("new/")) {
                continue;
            }
            N smallest = std::numeric_limits<N>::max();
            for (const auto &issue : latest.at("issues")) {
                const auto &ids = issue.at("argument_ids");
                if (ids.size() < smallest && has(ids, k.first) &&
                    has(ids, k.second)) {
                    smallest = ids.size();
                    item.group = "new/" + str(issue.at("id"));
                }
            }
            if (item.group.empty()) {
                item.group = "mixed";
            }
        }
    }
};

export J load_blocks(const J &report, const S &work, const S &root) {
    const auto volume = report.at("volume").get<S>();
    if (report.at("schema_version") != "kg-boundaries-v2" ||
        !std::regex_match(volume, std::regex("[A-Za-z0-9][A-Za-z0-9._-]*"))) {
        throw std::invalid_argument("Relatório de fronteiras inválido");
    }
    const auto &works = report.at("works");
    const auto row = std::ranges::find_if(
        works, [&](const J &r) { return r.at("work_key").get<S>() == work; });
    if (row == works.end() || row->at("status") != "candidate" ||
        !row->at("blockers").empty() ||
        row->at("manifest").at("work_key").get<S>() != work ||
        row->at("manifest").at("volume").get<S>() != volume) {
        throw std::invalid_argument("Obra ausente ou bloqueada");
    }
    std::map<std::size_t, std::filesystem::path> paths;
    const std::regex page(R"(^.*-([0-9]+)\.txt$)");
    for (const auto &entry :
         std::filesystem::directory_iterator(std::filesystem::path(root) / volume / "text")) {
        auto name = entry.path().filename().string();
        std::smatch m;
        if (std::regex_match(name, m, page) &&
            !paths.emplace(std::stoull(m[1]), entry.path()).second) {
            throw std::invalid_argument("Página duplicada");
        }
    }
    return delimit_work(row->at("manifest"), [&](std::size_t n) {
        return read_kg_input(paths.at(n).string());
    });
}

export struct Context {
    const J &blocks;
    std::map<S, N> index;
    std::vector<N> sizes;
    N margin;
    Context(const J &b, N limit) : blocks(b), margin(limit) {
        std::vector<S> texts;
        for (const auto &block : b) {
            require(index.emplace(str(block.at("id")), texts.size()).second,
                    "Bloco duplicado");
            texts.push_back(str(block.at("text")));
        }
        sizes = count_kg_tokens(texts);
    }
    void add(J &data, const S &id, const J &ev, bool before = true,
             bool after = true) const {
        if (data.at("evidence").contains(id)) {
            return;
        }
        auto loc = str(ev.at("locator"));
        require(index.contains(loc), "Localizador ausente: " + loc);
        N center = index.at(loc), left = center, right = center;
        require(str(blocks.at(center).at("text")).contains(str(ev.at("quote"))),
                "Citação ausente: " + id);
        auto same = [&](N i) {
            return blocks.at(i).at("section") ==
                   blocks.at(center).at("section");
        };
        N remaining = before ? margin : 0;
        while (left && same(left - 1) && sizes[left - 1] <= remaining) {
            remaining -= sizes[--left];
        }
        remaining = after ? margin : 0;
        while (right + 1 < blocks.size() && same(right + 1) &&
               sizes[right + 1] <= remaining) {
            remaining -= sizes[++right];
        }
        J ids = J::array();
        for (N i = left; i <= right; ++i) {
            auto name = str(blocks.at(i).at("id"));
            data["blocks"][name] = blocks.at(i).at("text");
            ids.push_back(name);
        }
        data["evidence"][id] = {
            {"locator", loc}, {"quote", ev.at("quote")}, {"context", ids}};
    }
};

export J plan(const ProviderConfig &config, const J &old_record,
              const J &new_record, const J &manual, const J &controls,
              const J &blocks, N margin, N budget, S variant = "j2",
              bool reverse = false) {
    require(variant == "j2" || variant == "j2.1" || variant == "j2.2" ||
                variant == "j2.3",
            "Variante desconhecida");
    Pool pool;
    pool.precise = variant != "j2";
    pool.collect(old_record, "old");
    pool.collect(new_record, "new");
    N union_count = pool.pairs.size();
    pool.extras(manual, controls, new_record.at("result").at("consolidation"));
    require(!pool.pairs.empty(), "Sem pares");
    Context context(blocks, margin);
    auto spec = [&](S version, S name) {
        auto system =
            read_kg_input("tools/knowledge_graph/prompts/judge_relations_" +
                          version + ".system.txt");
        if (pool.precise) {
            system = read_kg_input("tools/knowledge_graph/prompts/"
                                   "judge_positions.system.txt") +
                     system;
        }
        if (variant == "j2.3" && version == "v2.2") {
            system += read_kg_input(
                "tools/knowledge_graph/prompts/document_voice_v1.system.txt");
        }
        auto contract = schema(version);
        auto sample = chat_request(config, system, "", contract, name);
        auto cost = tokens(system) +
                    tokens(sample.at("body").at("response_format").dump());
        return std::tuple{system, contract, name, cost};
    };
    auto [system, contract, name, fixed] =
        pool.precise ? spec("v2.1", "kg_relation_judge_v21")
                     : spec("v1", "kg_relation_judge_v1");
    N reserve = fixed;
    if (pool.precise) {
        auto multi = spec("v2.2", "kg_relation_judge_v22");
        reserve = std::max(fixed, std::get<3>(multi));
        if (variant == "j2.2" || variant == "j2.3") {
            std::tie(system, contract, name, fixed) = std::move(multi);
        }
    }
    J batches = J::array();
    std::map<S, std::vector<Pair>> groups;
    for (const auto &[k, v] : pool.pairs) {
        groups[v.group].push_back(k);
    }
    N total = 0, baseline = 0, individual = 0, individual_blocks = 0,
      packed_blocks = 0;
    std::set<S> seen_blocks;
    for (const auto &[group, keys] : groups) {
        auto make = [&](N begin, N end) {
            J data = {{"work", pool.data.at("work")},
                      {"pairs", J::object()},
                      {"arguments", J::object()},
                      {"evidence", J::object()},
                      {"blocks", J::object()}};
            J refs = J::object();
            std::map<S, S> aliases;
            auto alias = [&](const S &key) {
                if (!pool.precise) {
                    return key;
                }
                return aliases
                    .try_emplace(key, "v" + std::to_string(aliases.size() + 1))
                    .first->second;
            };
            for (N i = begin; i < end; ++i) {
                const auto &[a, b] = keys.at(i);
                auto id = "p" + std::to_string(i - begin + 1);
                auto left = alias(a), right = alias(b);
                if (reverse) {
                    std::swap(left, right);
                }
                data["pairs"][id] = {{"left", left}, {"right", right}};
                refs[id] = pool.pairs.at(keys.at(i)).refs;
                if (pool.precise) {
                    for (auto &ref : refs[id]) {
                        ref["endpoints"] = {{alias(a), a}, {alias(b), b}};
                    }
                }
                for (const auto &endpoint : {a, b}) {
                    S arg = endpoint;
                    if (pool.precise) {
                        const auto &pos = pool.positions.at(endpoint);
                        data["positions"][alias(endpoint)] = pos;
                        arg = str(pos.at("argument_id"));
                    }
                    const auto &original = pool.data.at("arguments").at(arg);
                    data["arguments"][arg] = {
                        {"text", original.at("text")},
                        {"speaker", original.at("speaker")},
                        {"stance", original.at("stance")},
                        {"evidence_ids", original.at("evidence_ids")}};
                    for (const auto &ev : original.at("evidence_ids")) {
                        context.add(data, str(ev),
                                    pool.data.at("evidence").at(str(ev)));
                    }
                }
            }
            return std::pair{data, refs};
        };
        for (N i = 0; i < keys.size(); ++i) {
            auto one = make(i, i + 1).first;
            individual += fixed + tokens(one.dump());
            individual_blocks += one.at("blocks").size();
        }
        for (N start = 0; start < keys.size();) {
            N end = keys.size();
            auto [data, refs] = make(start, end);
            N cost = fixed + tokens(data.dump());
            while (cost + reserve - fixed > budget && end > start + 1) {
                --end;
                std::tie(data, refs) = make(start, end);
                cost = fixed + tokens(data.dump());
            }
            require(cost + reserve - fixed <= budget,
                    "Par excede orçamento de entrada: " + group +
                        " precisa de " +
                        std::to_string(cost + reserve - fixed));
            auto req =
                chat_request(config, system, data.dump(), contract, name);
            auto hash = sha256_hex(req.dump());
            auto &ocr = data.at("blocks");
            for (auto it = ocr.begin(); it != ocr.end(); ++it) {
                seen_blocks.insert(it.key());
            }
            packed_blocks += ocr.size();
            total += cost;
            J row = {{"batch", batches.size() + 1},
                     {"group", group},
                     {"pairs", end - start},
                     {"blocks", ocr.size()},
                     {"evidence", data.at("evidence").size()},
                     {"input_tokens", cost},
                     {"references", refs},
                     {"request_sha256", hash},
                     {"request", std::move(req)}};
            data.erase("blocks");
            for (auto &ev : data.at("evidence")) {
                ev.erase("context");
            }
            baseline += fixed + tokens(data.dump());
            batches.push_back(std::move(row));
            start = end;
        }
    }
    J totals = {
        {"union_pairs", union_count},
        {"manual_added", pool.pairs.size() - pool.control_count - union_count},
        {"controls", pool.control_count},
        {"pairs", pool.pairs.size()},
        {"groups", groups.size()},
        {"requests", batches.size()},
        {"input_tokens", total},
        {"fixed_per_request", fixed},
        {"without_context_tokens", baseline},
        {"individual_input_tokens", individual},
        {"saved_tokens", individual - total},
        {"unique_blocks", seen_blocks.size()},
        {"packed_blocks", packed_blocks},
        {"individual_blocks", individual_blocks}};
    return {{"schema_version",
             pool.precise ? "kg-relation-plan-v2" : "kg-relation-plan-v1"},
            {"variant", variant},
            {"reverse", reverse},
            {"unresolved", pool.unresolved},
            {"work", pool.data.at("work")},
            {"margin", margin},
            {"input_budget", budget},
            {"encoding", "o200k_base"},
            {"excluded", pool.excluded},
            {"totals", totals},
            {"batches", std::move(batches)}};
}

S classification(const J &j, const J &pair, const J &assessments, J &ref) {
    const std::map<S, S> synonyms = {{"EQUIVALENT_TO", "EQUIVALENT"},
                                     {"CONTRADICTS", "CONTRADICTORY"},
                                     {"PARTIALLY_AGREES", "PARTIAL_AGREEMENT"}};
    auto expected = str(ref.at("predicate"));
    const bool multi = j.contains("relations");
    if (multi && synonyms.contains(expected)) {
        expected = synonyms.at(expected);
    }
    J relations = multi ? j.at("relations") : J::array({j});
    // J2.4 is a local report. Keep the historical strict verdict below.
    J diagnostic = {
        {"predicate_match", false},           {"direction_match", nullptr},
        {"predicate_support", nullptr},       {"direction_support", nullptr},
        {"sufficiency", j.at("sufficiency")}, {"endpoint_issues", J::object()}};
    for (const auto &r : relations) {
        if (str(r.at("predicate")) != expected) {
            continue;
        }
        const auto &dir = r.at("direction");
        diagnostic["predicate_match"] = true;
        diagnostic["direction_match"] =
            dir == "symmetric" ||
            ref.at("from") ==
                ref.at("endpoints")
                    .at(str(
                        pair.at(dir == "left_to_right" ? "left" : "right")));
        diagnostic["predicate_support"] = r.at("predicate_support");
        diagnostic["direction_support"] = r.at("direction_support");
        break;
    }
    bool partial = false, unknown = false, invalid = false;
    auto assess = [&](const J &v) {
        invalid |= v == "unsupported";
        unknown |= v == "insufficient_context";
        partial |= v == "partially_supported";
    };
    for (auto side : {"left", "right"}) {
        const auto &pos = assessments.at(str(pair.at(side)));
        for (auto field : {"fidelity", "holder", "presenter", "presentation",
                           "polarity", "scope", "sufficiency"}) {
            auto &value = pos.at(field);
            assess(value);
            if (value != "supported" && value != "not_applicable") {
                diagnostic["endpoint_issues"][side][field] = value;
            }
        }
    }
    ref["assessment"] = std::move(diagnostic);
    ref["agreement"] = false;
    if (invalid) {
        return "INVALID_ENDPOINT";
    }
    if (unknown) {
        return "UNRESOLVED";
    }
    assess(j.at("sufficiency"));
    if (j.at("sufficiency") == "not_applicable" || unknown ||
        j.value("predicate", "") == "INSUFFICIENT_EVIDENCE") {
        return "UNRESOLVED";
    }
    if (invalid) {
        return "UNSUPPORTED";
    }
    auto supported = [](const J &r) {
        return r.at("predicate_support") == "supported" &&
               (r.at("direction") == "symmetric" ||
                r.at("direction_support") == "supported");
    };
    const auto supported_count =
        std::count_if(relations.begin(), relations.end(), supported);
    for (const auto &r : relations) {
        if (str(r.at("predicate")) != expected) {
            continue;
        }
        assess(r.at("predicate_support"));
        assess(r.at("direction_support"));
        if (unknown) {
            return "UNRESOLVED";
        }
        if (invalid || r.at("predicate_support") == "not_applicable") {
            return "UNSUPPORTED";
        }
        if (ref.at("assessment").at("direction_match") == false) {
            return "DIRECTION_MISMATCH";
        }
        if (partial) {
            return "PARTIALLY_CONFIRMED";
        }
        ref["agreement"] = true;
        return supported_count > 1 ? "CONFIRMED_WITH_ADDITIONS" : "CONFIRMED";
    }
    if (multi) {
        for (const auto &axis : j.at("insufficient")) {
            if (dimensions.at(str(axis)).contains(expected)) {
                return "UNRESOLVED";
            }
        }
    }
    if (j.value("predicate", "") == "SAME_TOPIC_ONLY" ||
        (relations.empty() && j.at("shared_issue") == "supported" &&
         j.at("insufficient").empty())) {
        return "TOPIC_ONLY";
    }
    if (!supported_count && std::ranges::any_of(relations, [](const J &r) {
            return r.at("predicate_support") == "insufficient_context" ||
                   r.at("direction_support") == "insufficient_context";
        })) {
        return "UNRESOLVED";
    }
    return !supported_count || j.value("predicate", "") == "NO_RELATION"
               ? "UNSUPPORTED"
               : "RECLASSIFIED";
}

// Verify a historical batch against the reconstructed J2.2 request. For
// J2.3 the sole permitted change is the shared document-voice instruction.
export J previous_answer(const J &batch, const J &prior, bool voice) {
    auto request = batch.at("request");
    if (voice) {
        auto &system = request.at("body").at("messages").at(0).at("content");
        auto message = str(system);
        auto suffix = read_kg_input(
            "tools/knowledge_graph/prompts/document_voice_v1.system.txt");
        require(!suffix.empty() && message.ends_with(suffix),
                "Instruções J2.3 incompatíveis");
        system = message.substr(0, message.size() - suffix.size());
    }
    require(prior.at("status") == "valid" &&
                prior.at("validation").at("valid") == true &&
                prior.at("batch") == batch.at("batch") &&
                prior.at("references") == batch.at("references") &&
                sha256_hex(request.dump()) == str(prior.at("request_sha256")),
            "Histórico J2.2 incompatível no lote " + batch.at("batch").dump());
    J answer = {{"schema_version", "kg-relation-judge-v2.2"},
                {"positions", prior.at("positions")},
                {"judgments", J::array()}};
    for (const auto &item : prior.at("comparisons")) {
        answer["judgments"].push_back(item.at("judgment"));
    }
    auto audit = validate(request, answer);
    require(audit.at("valid") == true,
            "Resposta histórica inválida: " + audit.at("errors").dump());
    return answer;
}

export S cohort(const J &position) {
    bool accepted = true;
    for (auto key : {"holder", "presenter", "presentation", "scope", "fidelity",
                     "polarity", "sufficiency"}) {
        const auto &value = position.at(key);
        if (value == "unsupported") {
            return "rejected";
        }
        if (value != "supported" && value != "not_applicable") {
            accepted = false;
        }
    }
    if (position.contains("document_identity")) {
        if (position.at("document_identity") == "unsupported") {
            return "rejected";
        }
        accepted &= position.at("document_identity") == "supported";
    }
    return accepted ? "control" : "uncertain";
}

// Comparisons are computed locally after the judge commits its classification.
export J compare(const J &batch, const J &answer) {
    auto data = input(batch.at("request"));
    J rows = J::array();
    J assessments = J::object();
    if (answer.contains("positions")) {
        for (const auto &p : answer.at("positions")) {
            assessments[str(p.at("position_id"))] = p;
        }
    }
    for (const auto &j : answer.at("judgments")) {
        auto id = str(j.at("pair_id"));
        const auto &pair = data.at("pairs").at(id);
        auto refs = batch.at("references").at(id);
        for (auto &ref : refs) {
            if (!ref.contains("predicate")) {
                continue;
            }
            if (!assessments.empty()) {
                ref["classification"] =
                    classification(j, pair, assessments, ref);
                continue;
            }
            const auto &dir = j.at("direction");
            bool aligned =
                dir == "symmetric" ||
                (dir == "left_to_right" && ref.at("from") == pair.at("left")) ||
                (dir == "right_to_left" && ref.at("from") == pair.at("right"));
            ref["agreement"] =
                ref.at("predicate") == j.at("predicate") && aligned;
        }
        rows.push_back({{"pair", pair}, {"references", refs}, {"judgment", j}});
    }
    return rows;
}
} // namespace pdfocr::ocr::kg::relation_judge
