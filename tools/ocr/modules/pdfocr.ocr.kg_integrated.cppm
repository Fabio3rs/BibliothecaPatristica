export module pdfocr.ocr.kg_integrated;
import std;
import nlohmann_json;
import pdfocr.ocr.cache_digest;
import pdfocr.ocr.kg_contract;
import pdfocr.ocr.kg_index;
import pdfocr.ocr.kg_provider;
import pdfocr.ocr.kg_single;
import pdfocr.ocr.kg_unicode;
import pdfocr.ocr.kg_volume;

namespace pdfocr::ocr::kg::integrated {
using J = nlohmann::json;
using S = std::string;
using Ids = std::set<S>;
using N = std::size_t;

void require(bool ok, const S &why) {
    if (!ok) {
        throw std::invalid_argument(why);
    }
}
const S &str(const J &value) { return value.get_ref<const S &>(); }

J schema(bool thematic) {
    return parse_json(read_kg_input(
        thematic
            ? "tools/knowledge_graph/schemas/kg-thematic-v1.schema.json"
            : "tools/knowledge_graph/schemas/kg-integrated-v1.schema.json"));
}

export J prepare(const ProviderConfig &config, const S &mode, const S &variant,
                 const J &manifest, J blocks, const J &pages,
                 bool cross_issue = false) {
    const bool thematic = variant == "e4-c", hints = variant != "e4-a";
    require(!thematic || !cross_issue, "E4-C não extrai posições");
    require(thematic || variant == "e4-b" || variant == "e4-a",
            "Variante E4 inválida");
    require(config.format == "schema" && config.provider != "ollama" &&
                config.max_tokens <= planning::output_tokens,
            "Confira o contrato e o limite de saída");
    const auto &spans = manifest.at("spans");
    require(blocks.is_array() && !blocks.empty() &&
                blocks.size() == spans.size(),
            "Recorte inconsistente");
    J meta = {{"kind", "kg-integrated-run-v1"},
              {"variant", variant},
              {"work", manifest.at("work_key")},
              {"volume", manifest.at("volume")},
              {"manifest", manifest},
              {"ocr_sha256", sha256_hex(blocks.dump())}};
    std::set<int> numbers;
    for (N i = 0; i < blocks.size(); ++i) {
        const auto &span = spans.at(i);
        const int page = span.at("page").get<int>();
        numbers.insert(page);
        blocks[i]["id"] = i + 1;
    }
    J data = J::object(), segments = J::array();
    if (!thematic) {
        data = {{"blocks", std::move(blocks)}, {"target", "all"}};
    }
    if (hints) {
        J generations = J::object();
        for (int page : numbers) {
            const auto key = std::to_string(page);
            const auto &g = pages.at(key);
            require(g.at("ocr_match") == "verified" &&
                        (g.at("status") == "valid" ||
                         g.at("status") == "metadata_pending") &&
                        g.at("segments").is_array() &&
                        !g.at("segments").empty(),
                    "Resumo ausente ou OCR divergente na página " + key);
            if (generations.empty()) {
                meta["summary_run"] = g.at("run");
            }
            require(g.at("run") == meta.at("summary_run"), "Mudança de run v2");
            generations[key] = {{"id", g.at("id")},
                                {"status", g.at("status")},
                                {"output_hash", g.at("output_hash")},
                                {"source_hash", g.at("source_hash")}};
            N index = 0;
            for (const auto &s : g.at("segments")) {
                require(!blank(str(s.at("summary"))) &&
                            !blank(str(s.at("kind"))),
                        "Segmento v2 vazio em " + key);
                segments.push_back(
                    J::array({page, "s" + std::to_string(++index), s.at("kind"),
                              s.at("summary")}));
            }
        }
        meta["generations"] = std::move(generations);
        meta["segments_sha256"] = sha256_hex(segments.dump());
        data[thematic ? "segments" : "hints"] = segments;
    }
    auto system = read_kg_input(
        thematic ? "tools/knowledge_graph/prompts/thematic_v1.system.txt"
                 : "tools/knowledge_graph/prompts/integrated_v1.system.txt");
    if (cross_issue) {
        // Keep the original system message byte-identical for E4 replays.
        constexpr std::string_view rule =
            "Proponha relações somente entre posições distintas da mesma "
            "questão.";
        const auto at = system.find(rule);
        require(at != S::npos, "Regra de escopo E4 ausente");
        system.replace(
            at, rule.size(),
            read_kg_input(
                "tools/knowledge_graph/prompts/integrated_cross_issue_v1.txt"));
        meta["cross_issue"] = true;
    }
    const auto contract = schema(thematic);
    const auto user = data.dump();
    auto request =
        chat_request(config, system, user, contract,
                     thematic ? "kg_thematic_v1" : "kg_integrated_v1");
    meta["system_sha256"] = sha256_hex(system);
    meta["user_sha256"] = sha256_hex(user);
    meta["schema_sha256"] = sha256_hex(contract.dump());
    const auto sizes = count_kg_tokens(
        {system, user, request.at("body").at("response_format").dump()});
    const auto total = sizes[0] + sizes[1] + sizes[2];
    require(total + config.max_tokens <= planning::context_tokens,
            "Recorte excede a janela");
    return {{"mode", mode},
            {"prompt", meta},
            {"tokens",
             {{"encoding", "o200k_base"},
              {"system", sizes[0]},
              {"user", sizes[1]},
              {"response_format", sizes[2]},
              {"input", total},
              {"output_limit", config.max_tokens},
              {"input_plus_limit", total + config.max_tokens}}},
            {"counts",
             {{"pages", numbers.size()},
              {"blocks", thematic ? 0 : spans.size()},
              {"segments", segments.size()}}},
            {"request_sha256", sha256_hex(request.dump())},
            {"request", std::move(request)}};
}

void check_refs(const J &refs, const Ids &allowed, const S &where) {
    for (const auto &ref : refs) {
        require(allowed.contains(str(ref)),
                where + ": referência desconhecida " + str(ref));
    }
}

Ids ids(const J &rows, char prefix) {
    Ids keys;
    const std::regex pattern(S(1, prefix) + "[1-9][0-9]*");
    for (const auto &row : rows) {
        const auto &id = str(row.at("id"));
        require(std::regex_match(id, pattern) && keys.insert(id).second,
                "ID inválido ou repetido: " + id);
    }
    return keys;
}

void thematic_graph(const J &input, const J &graph, J &report) {
    Ids segments, covered;
    std::map<S, int> page;
    std::set<int> pages;
    for (const auto &s : input.at("segments")) {
        auto key = "p" + s.at(0).dump() + ":" + str(s.at(1));
        segments.insert(key);
        page[key] = s.at(0).get<int>();
    }
    const auto &nodes = graph.at("nodes");
    ids(nodes, 'n');
    std::map<S, Ids> refs;
    std::map<S, S> types;
    for (const auto &n : nodes) {
        const auto &id = str(n.at("id"));
        types[id] = str(n.at("type"));
        check_refs(n.at("refs"), segments, id);
        for (const auto &ref : n.at("refs")) {
            refs[id].insert(str(ref));
            covered.insert(str(ref));
            pages.insert(page.at(str(ref)));
        }
    }
    std::set<std::pair<S, S>> seen;
    for (const auto &r : graph.at("relations")) {
        const auto &from = str(r.at("source")), &to = str(r.at("target"));
        require(from != to && types.contains(from) && types.contains(to) &&
                    seen.emplace(from, to).second,
                "Ligação temática inválida ou repetida: " + from + " / " + to);
        require(types.at(to) ==
                    (r.at("predicate") == "ABOUT" ? "topic" : "question"),
                "Destino temático incompatível: " + to);
        check_refs(r.at("refs"), refs.at(from), from);
        check_refs(r.at("refs"), refs.at(to), to);
    }
    for (const auto &w : graph.at("warnings")) {
        check_refs(w.at("refs"), segments, "warning");
    }
    report["counts"]["segments_referenced"] = covered.size();
    report["counts"]["pages_referenced"] = pages.size();
    report["source"] = "summary_segment";
}

N unique_offset(const S &text, const S &part) {
    const auto start = text.find(part);
    require(start != S::npos, "Trecho ausente do OCR");
    require(text.find(part, start + 1) == S::npos, "Trecho ambíguo no bloco");
    return start;
}

J resolve(const J &e, const J &blocks, const J &manifest) {
    auto num = e.at("block").get<N>();
    require(num > 0 && num <= blocks.size(), "Bloco inexistente");
    const auto &span = manifest.at("spans").at(num - 1);
    const auto &text = str(blocks.at(num - 1).at("text"));
    N first, last;
    bool short_anchor = false;
    const auto &passage = e.at("passage");
    if (passage.contains("quote")) {
        const auto &quote = str(passage.at("quote"));
        first = unique_offset(text, quote);
        last = first + quote.size();
    } else {
        const auto &a = str(passage.at("start")), &b = str(passage.at("end"));
        for (const auto *part : {&a, &b}) {
            std::istringstream words(*part);
            S word;
            for (int i = 0; i < 4; ++i) {
                if (!(words >> word)) {
                    short_anchor = true;
                    break;
                }
            }
        }
        first = unique_offset(text, a);
        const auto end = unique_offset(text, b);
        require(first + a.size() <= end, "Âncoras invertidas ou sobrepostas");
        last = end + b.size();
    }
    const auto cuts = grapheme_boundaries(text);
    require(cuts[first] && cuts[last], "Corte dentro de grafema");
    const auto base = span.at("start_byte").get<N>();
    return {{"id", e.at("id")},
            {"short_anchor", short_anchor},
            {"source", "ocr_block"},
            {"locator", std::format("{}:p{}:{}@{}", str(manifest.at("volume")),
                                    span.at("page").dump(),
                                    str(span.at("block_id")), base)},
            {"section", span.at("section")},
            {"page", span.at("page")},
            {"start_byte", base + first},
            {"end_byte", base + last},
            {"quote", text.substr(first, last - first)}};
}
void documentary_graph(const J &input, const J &graph, const J &manifest,
                       bool cross_issue, J &report) {
    const auto entities = ids(graph.at("entities"), 'n'),
               concepts = ids(graph.at("concepts"), 'g'),
               issues = ids(graph.at("issues"), 'q'),
               positions = ids(graph.at("positions"), 'p');
    Ids known = entities;
    for (const auto *group : {&concepts, &issues, &positions}) {
        known.insert(group->begin(), group->end());
    }
    for (const auto &c : graph.at("concepts")) {
        for (const auto &link : c.at("links")) {
            require(concepts.contains(str(link.at("target"))) &&
                        link.at("target") != c.at("id"),
                    "Ligação de conceito inválida em " + str(c.at("id")));
        }
    }
    std::set<N> evidence, located;
    std::set<int> pages;
    J resolved = J::array(), sections = J::object();
    report["source"] = "ocr_block";
    report["short_anchor_ids"] = J::array();
    for (const auto &block : input.at("blocks")) {
        const auto &section = str(block.at("section"));
        known.insert(section);
        sections[section] = 0;
    }
    for (const auto &e : graph.at("evidence")) {
        const auto id = e.at("id").get<N>();
        require(e.at("id") > 0 && evidence.insert(id).second,
                "ID de evidência inválido ou repetido");
        const auto key = "e" + std::to_string(id);
        known.insert(key);
        try {
            auto row = resolve(e, input.at("blocks"), manifest);
            located.insert(id);
            if (row.at("short_anchor") == true) {
                report["short_anchor_ids"].push_back(id);
            }
            pages.insert(row.at("page").get<int>());
            auto &count = sections.at(str(row.at("section")));
            count = count.get<N>() + 1;
            resolved.push_back(std::move(row));
        } catch (const std::invalid_argument &error) {
            report["errors"].push_back(key + ": " + error.what());
        }
    }
    report["counts"]["pages_referenced"] = pages.size();
    report["counts"]["resolved"] = resolved.size();
    report["by_section"] = std::move(sections);
    report["resolved"] = std::move(resolved);
    std::map<S, S> question;
    std::map<S, std::set<N>> support;
    std::map<S, Ids> by_concept;
    Ids pending;
    for (const auto &p : graph.at("positions")) {
        const auto &id = str(p.at("id"));
        const auto &q = str(p.at("issue_id"));
        require(issues.contains(q), id + ": questão desconhecida " + q);
        question[id] = q;
        for (auto field : {"holder_id", "presenter_id"}) {
            const auto &who = p.at(field);
            require(who.is_null() || entities.contains(str(who)),
                    id + ": entidade desconhecida em " + field);
        }
        check_refs(p.at("concepts"), concepts, id);
        for (const auto &g : p.at("concepts")) {
            by_concept[str(g)].insert(id);
        }
        for (const auto &ref : p.at("evidence")) {
            require(ref > 0 && evidence.contains(ref.get<N>()),
                    id + ": evidência inexistente " + ref.dump());
            support[id].insert(ref.get<N>());
            if (!located.contains(ref.get<N>())) {
                pending.insert(id);
            }
        }
    }
    // Candidate pairs are undirected. Sharing a concept is only a retrieval
    // cue.
    std::map<std::pair<S, S>, Ids> bridges;
    for (const auto &[g, group] : by_concept) {
        for (auto left = group.begin(); left != group.end(); ++left) {
            for (auto right = std::next(left); right != group.end(); ++right) {
                if (question.at(*left) != question.at(*right)) {
                    bridges[{*left, *right}].insert(g);
                }
            }
        }
    }
    std::set<std::pair<S, S>> linked;
    N across = 0;
    std::set<std::tuple<S, S, S>> seen;
    for (const auto &r : graph.at("relations")) {
        auto from = str(r.at("source")), to = str(r.at("target"));
        const auto &pred = str(r.at("predicate"));
        require(from != to && positions.contains(from) &&
                    positions.contains(to),
                "Posições incompatíveis: " + from + " / " + to);
        if (question.at(from) != question.at(to)) {
            const auto pair = std::minmax(from, to);
            require(cross_issue && bridges.contains(pair),
                    "Questões distintas sem permissão ou conceito comum: " +
                        from + " / " + to);
            linked.insert(pair);
            ++across;
        }
        for (auto side : {"source", "target"}) {
            const auto &id = str(r.at(side));
            for (const auto &ref : r.at(S(side) + "_refs")) {
                require(ref > 0 && support.at(id).contains(ref.get<N>()),
                        "Evidência " + ref.dump() + " alheia a " + id);
            }
        }
        if ((pred == "CONTRADICTS" || pred == "PARTIALLY_AGREES" ||
             pred == "EQUIVALENT_TO" || pred == "CONFLICTING_ATTRIBUTION" ||
             pred == "LEXICAL_PARALLEL") &&
            from > to) {
            std::swap(from, to);
        }
        require(seen.emplace(from, to, pred).second,
                "Relação repetida: " + from + " " + pred + " " + to);
    }
    for (const auto &w : graph.at("warnings")) {
        check_refs(w.at("source_ids"), known, "warning");
    }
    report["pending_positions"] = pending;
    report["counts"]["cross_issue_relations"] = across;
    auto &candidates = report["cross_issue_candidates"] = J::array();
    for (const auto &[pair, shared] : bridges) {
        const auto &[left, right] = pair;
        if (!linked.contains(pair) && !pending.contains(left) &&
            !pending.contains(right)) {
            candidates.push_back(
                {{"left", left}, {"right", right}, {"concepts", shared}});
        }
    }
    report["counts"]["cross_issue_candidates"] = candidates.size();
}

export J validate(const J &out, const J &graph, bool truncated = false) {
    J report = {{"valid", false},
                {"review_required", true},
                {"errors", J::array()},
                {"counts", J::object()}};
    try {
        require(!truncated, "Resposta truncada");
        const auto &meta = out.at("prompt");
        const bool thematic = meta.at("variant") == "e4-c";
        const auto input = parse_json(str(
            out.at("request").at("body").at("messages").at(1).at("content")));
        check_kg_shape(graph, schema(thematic));
        for (const auto &[key, rows] : graph.get_ref<const J::object_t &>()) {
            if (rows.is_array()) {
                report["counts"][key] = rows.size();
            }
        }
        if (thematic) {
            thematic_graph(input, graph, report);
        } else {
            documentary_graph(input, graph, meta.at("manifest"),
                              meta.value("cross_issue", false), report);
        }
        report["valid"] = report.at("errors").empty();
    } catch (const std::exception &e) {
        report["errors"].push_back(e.what());
    }
    return report;
}
} // namespace pdfocr::ocr::kg::integrated
