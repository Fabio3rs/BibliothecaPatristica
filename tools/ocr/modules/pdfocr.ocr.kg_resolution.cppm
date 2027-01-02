export module pdfocr.ocr.kg_resolution;
import std;
import nlohmann_json;
import pdfocr.ocr.kg_unicode;

namespace pdfocr::ocr::kg::resolution {
namespace {
using J = nlohmann::json;
using S = std::string;
using V = std::string_view;
constexpr V space = " \t\n\r";
V trim(V text) {
    auto start = text.find_first_not_of(space);
    if (start == V::npos) {
        return {};
    }
    return text.substr(start, text.find_last_not_of(space) - start + 1);
}
const S &field(const J &block, const char *key) {
    return block.at(key).get_ref<const S &>();
}
// A segment must also be independently addressable in the v1 projection.
bool unique_quote(V text, V q) {
    auto i = text.find(q);
    if (q.empty() || i == V::npos || text.find(q, i + 1) != V::npos) {
        return false;
    }
    auto cuts = grapheme_boundaries(text);
    return cuts.at(i) && cuts.at(i + q.size());
}
J segment(const J &block, V quote) {
    return {{"locator", field(block, "id")}, {"text", S(quote)}};
}
void across(const J &a, const J &b, V q, J &hits) {
    const auto &left = field(a, "text"), &right = field(b, "text");
    const auto &id = field(a, "id"), &next = field(b, "id");
    if (id.substr(0, id.rfind(':')) != next.substr(0, next.rfind(':')) ||
        blank(field(a, "section")) || a.at("section") != b.at("section")) {
        return;
    }
    // Only the whitespace at the seam may differ.
    for (auto i = q.find_first_of(space); i != V::npos;) {
        auto j = q.find_first_not_of(space, i);
        if (j == V::npos) {
            break;
        }
        auto x = q.substr(0, i), y = q.substr(j);
        if (x.size() >= 4 && y.size() >= 4 && trim(left).ends_with(x) &&
            trim(right).starts_with(y) && unique_quote(left, x) &&
            unique_quote(right, y)) {
            hits.push_back(
                {{"method", "cross_block"},
                 {"section", a.at("section")},
                 {"segments", J::array({segment(a, x), segment(b, y)})},
                 {"review", "check_reading_order_and_attribution"}});
        }
        i = q.find_first_of(space, j);
    }
}
void editorial(const J &b, V q, J &hits) {
    const auto &text = field(b, "text");
    // Only one short parenthetical reference, never arbitrary missing prose.
    for (auto open = text.find('('); open != S::npos;
         open = text.find('(', open + 1)) {
        auto rest = V(text).substr(open);
        if (!rest.starts_with("(Vid. ") && !rest.starts_with("(Cf. ")) {
            continue;
        }
        auto close = rest.find_first_of("()", 1);
        if (close == V::npos || close > 160 || rest[close] != ')') {
            continue;
        }
        const auto before = V(text).substr(0, open),
                   after = rest.substr(close + 1);
        auto left = before.find_last_not_of(space),
             right = after.find_first_not_of(space);
        if (left == V::npos || right == V::npos) {
            continue;
        }
        for (auto i = q.find_first_of(space); i != V::npos;) {
            auto j = q.find_first_not_of(space, i);
            if (j == V::npos) {
                break;
            }
            auto x = q.substr(0, i), y = q.substr(j);
            if (x.size() >= 8 && y.size() >= 8 &&
                before.substr(0, left + 1).ends_with(x) &&
                after.substr(right).starts_with(y) && unique_quote(text, x) &&
                unique_quote(text, y)) {
                auto base = std::stoull(
                    field(b, "id").substr(field(b, "id").rfind('@') + 1));
                hits.push_back(
                    {{"method", "editorial_gap"},
                     {"review", "check_omitted_note"},
                     {"omitted",
                      {{"text", S(rest.substr(0, close + 1))},
                       {"start_byte", base + open},
                       {"end_byte", base + open + close + 1}}},
                     {"segments", J::array({segment(b, x), segment(b, y)})}});
            }
            i = q.find_first_of(space, j);
        }
    }
}
} // namespace
// Called only after exact and whitespace matching failed at a known locator.
export nlohmann::json recover(const nlohmann::json &blocks,
                              const std::string &locator,
                              const std::string &quote) {
    if (quote.size() > 48000 || blank(quote)) {
        return nullptr;
    }
    const J *source = nullptr, *other = nullptr;
    for (const auto &b : blocks) {
        if (field(b, "id") == locator) {
            source = &b;
        }
        const auto &text = field(b, "text");
        if (text.contains(quote)) {
            if (other || !unique_quote(text, quote)) {
                return nullptr;
            }
            other = &b;
        }
    }
    if (!source || blank(field(*source, "section"))) {
        return nullptr;
    }
    if (other) {
        if (source == other || source->at("section") != other->at("section")) {
            return nullptr;
        }
        return {{"method", "locator_recovered"},
                {"section", other->at("section")},
                {"segments", J::array({segment(*other, quote)})}};
    }
    J hits = J::array();
    for (std::size_t i = 1; i < blocks.size(); ++i) {
        if (&blocks[i - 1] == source || &blocks[i] == source) {
            across(blocks[i - 1], blocks[i], quote, hits);
        }
    }
    editorial(*source, quote, hits);
    if (hits.size() != 1) {
        return nullptr;
    }
    return hits[0];
}

// A unique form occurrence and a unique shared dictionary entry are both
// required.
export nlohmann::json morphology(const nlohmann::json &latin,
                                 const std::string &path,
                                 const std::string &term,
                                 const std::string &locator, std::size_t base,
                                 const std::string &quote) {
    if (!latin.contains("candidates")) {
        return nullptr;
    }
    const J *one = nullptr;
    for (const auto &hit : latin.at("candidates")) {
        if (hit.at("path") != path) {
            continue;
        }
        if (one || hit.at("term") != term || hit.at("locator") != locator ||
            hit.at("shared_lexemes").size() != 1) {
            return nullptr;
        }
        one = &hit;
    }
    if (!one) {
        return nullptr;
    }
    auto start = one->at("start_byte").get<std::size_t>(),
         end = one->at("end_byte").get<std::size_t>();
    if (start < base || start >= end || end - base > quote.size() ||
        quote.substr(start - base, end - start) != field(*one, "surface")) {
        return nullptr;
    }
    return *one;
}
} // namespace pdfocr::ocr::kg::resolution
