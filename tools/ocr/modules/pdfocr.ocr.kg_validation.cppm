export module pdfocr.ocr.kg_validation;
import std;
import nlohmann_json;
import pdfocr.ocr.kg_contract;
import pdfocr.ocr.kg_unicode;
import pdfocr.ocr.kg_evidence;

namespace pdfocr::ocr::kg {
using Result = nlohmann::json;

export Result validate(const EvidenceIndex &index, const Result &response,
                       bool concepts_only = false, bool truncated = false) {
    Result errors = Result::array(), warnings = Result::array(),
           matches = Result::array();
    Result out = {{"policy", "kg-local-cpp-v1"},
                  {"semantic_support", "not_evaluated"},
                  {"offset_basis", "source_utf8_bytes"},
                  {"valid", false},
                  {"schema_valid", false},
                  {"structural_valid", false},
                  {"source_valid", false},
                  {"truncated", truncated}};
    Extraction data;
    try {
        data = extraction(response);
    } catch (const std::exception &e) {
        out["errors"] = Result::array({e.what()});
        return out;
    }
    out["schema_valid"] = true;
    std::set<std::string> ids, concepts, evidence, labels, summary;
    auto check = [&](const auto &items) {
        for (const auto &item : items) {
            if (!ids.insert(item.id).second) {
                errors.push_back("duplicate_id:" + item.id);
            }
        }
    };
    check(data.concepts);
    check(data.arguments);
    check(data.evidence);
    for (const auto &c : data.concepts) {
        concepts.insert(c.id);
        if (!labels.insert(folded(c.label)).second) {
            warnings.push_back("duplicate_label:" + c.id);
        }
    }
    std::map<std::string, int> counts;
    bool sources_ok = true;
    for (const auto &e : data.evidence) {
        evidence.insert(e.id);
        if (e.source == Source::summary_segment) {
            summary.insert(e.id);
        }
        auto match = index.match(e);
        const auto method = match.at("method").get<std::string>();
        ++counts[method];
        if (!match.at("accepted").get<bool>()) {
            sources_ok = false;
            warnings.push_back("review:" + e.id + ":" + method);
        }
        matches.push_back(std::move(match));
    }
    auto refs = [&](const auto &items) {
        for (const auto &item : items) {
            bool only_summary = true;
            for (const auto &ref : item.evidence_ids) {
                if (!evidence.contains(ref)) {
                    errors.push_back("missing_evidence:" + item.id + ":" + ref);
                }
                only_summary &= summary.contains(ref);
            }
            if (only_summary) {
                warnings.push_back("summary_only:" + item.id);
            }
        }
    };
    refs(data.concepts);
    refs(data.arguments);
    for (const auto &a : data.arguments) {
        for (const auto &id : a.concept_ids) {
            if (!concepts.contains(id)) {
                errors.push_back("missing_concept:" + a.id + ":" + id);
            }
        }
    }
    if (concepts_only && !data.arguments.empty()) {
        errors.push_back("concepts_only_with_arguments");
    }
    out["structural_valid"] = errors.empty();
    if (truncated) {
        errors.push_back("provider_output_limit_reached");
    }
    for (auto group = response.begin(); group != response.end(); ++group) {
        const auto &items = *group;
        if (items.is_array()) {
            for (std::size_t i = 0; i < items.size(); ++i) {
                for (auto field = items[i].begin(); field != items[i].end();
                     ++field) {
                    const auto &value = *field;
                    auto invalid = [](const Result &v) {
                        return v.is_string() &&
                               corrupt(v.get_ref<const std::string &>());
                    };
                    if (invalid(value) ||
                        (value.is_array() &&
                         std::ranges::any_of(value, invalid))) {
                        errors.push_back(
                            std::format("invalid_unicode:{}[{}].{}",
                                        group.key(), i, field.key()));
                    }
                }
            }
        }
    }
    out["source_valid"] = sources_ok;
    out["valid"] = errors.empty() && sources_ok;
    out["errors"] = errors;
    out["warnings"] = warnings;
    out["evidence_counts"] = counts;
    out["evidence_matches"] = std::move(matches);
    return out;
}
} // namespace pdfocr::ocr::kg
