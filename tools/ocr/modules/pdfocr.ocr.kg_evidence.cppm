export module pdfocr.ocr.kg_evidence;
import std;
import nlohmann_json;
import pdfocr.ocr.kg_contract;
import pdfocr.ocr.kg_unicode;

namespace pdfocr::ocr::kg {
namespace search {
using Json = nlohmann::json;
using String = std::string;
using Sequence = std::vector<Glyph>;
struct Span {
    std::size_t begin, end;
    String method;
    std::size_t distance = 0;
};
using Path = std::vector<Span>;
using Hits = std::vector<Path>;

bool marker(const Glyph &g) {
    static const std::set<String> digits{"⁰", "¹", "²", "³", "⁴",
                                         "⁵", "⁶", "⁷", "⁸", "⁹"};
    return digits.contains(g.key);
}

Sequence normalize(std::string_view text, const Sequence &src, bool notes) {
    Sequence result;
    for (std::size_t i = 0; i < src.size(); ++i) {
        auto current = src[i];
        if (current.key == "-" && i && src[i - 1].letter) {
            auto j = i + 1;
            while (j < src.size() && src[j].key == " ") {
                ++j;
            }
            if (j < src.size() && src[j].letter &&
                text.substr(current.end, src[j].start - current.end)
                        .find_first_of("\r\n") != text.npos) {
                i = j - 1;
                continue;
            }
        }
        if (notes && marker(current)) {
            auto j = i + 1;
            while (j < src.size() && marker(src[j])) {
                ++j;
            }
            if (j - i <= 3 && i && src[i - 1].key == " " &&
                (j == src.size() || (!src[j].letter && !src[j].digit))) {
                i = j - 1;
                continue;
            }
        }
        if (current.key == " ") {
            if (result.empty() || result.back().key == " ") {
                continue;
            }
        } else if (!result.empty() && result.back().key == " " &&
                   (current.key == "." || current.key == "," ||
                    current.key == ":" || current.key == ";" ||
                    current.key == "!" || current.key == "?")) {
            result.pop_back();
        }
        result.push_back(std::move(current));
    }
    if (!result.empty() && result.back().key == " ") {
        result.pop_back();
    }
    return result;
}

struct Block {
    String id, text;
    std::vector<bool> cuts;
    Sequence normal, notes;
    Block(String name, String value)
        : id(std::move(name)), text(std::move(value)),
          cuts(grapheme_boundaries(text)) {
        const auto src = glyphs(text);
        normal = normalize(text, src, false);
        notes = normalize(text, src, true);
    }
};

constexpr std::size_t limit = 128;
Hits contiguous(const Block &block, const String &quote) {
    Hits hits;
    for (auto i = block.text.find(quote);
         i != String::npos && hits.size() <= limit;
         i = block.text.find(quote, i + 1)) {
        if (block.cuts[i] && block.cuts[i + quote.size()]) {
            hits.push_back({{i, i + quote.size(), "exact"}});
        }
    }
    if (!hits.empty()) {
        return hits;
    }
    const auto q = normalize(quote, glyphs(quote), false);
    if (q.empty()) {
        return {};
    }
    for (bool notes : {false, true}) {
        const auto &src = notes ? block.notes : block.normal;
        for (std::size_t i = 0;
             i + q.size() <= src.size() && hits.size() <= limit; ++i) {
            if (std::ranges::equal(std::span(src).subspan(i, q.size()), q, {},
                                   &Glyph::key, &Glyph::key)) {
                hits.push_back({{src[i].start, src[i + q.size() - 1].end,
                                 notes ? "note_marker" : "normalized"}});
            }
        }
        if (!hits.empty()) {
            break;
        }
    }
    return hits;
}

// Semi-global Levenshtein. Candidates are for review only.
Hits approximate(const Block &block, const String &quote) {
    const auto q = normalize(quote, glyphs(quote), false);
    const auto &s = block.normal;
    if (q.size() < 24 || s.size() > 4000000 / q.size()) {
        return {};
    }
    const auto bound = std::min<std::size_t>(8, q.size() / 20);
    using Cell = std::pair<std::size_t, std::size_t>; // cost, start
    std::vector<Cell> row(s.size() + 1);
    for (std::size_t j = 0; j <= s.size(); ++j) {
        row[j] = {0, j};
    }
    for (std::size_t i = 1; i <= q.size(); ++i) {
        auto diagonal = row[0];
        row[0] = {i, 0};
        for (std::size_t j = 1; j <= s.size(); ++j) {
            auto old = row[j];
            diagonal.first += q[i - 1].key != s[j - 1].key;
            row[j] = std::min({diagonal, Cell{old.first + 1, old.second},
                               Cell{row[j - 1].first + 1, row[j - 1].second}});
            diagonal = old;
        }
    }
    Hits hits;
    auto best = bound;
    for (std::size_t j = 1; j < row.size(); ++j) {
        auto [score, i] = row[j];
        if (score > best || i >= j) {
            continue;
        }
        if (score < best) {
            hits.clear();
            best = score;
        }
        if (hits.size() <= limit) {
            hits.push_back({{s[i].start, s[j - 1].end, "fuzzy", score}});
        }
    }
    return hits;
}

Hits locate(const Block &block, const String &quote) {
    static const std::regex omission(
        R"(\[\s{0,16}(?:\.{3}|…)\s{0,16}\]|\(\s{0,16}(?:\.{3}|…)\s{0,16}\)|\.{3}|…)");
    if (!std::regex_search(quote, omission)) {
        return contiguous(block, quote);
    }
    auto literal = contiguous(block, quote);
    if (!literal.empty() && literal.front().front().method == "exact") {
        return literal;
    }
    Hits chains(1);
    std::size_t count = 0;
    for (std::sregex_token_iterator
             it(quote.begin(), quote.end(), omission, -1),
         end;
         it != end; ++it) {
        auto part = it->str();
        if (blank(part)) {
            continue;
        }
        part = part.substr(part.find_first_not_of(" \t\r\n"));
        part.erase(part.find_last_not_of(" \t\r\n") + 1);
        if (++count > 12 ||
            std::ranges::count_if(glyphs(part), [](const Glyph &g) {
                return g.letter || g.digit;
            }) < 6) {
            return {};
        }
        auto candidates = contiguous(block, part);
        if (candidates.empty()) {
            candidates = approximate(block, part);
        }
        if (candidates.size() > limit) {
            return {};
        }
        Hits next;
        for (const auto &chain : chains) {
            for (const auto &candidate : candidates) {
                if (chain.empty() ||
                    chain.back().end < candidate.front().begin) {
                    auto &path = next.emplace_back(chain);
                    path.push_back(candidate.front());
                    if (next.size() > limit) {
                        return {};
                    }
                }
            }
        }
        if (next.empty()) {
            return {};
        }
        chains = std::move(next);
    }
    return count >= 2 ? chains : Hits{};
}

Json candidate(const Block &b, const Path &path) {
    auto spans = Json::array();
    for (const auto &s : path) {
        spans.push_back(
            {{"start_byte", s.begin},
             {"end_byte", s.end},
             {"method", s.method},
             {"matched_quote", b.text.substr(s.begin, s.end - s.begin)},
             {"distance", s.distance}});
    }
    return {{"locator", b.id},
            {"method", path.size() > 1 ? "segmented" : path.front().method},
            {"segments", spans}};
}
} // namespace search

export class EvidenceIndex {
    using Block = search::Block;
    using Json = nlohmann::json;
    std::vector<Block> blocks, summaries;
    static void load(std::vector<Block> &dest, const Json &items,
                     const char *key) {
        if (!items.is_array()) {
            throw std::invalid_argument("Lista de fontes inválida");
        }
        std::set<std::string> ids;
        for (const auto &item : items) {
            auto id = item.at("id").get<std::string>();
            if (blank(id) || !ids.insert(id).second) {
                throw std::invalid_argument("ID de fonte vazio ou duplicado");
            }
            dest.emplace_back(id, item.at(key).get<std::string>());
        }
    }

