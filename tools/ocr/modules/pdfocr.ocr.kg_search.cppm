export module pdfocr.ocr.kg_search;
import std;
import nlohmann_json;
import pdfocr.ocr.kg_unicode;

namespace pdfocr::ocr::kg {
namespace search_poc {
using S = std::string;
using J = nlohmann::json;
using Scores = std::map<S, double>;

std::set<S> tokens(const S &text) {
    std::set<S> result;
    S word;
    for (const auto &g : glyphs(text + " ")) {
        if (g.letter || g.digit) {
            word += g.key;
        } else if (!word.empty()) {
            result.insert(word);
            word.clear();
        }
    }
    return result;
}
// Retain book/chapter order: João 10,30 and João 30,10 are different.
S reference_key(const S &text) {
    S result;
    for (const auto &g : glyphs(text)) {
        if (g.letter || g.digit) {
            result += g.key;
        } else if (!result.empty() && result.back() != ' ') {
            result += ' ';
        }
    }
    if (result.ends_with(' ')) {
        result.pop_back();
    }
    if (result.starts_with("são ")) {
        result.erase(0, S("são ").size());
    }
    return result;
}

J reference_candidates(const J &input, const J &report) {
    J out = J::object();
    if (report.is_null()) {
        return out;
    }
    std::map<S, S> blocks;
    for (const auto &b : input.at("blocks")) {
        blocks.emplace(b.at("id").get<S>(), b.at("text").get<S>());
    }
    for (const auto &ref : report.at("cross_references").at("scripture")) {
        const auto &occ = ref.at("occurrence");
        if (!occ.contains("ref_norm") || !occ.at("ref_norm").is_string()) {
            continue;
        }
        const auto key = reference_key(occ.at("ref_norm").get<S>());
        const auto locator = ref.at("locator").get<S>();
        const auto raw = ref.at("raw").get<S>();
        if (key.empty() || raw.empty() || !blocks.contains(locator)) {
            continue;
        }
        const auto &text = blocks.at(locator);
        const auto start = text.find(raw);
        if (start == S::npos || text.find(raw, start + 1) != S::npos) {
            continue;
        }
        std::size_t best = S::npos;
        J nearest = J::array();
        for (const auto &e : input.at("evidence")) {
            if (e.at("locator") != locator) {
                continue;
            }
            const auto quote = e.at("quote").get<S>();
            const auto pos = text.find(quote);
            if (quote.empty() || pos == S::npos ||
                text.find(quote, pos + 1) != S::npos) {
                continue;
            }
            const auto gap = pos > start + raw.size() ? pos - start - raw.size()
                             : start > pos + quote.size()
                                 ? start - pos - quote.size()
                                 : 0;
            if (gap < best) {
                best = gap;
                nearest.clear();
            }
            if (gap == best) {
                nearest.push_back(e.at("id"));
            }
        }
        auto ids = J::array();
        for (const auto &a : input.at("arguments")) {
            for (const auto &id : a.at("evidence_ids")) {
                if (std::ranges::find(nearest, id) != nearest.end()) {
                    ids.push_back(a.at("id"));
                    break;
                }
            }
        }
        out[key].push_back(
            {{"locator", locator},
             {"raw", raw},
             {"nearest_evidence", nearest},
             {"gap_bytes", best == S::npos ? J(nullptr) : J(best)},
             {"candidate_arguments", ids},
             {"needs_review", true}});
    }
    return out;
}
J rank(const Scores &scores, const S &target) {
    std::vector<std::pair<S, double>> pairs(scores.begin(), scores.end());
    std::ranges::stable_sort(pairs, [](const auto &a, const auto &b) {
        return a.second > b.second;
    });
    J top = J::array(), position = nullptr;
    for (std::size_t i = 0; i < pairs.size(); ++i) {
        if (pairs[i].first == target) {
            position = i + 1;
        }
        if (i < 3) {
            top.push_back({{"id", pairs[i].first}, {"score", pairs[i].second}});
        }
    }
    return {{"rank", position}, {"top", top}};
}
} // namespace search_poc

export class SearchTrial {
    using S = std::string;
    using J = nlohmann::json;
    std::vector<S> texts;
    J references;
    std::map<S, std::size_t> concepts, issues, arguments;
    std::map<S, std::set<S>> links, lexical;
    std::vector<std::pair<S, S>> queries, probes;
    std::size_t add(const S &text) {
        if (blank(text)) {
            throw std::invalid_argument("Texto vazio");
        }
        texts.push_back(text);
        return texts.size() - 1;
    }

