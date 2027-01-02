export module pdfocr.ocr.kg_anchors;
import std;
import nlohmann_json;
import pdfocr.ocr.cache_digest;
import pdfocr.ocr.kg_contract;
import pdfocr.ocr.kg_unicode;
import pdfocr.ocr.kg_provider;
import pdfocr.ocr.kg_single;

export namespace pdfocr::ocr::kg::anchors {
using J = nlohmann::json;
using S = std::string;
using Range = std::pair<std::size_t, std::size_t>;

struct Block {
    S text, page, physical;
    std::size_t base;
    std::vector<bool> cuts;
    std::vector<Range> words;
    Block(const S &id, S value)
        : text(std::move(value)), cuts(grapheme_boundaries(text)) {
        auto at = id.rfind('@');
        auto colon = id.rfind(':');
        if (at == S::npos || colon >= at || blank(text)) {
            throw std::invalid_argument("Bloco inválido: " + id);
        }
        physical = id.substr(0, at);
        page = id.substr(0, colon);
        auto end = id.data() + id.size();
        auto parsed = std::from_chars(id.data() + at + 1, end, base);
        if (parsed.ec != std::errc{} || parsed.ptr != end ||
            base > std::numeric_limits<std::size_t>::max() - text.size()) {
            throw std::invalid_argument("Base UTF-8 inválida");
        }
        for (const auto &g : glyphs(text)) {
            if (g.letter || g.digit) {
                if (!words.empty() && words.back().second == g.start) {
                    words.back().second = g.end;
                } else {
                    words.emplace_back(g.start, g.end);
                }
            }
        }
    }
    // Two occurrences suffice to establish ambiguity.
    std::vector<std::size_t> find(std::string_view quote) const {
        std::vector<std::size_t> hits;
        if (!quote.empty()) {
            for (auto pos = text.find(quote); pos != S::npos;
                 pos = text.find(quote, pos + 1)) {
                if (cuts[pos] && cuts[pos + quote.size()]) {
                    hits.push_back(pos);
                    if (hits.size() == 2) {
                        break;
                    }
                }
            }
        }
        return hits;
    }
};
struct Evidence {
    S id, locator;
    Range span;
};
struct Experiment {
    J input, targets = J::array();
    std::map<S, Block> blocks;
    std::map<S, Evidence> evidence;
    std::map<S, J> expected;
    S hash, work;
    explicit Experiment(const J &record) {
        const auto &request = record.at("request");
        const auto &result = record.at("result");
        const auto &index = result.at("index");
        if (record.at("prompt").at("kind") != "kg-work-index-v1" ||
            record.at("request_sha256") != sha256_hex(request.dump()) ||
            result.at("finish_reason") != "stop" ||
            index.at("schema_version") != "kg-work-index-v1" ||
            !result.at("validation").at("schema_valid").get<bool>()) {
            throw std::invalid_argument(
                "Exige registro kg-work-index-v1 completo e íntegro");
        }
        const auto raw = parse_json(result.at("raw_response").get<S>());
        if (parse_json(
                raw.at("choices").at(0).at("message").at("content").get<S>()) !=
            index) {
            throw std::invalid_argument("Índice diverge da resposta original");
        }
        work = record.at("prompt").at("work_key").get<S>();
        hash = sha256_hex(request.dump() + index.dump());
        input = parse_json(
            request.at("body").at("messages").at(1).at("content").get<S>());
        for (const auto &b : input.at("blocks")) {
            auto id = b.at("id").get<S>();
            if (!blocks.try_emplace(id, id, b.at("text").get<S>()).second) {
                throw std::invalid_argument("Bloco repetido");
            }
        }
        for (const auto *list : {&std::as_const(input).at("evidence"),
                                 &index.at("extra_evidence")}) {
            for (const auto &ev : *list) {
                auto id = ev.at("id").get<S>(), loc = ev.at("locator").get<S>(),
                     q = ev.at("quote").get<S>();
                auto hits = blocks.at(loc).find(q);
                if (hits.size() != 1 ||
                    !evidence
                         .emplace(id, Evidence{id,
                                               loc,
                                               {hits.front(),
                                                hits.front() + q.size()}})
                         .second) {
                    throw std::invalid_argument(
                        "Evidência de controle inválida: " + id);
                }
            }
        }
        auto add = [&](J target, const J &ids) {
            S id = "T" + std::to_string(targets.size() + 1);
            target["id"] = id;
            targets.push_back(std::move(target));
            expected.emplace(id, ids);
        };
        for (const auto &kind : {"entities", "issues"}) {
            bool form = std::string_view(kind) == "entities";
            for (const auto &item : index.at(kind)) {
                for (const auto &term :
                     item.at(form ? "forms" : "source_terms")) {
                    add({{"kind", form ? "form" : "source_term"},
                         {"owner", item.at("id")},
                         {"label", item.at("label")},
                         {"text", term}},
                        item.at("evidence_ids"));
                }
            }
        }
        std::map<S, J> arguments;
        for (const auto &arg : input.at("arguments")) {
            arguments.emplace(arg.at("id").get<S>(), arg);
        }
        for (const auto &link : index.at("links")) {
            for (const auto &side : {"source", "target"}) {
                const auto &arg = arguments.at(link.at(side).get<S>());
                add({{"kind", side},
                     {"source", link.at("source")},
                     {"target", link.at("target")},
                     {"predicate", link.at("predicate")},
                     {"scope", link.at("scope")},
                     {"argument", arg.at("text")}},
                    arg.at("evidence_ids"));
            }
        }
        if (targets.empty()) {
            throw std::invalid_argument("Nenhum alvo");
        }
    }
    J prepare(const ProviderConfig &config, const S &mode) const {
        const auto sys = read_kg_input(
            "tools/knowledge_graph/prompts/anchors_v1.system.txt");
        const auto schema = parse_json(read_kg_input(
            "tools/knowledge_graph/schemas/kg-anchors-v1.schema.json"));
        J user = {{"source_sha256", hash},
                  {"blocks", input.at("blocks")},
                  {"targets", targets},
                  {"response_schema", schema}};
        auto req =
            chat_request(config, sys, user.dump(), schema, "kg_anchors_v1");
        return {{"mode", mode},
                {"prompt",
                 {{"kind", "kg-anchors-v1"},
                  {"work_key", work},
                  {"source_sha256", hash},
                  {"targets", targets.size()}}},
                {"request_sha256", sha256_hex(req.dump())},
                {"request", req}};
    }
    // Positive control only. Copy one existing quotation or abstain.
    J simulate() const {
        J found = J::array(), missing = J::array();
        for (const auto &target : targets) {
            const auto id = target.at("id").get<S>();
            bool matched = false;
            for (const auto &key : expected.at(id)) {
                auto it = evidence.find(key.get<S>());
                if (it == evidence.end()) {
                    continue;
                }
                const auto &ev = it->second;
                auto text = blocks.at(ev.locator)
                                .text.substr(ev.span.first,
                                             ev.span.second - ev.span.first);
                if (target.contains("text") &&
                    !text.contains(target.at("text").get<S>())) {
                    continue;
                }
                found.push_back(
                    {{"id", id}, {"locator", ev.locator}, {"text", text}});
                matched = true;
                break;
            }
            if (!matched) {
                missing.push_back(id);
            }
        }
        return {{"schema_version", "kg-anchors-v1"},
                {"anchors", found},
                {"unresolved", missing}};
    }
    J benchmark() const {
        J rows = J::array();
        for (std::size_t n = 1; n <= 12; ++n) {
            std::size_t windows = 0, eligible = 0, local = 0, page = 0,
                        workwide = 0;
            for (const auto &[id, ev] : evidence) {
                const auto &block = blocks.at(ev.locator);
                const auto &words = block.words;
                bool seen = false;
                for (std::size_t i = 0; i + n <= words.size(); ++i) {
                    auto start = words[i].first, end = words[i + n - 1].second;
                    if (start < ev.span.first || end > ev.span.second) {
                        continue;
                    }
                    seen = true;
                    ++windows;
                    auto quote =
                        std::string_view(block.text).substr(start, end - start);
                    std::size_t total = 0, on_page = 0;
                    for (const auto &[loc, b] : blocks) {
                        auto count = b.find(quote).size();
                        total += count;
                        if (b.page == block.page) {
                            on_page += count;
                        }
                        if (loc == ev.locator && count == 1) {
                            ++local;
                        }
                    }
                    if (total == 1) {
                        ++workwide;
                    }
                    if (on_page == 1) {
                        ++page;
                    }
                }
                if (seen) {
                    ++eligible;
                }
            }
            rows.push_back({{"words", n},
                            {"eligible_evidence", eligible},
                            {"windows", windows},
                            {"unique_span", local},
                            {"unique_page", page},
                            {"unique_work", workwide}});
        }
        return {{"source_sha256", hash},       {"work_key", work},
                {"targets", targets.size()},   {"blocks", blocks.size()},
                {"evidence", evidence.size()}, {"windows_by_length", rows}};
    }

