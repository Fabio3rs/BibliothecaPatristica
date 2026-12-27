export module pdfocr.ocr.kg_anchor_review;
import std;
import nlohmann_json;
import pdfocr.ocr.kg_anchors;
import pdfocr.ocr.kg_evidence;
import pdfocr.ocr.kg_contract;

namespace pdfocr::ocr::kg::anchors {
namespace {
using Json = nlohmann::json;
using Text = std::string;

// Keep the comparison stricter than the shared NFC/case/notes search.
// A whitespace run may change length, but never join or split words.
Text spaces(std::string_view text) {
    Text key;
    for (char c : text) {
        if (c == ' ' || c == '\r' || c == '\n' || c == '\t') {
            if (key.empty() || key.back() != ' ') {
                key.push_back(' ');
            }
        } else {
            key.push_back(c);
        }
    }
    return key;
}
} // namespace

// Restricted to the submitted locator, even if a better hit exists elsewhere.
export nlohmann::json anchor_candidate(const std::string &id,
                                       const std::string &locator,
                                       const std::string &text,
                                       const std::string &quote) {
    Json payload;
    payload["blocks"] = Json::array({Json{{"id", locator}, {"text", text}}});
    const EvidenceIndex index(payload);
    auto hit = index.match({id, Source::ocr_block, locator, quote});
    bool recover = false;
    if (hit.at("method") == "normalized" &&
        hit.at("position_resolved") == true) {
        const auto &original = hit.at("candidates")[0]
                                   .at("segments")[0]
                                   .at("matched_quote")
                                   .get_ref<const Text &>();
        recover = spaces(original) == spaces(quote);
    }
    hit["accepted"] = recover;
    if (recover) {
        hit["method"] = "whitespace";
    }
    return hit;
}

export nlohmann::json review_anchors(const Experiment &exp,
                                     const nlohmann::json &answer) {
    const auto strict = exp.validate(answer);
    auto corrected = answer;
    Json audit = Json::array();
    std::set<Text> absent;
    for (const auto &error : strict.at("errors")) {
        const auto &msg = error.get_ref<const Text &>();
        if (msg.starts_with("absent:")) {
            absent.insert(msg.substr(7));
        }
    }
    for (auto &anchor : corrected.at("anchors")) {
        auto id = anchor.at("id").get<Text>();
        if (!absent.erase(id)) {
            continue;
        }
        auto loc = anchor.at("locator").get<Text>();
        auto match = anchor_candidate(id, loc, exp.blocks.at(loc).text,
                                      anchor.at("text").get<Text>());
        if (match.at("accepted") == true) {
            anchor["text"] =
                match.at("candidates")[0].at("segments")[0].at("matched_quote");
        }
        audit.push_back(std::move(match));
    }
    auto validation = exp.validate(corrected);
    return {{"strict", strict},
            {"fallback", audit},
            {"reconciled", validation},
            {"answer", corrected}};
}
} // namespace pdfocr::ocr::kg::anchors