  public:
    SearchTrial(const J &input, const J &plan, const J &report = nullptr)
        : references(search_poc::reference_candidates(input, report)) {
        using namespace search_poc;
        std::map<S, S> quotes;
        for (const auto &e : input.at("evidence")) {
            quotes.emplace(e.at("id").get<S>(), e.at("quote").get<S>());
        }
        auto index = [&](const J &item, const S &text, const S &id) {
            S full = text;
            for (const auto &ev : item.at("evidence_ids")) {
                const auto key = ev.get<S>();
                if (quotes.contains(key)) {
                    full += " " + quotes.at(key);
                }
            }
            lexical[id] = tokens(full);
        };
        for (const auto &c : input.at("concepts")) {
            auto id = c.at("id").get<S>();
            auto text =
                c.at("label").get<S>() + " — " + c.at("meaning").get<S>();
            if (concepts.contains(id)) {
                throw std::invalid_argument("Conceito duplicado");
            }
            concepts[id] = add(text);
            issues[id] = add(plan.at("questions").at(id).get<S>());
            index(c, text, id);
        }
        for (const auto &a : input.at("arguments")) {
            const auto id = a.at("id").get<S>();
            if (arguments.contains(id) || concepts.contains(id)) {
                throw std::invalid_argument("ID duplicado");
            }
            const auto text = a.at("text").get<S>();
            arguments[id] = add(text);
            index(a, text, id);
            for (const auto &ref : a.at("concept_ids")) {
                auto cid = ref.get<S>();
                if (!concepts.contains(cid)) {
                    throw std::invalid_argument("Conceito inexistente");
                }
                links[id].insert(cid);
            }
        }
        for (const auto &pair : plan.value("proposed_pairs", J::array())) {
            auto a = pair.at(0).get<S>(), b = pair.at(1).get<S>();
            if (a == b || !arguments.contains(a) || !arguments.contains(b)) {
                throw std::invalid_argument("Par inválido");
            }
            probes.emplace_back(a, b);
        }
        for (const auto &q : plan.at("queries")) {
            auto target = q.at(1).get<S>();
            if (!concepts.contains(target)) {
                throw std::invalid_argument("Alvo inexistente");
            }
            queries.emplace_back(q.at(0).get<S>(), target);
            add(queries.back().first);
        }
        if (queries.empty()) {
            throw std::invalid_argument("Consultas ausentes");
        }
    }
    J request() const {
        return {{"model", "qwen3-embedding:0.6b"},
                {"input", texts},
                {"truncate", false}};
    }
    J evaluate(const J &response = nullptr) const {
        using namespace search_poc;
        std::vector<std::vector<double>> vec;
        if (!response.is_null()) {
            vec = response.at("embeddings").get<decltype(vec)>();
            if (vec.size() != texts.size()) {
                throw std::invalid_argument("Contagem de vetores inválida");
            }
            for (auto &v : vec) {
                const auto length = std::sqrt(
                    std::inner_product(v.begin(), v.end(), v.begin(), 0.0));
                if (v.size() != vec.front().size() || !std::isfinite(length) ||
                    length <= 0) {
                    throw std::invalid_argument("Vetor inválido");
                }
                for (auto &x : v) {
                    x /= length;
                }
            }
        }
        J rows = J::array();
        auto offset = texts.size() - queries.size();
        for (const auto &[q, target] : queries) {
            J row = {{"query", q}, {"target", target}};
            const auto keys = tokens(q);
            auto hits = J::array();
            for (const auto &[id, terms] : lexical) {
                if (!keys.empty() && std::ranges::includes(terms, keys)) {
                    hits.push_back(id);
                }
            }
            row["lexical"] = hits;
            const auto key = reference_key(q);
            row["references"] =
                references.contains(key) ? references.at(key) : J::array();
            if (!vec.empty()) {
                const auto &query = vec.at(offset++);
                auto cosine = [&](std::size_t i) {
                    return std::inner_product(query.begin(), query.end(),
                                              vec.at(i).begin(), 0.0);
                };
                Scores topic, issue, claim;
                for (const auto &[id, i] : concepts) {
                    topic[id] = cosine(i);
                    issue[id] = cosine(issues.at(id));
                }
                for (const auto &[id, refs] : links) {
                    const auto score = cosine(arguments.at(id));
                    for (const auto &cid : refs) {
                        if (!claim.contains(cid) || claim.at(cid) < score) {
                            claim[cid] = score;
                        }
                    }
                }
                row["concept"] = rank(topic, target);
                row["question"] = rank(issue, target);
                row["argument"] = rank(claim, target);
                Scores hybrid = topic;
                for (auto &[id, score] : hybrid) {
                    const auto has = [&](const J &ids) {
                        return std::ranges::any_of(ids, [&](const J &hit) {
                            const auto node = hit.get<S>();
                            return node == id || (links.contains(node) &&
                                                  links.at(node).contains(id));
                        });
                    };
                    if (has(hits)) {
                        score += 3;
                    }
                    if (std::ranges::any_of(
                            row.at("references"), [&](const J &ref) {
                                return ref.at("gap_bytes").is_number() &&
                                       ref.at("gap_bytes").get<int>() <= 32 &&
                                       has(ref.at("candidate_arguments"));
                            })) {
                        score += 6;
                    }
                }
                row["hybrid"] = rank(hybrid, target);
            }
            rows.push_back(std::move(row));
        }
        J pairs = J::array();
        if (!vec.empty()) {
            for (const auto &[source, target] : probes) {
                const auto &v = vec.at(arguments.at(source));
                Scores scores;
                for (const auto &[id, i] : arguments) {
                    if (id != source) {
                        scores[id] = std::inner_product(v.begin(), v.end(),
                                                        vec.at(i).begin(), 0.0);
                    }
                }
                auto hit = rank(scores, target);
                hit["source"] = source;
                hit["target"] = target;
                hit["target_cosine"] = scores.at(target);
                pairs.push_back(std::move(hit));
            }
        }
        return {{"dimensions", vec.empty() ? 0 : vec.front().size()},
                {"queries", rows},
                {"proposed_pairs", pairs}};
    }
};
} // namespace pdfocr::ocr::kg
