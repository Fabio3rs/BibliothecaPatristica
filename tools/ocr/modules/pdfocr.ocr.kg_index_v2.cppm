export module pdfocr.ocr.kg_index_v2;
import std;
import nlohmann_json;
import pdfocr.ocr.cache_digest;
import pdfocr.ocr.kg_anchor_review;
import pdfocr.ocr.kg_contract;
import pdfocr.ocr.kg_index;
import pdfocr.ocr.kg_resolution;
import pdfocr.ocr.kg_scripture;
import pdfocr.ocr.kg_provider;
import pdfocr.ocr.kg_single;
import pdfocr.ocr.kg_unicode;

namespace pdfocr::ocr::kg::index_v2 {
namespace {
using J = nlohmann::json;
using S = std::string;
J input_of(const J &request) {
    return parse_json(
        request.at("body").at("messages").at(1).at("content").get<S>());
}
void require(bool value, const S &why) {
    if (!value) {
        throw std::invalid_argument(why);
    }
}
struct Projection {
    const J &ordered;
    const J *latin;
    std::size_t recovered = 0, morphological = 0;
    J projected;
    J sides = J::array();
    J matches = J::array(), errors = J::array(), review = J::array();
    J missing_terms = J::array();
    std::map<S, const J *> blocks, arguments, evidence;
    std::map<std::pair<S, S>, S> quotes;
    std::size_t literal = 0, whitespace = 0, total = 0;
    explicit Projection(const J &src, const J &answer, const J *policy)
        : ordered(src.at("blocks")), latin(policy), projected(answer) {
        for (const auto &b : src.at("blocks")) {
            blocks.emplace(b.at("id").get<S>(), &b);
        }
        for (const auto &a : src.at("arguments")) {
            arguments.emplace(a.at("id").get<S>(), &a);
        }
        for (const auto *list :
             {&src.at("evidence"), &answer.at("extra_evidence")}) {
            require(list->is_array(), "expected_evidence_array");
            for (const auto &e : *list) {
                auto id = e.at("id").get<S>();
                evidence.emplace(id, &e);
                quotes.emplace(
                    std::pair{e.at("locator").get<S>(), e.at("quote").get<S>()},
                    id);
            }
        }
    }
    bool overlaps(const S &arg, const S &loc, const S &text, std::size_t start,
                  std::size_t end) const {
        if (!arguments.contains(arg)) {
            return false;
        }
        for (const auto &key : arguments.at(arg)->at("evidence_ids")) {
            auto it = evidence.find(key.get<S>());
            if (it == evidence.end() || it->second->at("locator") != loc) {
                continue;
            }
            const auto &quote = it->second->at("quote").get_ref<const S &>();
            auto p = text.find(quote);
            if (p != S::npos && p < end && start < p + quote.size()) {
                return true;
            }
        }
        return false;
    }
    void locate(const J &a, const S &path, J &ids, const S &argument = {},
                S *word = nullptr) {
        ++total;
        require(a.is_object() && a.size() == (word ? 3u : 2u),
                path + ":bad_shape");
        const auto loc = a.at("locator").get<S>(), q = a.at("text").get<S>();
        require(!blank(q) && !corrupt(q) && !blank(loc),
                path + ":invalid_text");
        if (!blocks.contains(loc)) {
            errors.push_back(path + ":unknown_locator");
            return;
        }
        const auto &text = blocks.at(loc)->at("text").get_ref<const S &>();
        J resolved;
        if (text.contains(q)) {
            resolved = {{"method", "literal"}, {"segments", J::array({a})}};
        } else {
            auto candidate = anchors::anchor_candidate(path, loc, text, q);
            if (candidate.at("accepted") == true) {
                auto restored =
                    candidate.at("candidates")[0].at("segments")[0].at(
                        "matched_quote");
                resolved = {{"method", "whitespace"},
                            {"segments", J::array({J{{"locator", loc},
                                                     {"text", restored}}})}};
            } else if (latin && candidate.at("method") != "ambiguous") {
                resolved = resolution::recover(ordered, loc, q);
            }
            if (resolved.is_null()) {
                errors.push_back(path + ":" + candidate.at("method").get<S>());
                if (latin) {
                    candidate["position_resolved"] = false;
                    candidate["lexical_match"] = "unresolved";
                }
                review.push_back(std::move(candidate));
                return;
            }
        }
        bool supported = false, term_found = !word;
        J parts = J::array();
        for (const auto &part : resolved.at("segments")) {
            auto key = part.at("locator").get<S>(),
                 quote = part.at("text").get<S>();
            const auto &body = blocks.at(key)->at("text").get_ref<const S &>();
            auto start = body.find(quote);
            const auto cuts = grapheme_boundaries(body);
            if (start == S::npos || !cuts.at(start) ||
                !cuts.at(start + quote.size()) ||
                body.find(quote, start + 1) != S::npos) {
                errors.push_back(path + ":ambiguous_or_partial");
                return;
            }
            auto pos = key.rfind('@');
            require(pos != S::npos, path + ":invalid_locator");
            auto physical = key.substr(0, pos);
            const auto offset = std::stoull(key.substr(pos + 1)) + start;
            if (word && quote.contains(*word)) {
                term_found = true;
            }
            if (!word &&
                overlaps(argument, key, body, start, start + quote.size())) {
                supported = true;
            }
            auto [entry, added] = quotes.try_emplace({key, quote}, "");
            if (added) {
                entry->second = "__anchor_" + std::to_string(total);
                if (!parts.empty()) {
                    entry->second += "_" + std::to_string(parts.size() + 1);
                }
                projected.at("extra_evidence")
                    .push_back({{"id", entry->second},
                                {"locator", key},
                                {"quote", quote}});
            }
            if (std::ranges::find(ids, J(entry->second)) == ids.end()) {
                ids.push_back(entry->second);
            }
            parts.push_back({{"evidence_id", entry->second},
                             {"locator", physical},
                             {"start_byte", offset},
                             {"end_byte", offset + quote.size()},
                             {"quote", quote}});
        }
        if (!term_found) {
            const auto &p = parts.front();
            auto hit = latin && parts.size() == 1
                           ? resolution::morphology(
                                 *latin, path, *word, p.at("locator").get<S>(),
                                 p.at("start_byte").get<std::size_t>(),
                                 p.at("quote").get<S>())
                           : J(nullptr);
            if (hit.is_null()) {
                if (parts.size() == 1) {
                    missing_terms.push_back(
                        {{"path", path},
                         {"term", *word},
                         {"quote", p.at("quote")},
                         {"locator", p.at("locator")},
                         {"start_byte", p.at("start_byte")}});
                }
                errors.push_back(path + ":missing_term");
                return;
            }
            *word = hit.at("surface").get<S>();
            resolved["morphology"] = std::move(hit);
            resolved["review"] = "check_morphology";
        }
        if (!word && !supported) {
            review.push_back(path + ":outside_previous_support");
        }
        const auto method = resolved.at("method").get<S>();
        if (resolved.contains("morphology")) {
            ++morphological;
        } else if (method == "literal") {
            ++literal;
        } else if (method == "whitespace") {
            ++whitespace;
        } else {
            ++recovered;
        }
        if (latin) {
            resolved["segments"] = std::move(parts);
            resolved["submitted_locator"] = loc;
            if (resolved.contains("morphology")) {
                resolved["position_method"] = method;
                resolved["method"] = "morphological";
            }
            resolved["review_required"] =
                resolved.contains("review") || (!word && !supported);
            resolved["position_resolved"] = true;
            resolved["lexical_match"] =
                resolved.contains("morphology") ? "morphological" : "literal";
            resolved["semantic_support"] = "not_evaluated";
            resolved["path"] = path;
            if (resolved.contains("review")) {
                review.push_back(path + ":" + resolved.at("review").get<S>());
            }
            matches.push_back(std::move(resolved));
        } else {
            parts[0]["path"] = path;
            parts[0]["method"] = method;
            matches.push_back(std::move(parts[0]));
        }
    }
    void convert() {
        require(projected.at("schema_version") == "kg-work-index-v2",
                "wrong_version");
        projected["schema_version"] = "kg-work-index-v1";
        for (const auto *list : {"entities", "issues", "links"}) {
            auto &items = projected.at(list);
            require(items.is_array(), "expected_array");
            for (std::size_t i = 0; i < items.size(); ++i) {
                auto &item = items.at(i);
                auto path = std::format("{}[{}].", list, i);
                require(!item.contains("evidence_ids"),
                        path + "unexpected_evidence_ids");
                J ids = J::array();
                if (std::string_view(list) == "links") {
                    J endpoints;
                    for (const auto *side : {"source", "target"}) {
                        auto field = S(side) + "_anchor";
                        auto arg = item.at(side).get<S>();
                        require(!blank(arg), path + "empty_endpoint");
                        J own = J::array();
                        locate(item.at(field), path + field, own, arg);
                        for (const auto &id : own) {
                            if (std::ranges::find(ids, id) == ids.end()) {
                                ids.push_back(id);
                            }
                        }
                        endpoints[side] = std::move(own);
                        item.erase(field);
                    }
                    sides.push_back(std::move(endpoints));
                } else {
                    auto field = std::string_view(list) == "entities"
                                     ? "forms"
                                     : "source_terms";
                    auto &terms = item.at(field);
                    require(terms.is_array() && !terms.empty(),
                            path + "expected_anchors");
                    // v2 identifies occurrences. Only v1's spelling list is
                    // unique.
                    std::set<S> occurrences, spellings;
                    J words = J::array();
                    for (std::size_t k = 0; k < terms.size(); ++k) {
                        const auto &a = terms.at(k);
                        require(occurrences.insert(a.dump()).second,
                                path + "duplicate_anchor");
                        auto word = a.at("term").get<S>();
                        require(!blank(word) && !corrupt(word),
                                path + "invalid_term");
                        locate(a, std::format("{}{}[{}]", path, field, k), ids,
                               {}, &word);
                        if (spellings.insert(word).second) {
                            words.push_back(word);
                        }
                    }
                    terms = std::move(words);
                }
                item["evidence_ids"] = std::move(ids);
            }
        }
    }
};
} // namespace

export nlohmann::json prepare(const ProviderConfig &config,
                              const nlohmann::json &record,
                              const nlohmann::json &bounds,
                              const std::vector<std::string> &focus,
                              const std::string &mode) {
    auto out = prepare_index(config, record, bounds, focus, mode);
    auto input = input_of(out.at("request"));
    const auto system =
        read_kg_input("tools/knowledge_graph/prompts/index_work_v2.system.txt");
    auto &schema = input.at("response_schema");
    schema = parse_json(read_kg_input(
        "tools/knowledge_graph/schemas/kg-work-index-v2.schema.json"));
    auto user = input.dump();
    auto &meta = out.at("prompt");
    meta["kind"] = "kg-work-index-v2";
    meta["system_sha256"] = sha256_hex(system);
    meta["schema_sha256"] = sha256_hex(schema.dump());
    meta["user_sha256"] = sha256_hex(user);
    out["request"] =
        chat_request(config, system, user, schema, "kg_work_index_v2");
    out["request_sha256"] = sha256_hex(out.at("request").dump());
    return out;
}
export nlohmann::json validate(const nlohmann::json &request,
                               const nlohmann::json &answer,
                               bool truncated = false,
                               const nlohmann::json *latin = nullptr) {
    J report = {{"valid", false},
                {"truncated", truncated},
                {"errors", J::array()},
                {"semantic_support", "not_evaluated"},
                {"publication_status", "candidate"}};
    try {
        auto input = input_of(request);
        Projection p(input, answer, latin);
        p.convert();
        J scripture_report;
        if (latin) {
            scripture_report = scripture::reconcile(input, p.projected);
        }
        // Reuse the v1 structural, attribution, reference and link checks.
        // The projection is local and is never sent to a model.
        if (p.errors.empty()) {
            input["response_schema"] = parse_json(read_kg_input(
                "tools/knowledge_graph/schemas/kg-work-index-v1.schema.json"));
            J local;
            local["body"]["messages"][1]["content"] = input.dump();
            report = validate_index(local, p.projected, truncated, &p.sides);
            if (report.contains("endpoints")) {
                J groups = J::array();
                std::map<S, std::size_t> keys;
                std::set<std::size_t> affected;
                std::size_t supported = 0;
                for (const auto &end : report.at("endpoints")) {
                    if (end.at("overlap") == true) {
                        ++supported;
                        continue;
                    }
                    const auto link = end.at("link").get<std::size_t>();
                    affected.insert(link);
                    auto [key, fresh] = keys.emplace(
                        J::array({end.at("argument"), end.at("evidence_ids")})
                            .dump(),
                        groups.size());
                    if (fresh) {
                        groups.push_back(
                            {{"argument", end.at("argument")},
                             {"evidence_ids", end.at("evidence_ids")},
                             {"nearest", end.at("nearest")},
                             {"members", J::array()}});
                    }
                    groups[key->second]["members"].push_back(
                        {{"link", link}, {"side", end.at("side")}});
                }
                const auto complete =
                    report.at("endpoints").size() == 2 * p.sides.size();
                report["link_support"] = {
                    {"complete", complete},
                    {"checked_endpoints", report.at("endpoints").size()},
                    {"supported_endpoints", supported},
                    {"both_supported", complete
                                           ? J(p.sides.size() - affected.size())
                                           : J(nullptr)},
                    {"review_groups", groups}};
            }
            report["projection_schema_valid"] = report.at("schema_valid");
            report.erase("schema_valid");
        } else {
            report["errors"] = std::move(p.errors);
        }
        report["anchors"] = {{"total", p.total},
                             {"literal", p.literal},
                             {"whitespace", p.whitespace},
                             {"unresolved", p.total - p.literal - p.whitespace -
                                                p.recovered - p.morphological},
                             {"matches", std::move(p.matches)},
                             {"missing_terms", std::move(p.missing_terms)},
                             {"review", std::move(p.review)}};
        if (latin) {
            report["anchors"]["recovered"] = p.recovered;
            report["anchors"]["morphological"] = p.morphological;
            report["anchors"]["located"] =
                report.at("anchors").at("matches").size();
            report["anchors"]["by_method"] = J::object();
            auto &counts = report.at("anchors").at("by_method");
            for (const auto &match : report.at("anchors").at("matches")) {
                const auto method = match.at("method").get<S>();
                counts[method] = counts.value(method, 0u) + 1;
            }
            report["scripture"] = std::move(scripture_report);
            report["policy"] = "kg-anchor-reconciliation-v2";
        }
    } catch (const std::exception &e) {
        report["valid"] = false;
        report["errors"].push_back(e.what());
    }
    return report;
}
export nlohmann::json evaluate(const nlohmann::json &request,
                               const std::string &raw) {
    return decode_chat(request, raw, "index",
                       [&](const J &answer, bool truncated) {
                           return validate(request, answer, truncated);
                       });
}
} // namespace pdfocr::ocr::kg::index_v2