    J validate(const J &answer, bool truncated = false) const {
        J errors = J::array(), matches = J::array(), review = J::array();
        std::map<S, J> pending;
        for (const auto &target : targets) {
            pending.emplace(target.at("id").get<S>(), target);
        }
        if (truncated) {
            errors.push_back("truncated");
        }
        try {
            if (!answer.is_object() || answer.size() != 3 ||
                answer.at("schema_version") != "kg-anchors-v1" ||
                !answer.at("unresolved").is_array() ||
                !answer.at("anchors").is_array()) {
                throw std::invalid_argument("Contrato kg-anchors-v1 inválido");
            }
            for (const auto &v : answer.at("unresolved")) {
                auto id = v.get<S>();
                if (!pending.erase(id)) {
                    errors.push_back("unknown_or_duplicate:" + id);
                } else {
                    review.push_back("unresolved:" + id);
                }
            }
            for (const auto &a : answer.at("anchors")) {
                auto id = a.at("id").get<S>();
                auto node = pending.extract(id);
                if (node.empty()) {
                    errors.push_back("unknown_or_duplicate:" + id);
                    continue;
                }
                const auto &target = node.mapped();
                auto loc = a.at("locator").get<S>(), q = a.at("text").get<S>();
                if (a.size() != 3 || blank(q) || !blocks.contains(loc)) {
                    errors.push_back("invalid_anchor:" + id);
                    continue;
                }
                const auto &b = blocks.at(loc);
                auto hits = b.find(q);
                if (hits.size() != 1) {
                    errors.push_back((hits.empty() ? "absent:" : "ambiguous:") +
                                     id);
                    continue;
                }
                if (target.contains("text") &&
                    !q.contains(target.at("text").get<S>())) {
                    errors.push_back("missing_term:" + id);
                    continue;
                }
                auto start = hits.front(), end = start + q.size();
                J overlaps = J::array();
                bool control = false;
                for (const auto &[key, ev] : evidence) {
                    if (ev.locator == loc && start < ev.span.second &&
                        end > ev.span.first) {
                        overlaps.push_back(key);
                        if (std::ranges::find(expected.at(id), J(key)) !=
                            expected.at(id).end()) {
                            control = true;
                        }
                    }
                }
                if (!control) {
                    review.push_back("outside_previous_support:" + id);
                }
                matches.push_back({{"id", id},
                                   {"kind", target.at("kind")},
                                   {"locator", b.physical},
                                   {"start_byte", b.base + start},
                                   {"end_byte", b.base + end},
                                   {"overlaps", overlaps},
                                   {"previous_support", control}});
            }
        } catch (const std::exception &e) {
            errors.push_back(e.what());
        }
        for (const auto &[id, target] : pending) {
            errors.push_back("missing:" + id);
        }
        return {
            {"valid", errors.empty()},   {"errors", errors},
            {"review", review},          {"matches", matches},
            {"located", matches.size()}, {"targets", targets.size()},
            {"truncated", truncated},    {"semantic_support", "not_evaluated"}};
    }
};
} // namespace pdfocr::ocr::kg::anchors