  public:
    explicit EvidenceIndex(const Json &payload) {
        const auto &ocr = payload.contains("ocr") ? payload.at("ocr") : payload;
        load(blocks, ocr.at("blocks"), "text");
        if (payload.contains("v2") && payload.at("v2").contains("segments")) {
            load(summaries, payload.at("v2").at("segments"), "summary");
        }
    }

    Json match(const Evidence &ev) const {
        const bool ocr = ev.source == Source::ocr_block;
        const auto &sources = ocr ? blocks : summaries;
        const auto ref = std::ranges::find(sources, ev.locator, &Block::id);
        Json out = {
            {"evidence_id", ev.id},
            {"locator", ev.locator},
            {"quote", ev.quote},
            {"source", ocr ? "ocr_block" : "summary_segment"},
            {"method", ref == sources.end() ? "unknown_locator" : "not_found"},
            {"position_resolved", false},
            {"candidates", Json::array()},
            {"semantic_support", "not_evaluated"},
            {"accepted", false}};
        if (ev.quote.empty() || corrupt(ev.quote) || ev.quote.size() > 48000) {
            out["method"] = ev.quote.empty()    ? "empty"
                            : corrupt(ev.quote) ? "invalid_unicode"
                                                : "oversize";
            return out;
        }
        auto &choices = out["candidates"];
        auto collect = [&](const Block &b, const search::Hits &hits) {
            for (const auto &path : hits) {
                if (choices.size() == search::limit) {
                    out["truncated"] = true;
                    break;
                }
                choices.push_back(search::candidate(b, path));
            }
        };
        if (ref != sources.end()) {
            collect(*ref, search::locate(*ref, ev.quote));
        }
        if (ocr && choices.empty()) {
            for (const auto &b : blocks) {
                if (b.id != ev.locator) {
                    collect(b, search::locate(b, ev.quote));
                }
            }
        }
        if (choices.empty() && ref != sources.end() &&
            !ev.quote.contains("...") && !ev.quote.contains("…")) {
            collect(*ref, search::approximate(*ref, ev.quote));
        }
        if (choices.size() > 1) {
            out["method"] = "ambiguous";
        } else if (choices.size() == 1) {
            const auto &c = choices[0];
            const bool same = c.at("locator") == ev.locator;
            out["method"] = c.at("method");
            out["position_resolved"] = true;
            out["resolved_locator"] = c.at("locator");
            out["locator_mismatch"] = !same;
            out["accepted"] = same && (out.at("method") == "exact" ||
                                       out.at("method") == "normalized");
        }
        return out;
    }
};
} // namespace pdfocr::ocr::kg
