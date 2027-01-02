export module pdfocr.ocr.kg_reconcile;
import std;
import nlohmann_json;
import pdfocr.ocr.cache_digest;
import pdfocr.ocr.kg_contract;
import pdfocr.ocr.kg_work;

namespace pdfocr::ocr::kg {
namespace reconcile {
using J = nlohmann::json;
using S = std::string;

// Preserve case, punctuation, diacritics and word boundaries. Only runs
// of XML whitespace can change length.
S spaces(std::string_view text) {
    S out;
    for (char c : text) {
        if (std::string_view(" \t\r\n").contains(c)) {
            if (out.empty() || out.back() != ' ') {
                out += ' ';
            }
        } else {
            out += c;
        }
    }
    return out;
}

struct Context {
    std::map<S, S> sections;
    std::map<S, std::set<S>> page_sections;
    std::vector<S> texts;

    static S page(const S &locator) {
        return locator.substr(0, locator.rfind(':'));
    }
    explicit Context(const J &payload) {
        for (const auto &block : payload.at("blocks")) {
            const auto id = block.at("id").get<S>();
            const auto section = block.at("section").get<S>();
            sections.emplace(id, section);
            page_sections[page(id)].insert(section);
            texts.push_back(spaces(block.at("text").get_ref<const S &>()));
        }
    }

    bool unique(const S &needle) const {
        bool seen = false;
        for (const auto &text : texts) {
            const auto pos = text.find(needle);
            if (pos != S::npos) {
                if (seen || text.find(needle, pos + 1) != S::npos) {
                    return false;
                }
                seen = true;
            }
        }
        return seen;
    }

    S repair(J &ev, const J &match) const {
        if (ev.at("source") != "ocr_block" || match.value("truncated", false) ||
            match.at("candidates").size() != 1 ||
            (match.at("method") != "exact" &&
             match.at("method") != "normalized")) {
            return "review";
        }
        const auto &candidate = match.at("candidates").at(0);
        const auto dest = candidate.at("locator").get<S>();
        const auto src = ev.at("locator").get<S>();
        const auto &literal = candidate.at("segments")
                                  .at(0)
                                  .at("matched_quote")
                                  .get_ref<const S &>();
        const auto &quote = ev.at("quote").get_ref<const S &>();
        const auto key = spaces(quote);
        if (key != spaces(literal) || !unique(key)) {
            return "review";
        }
        if (src != dest) {
            // Do not transfer evidence to another page or voice. An
            // unknown block is safe only on a page with a single section.
            static const std::regex locator(
                R"([A-Za-z0-9._-]+:p[0-9]+:b[0-9]+@[0-9]+)");
            if (!std::regex_match(src, locator) || page(src) != page(dest) ||
                (sections.contains(src)
                     ? sections.at(src) != sections.at(dest)
                     : page_sections.at(page(dest)).size() != 1)) {
                return "review";
            }
        }
        const bool whitespace = quote != literal;
        ev["locator"] = dest;
        ev["quote"] = literal;
        if (src == dest) {
            return "whitespace";
        }
        return whitespace ? "locator_and_whitespace" : "locator";
    }
};
} // namespace reconcile

export nlohmann::json reconcile_work(const nlohmann::json &record) {
    using namespace reconcile;
    const auto &request = record.at("request");
    const auto &meta = record.at("prompt");
    const auto &user = request.at("body")
                           .at("messages")
                           .at(1)
                           .at("content")
                           .get_ref<const S &>();
    if (meta.at("kind") != "kg-work-v1" ||
        sha256_hex(request.dump()) != record.at("request_sha256").get<S>() ||
        sha256_hex(user) != meta.at("user_sha256").get<S>() ||
        sha256_hex(meta.at("manifest").dump()) !=
            meta.at("source_sha256").get<S>()) {
        throw std::invalid_argument("Requisição de obra ou hash incompatível");
    }
    const auto &raw =
        record.at("result").at("raw_response").get_ref<const S &>();
    const auto original = evaluate_work(request, raw);
    if ((original.at("status") != "review" &&
         original.at("status") != "valid") ||
        !original.at("validation").value("structural_valid", false) ||
        original.at("extraction") != record.at("result").at("extraction")) {
        throw std::invalid_argument(
            "Exige resposta completa com estrutura válida e extração íntegra");
    }
    const auto payload = parse_json(user);
    const Context context(payload);
    const auto &before = original.at("validation");
    auto extraction = original.at("extraction");
    auto changes = J::array();
    auto &items = extraction.at("evidence");
    for (std::size_t i = 0; i < items.size(); ++i) {
        auto &ev = items.at(i);
        const auto &match = before.at("evidence_matches").at(i);
        if (match.at("accepted").get<bool>()) {
            continue;
        }
        const auto old = ev;
        const auto action = context.repair(ev, match);
        if (action != "review") {
            changes.push_back({{"evidence_id", ev.at("id")},
                               {"action", action},
                               {"before", old},
                               {"after", ev}});
        }
    }
    auto validation = validate_work(payload, extraction, false);
    auto pending = J::array();
    for (const auto &match : validation.at("evidence_matches")) {
        if (!match.at("accepted").get<bool>()) {
            pending.push_back(match.at("evidence_id"));
        }
    }
    const auto accepted_before = std::ranges::count_if(
        before.at("evidence_matches"),
        [](const J &match) { return match.at("accepted").get<bool>(); });
    const auto count = items.size();
    J summary = {{"total", count},
                 {"accepted_before", accepted_before},
                 {"accepted_after", count - pending.size()},
                 {"corrected", changes.size()},
                 {"pending", pending}};
    return {{"policy", "kg-work-reconcile-v1"},
            {"work_key", meta.at("manifest").at("work_key")},
            {"model", request.at("body").at("model")},
            {"source_run_id", record.at("run_id")},
            {"request_sha256", record.at("request_sha256")},
            {"raw_response_sha256", sha256_hex(raw)},
            {"source_sha256", meta.at("source_sha256")},
            {"summary", summary},
            {"changes", std::move(changes)},
            {"extraction", std::move(extraction)},
            {"validation", std::move(validation)}};
}
} // namespace pdfocr::ocr::kg
