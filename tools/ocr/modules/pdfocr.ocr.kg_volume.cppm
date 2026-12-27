export module pdfocr.ocr.kg_volume;
import std;
import tiktokencxx;
import nlohmann_json;
import pdfocr.ocr.kg_summaries;
import pdfocr.ocr.kg_boundaries;
import pdfocr.ocr.kg_spans;

namespace pdfocr::ocr::kg {
export namespace planning {
inline constexpr int context_tokens = 1'000'000;
inline constexpr int output_tokens = 128'000;
} // namespace planning

namespace {
using S = std::string;
using J = nlohmann::json;

std::size_t count_tokens(std::string_view text) {
    // OCR may contain literal special-token markers. Keep them as ordinary text.
    static const auto encoder = tiktokencxx::get_encoding("o200k_base");
    return encoder.encode_ordinary(text).size();
}

S joined(const J &blocks) {
    S text;
    for (const auto &b : blocks) {
        if (!text.empty()) {
            text += "\n\n";
        }
        text += b.at("text").get_ref<const S &>();
    }
    return text;
}
} // namespace

export std::vector<std::size_t>
count_kg_tokens(const std::vector<std::string> &texts) {
    std::vector<std::size_t> counts;
    counts.reserve(texts.size());
    for (const auto &text : texts) {
        counts.push_back(count_tokens(text));
    }
    return counts;
}

export nlohmann::json volume_report(SummarySources &sources,
                                    const std::string &volume,
                                    const std::string &root, std::int64_t run,
                                    int context, int output, int overhead) {
    if (run < 0 || output <= 0 || overhead < 0 || context <= output ||
        context - output <= overhead) {
        throw std::invalid_argument(
            "Run inválido ou janela sem espaço para OCR");
    }
    BoundaryVolume input(sources, volume, root);
    if (input.works.empty()) {
        throw std::invalid_argument("Volume sem obras no índice");
    }
    J rows = J::array();
    std::map<int, std::size_t> page_tokens, owners;
    std::map<std::size_t, std::size_t> candidates;
    for (const auto &work : input.works) {
        const auto key = work.at("work_key").get<S>();
        J row = {{"work_key", key},
                 {"title", work.at("title")},
                 {"author", work.at("author")},
                 {"status", "blocked"},
                 {"review_required", true},
                 {"interval_tokens", nullptr},
                 {"candidate_tokens", nullptr},
                 {"shared_pages", J::array()},
                 {"fits_estimate", nullptr}};
        if (!input.physical(work.at("start_file"))) {
            row["blockers"] = {"missing_start"};
            rows.push_back(std::move(row));
            continue;
        }
        auto report =
            boundary_report(sources, input, key, run, nullptr, "VulgClementine",
                            [&](int n, const J &blocks) {
                                if (!page_tokens.contains(n)) {
                                    page_tokens[n] = count_tokens(joined(blocks));
                                }
                            });
        row["html_verified_pages"] = J::array();
        for (const auto &field : {"first", "last", "end_method", "blockers"}) {
            row[field] = report.at(field);
        }
        std::map<S, int> matches;
        std::set<int> runs;
        for (const auto &p : report.at("pages")) {
            if (!p.at("inside").get<bool>()) {
                continue;
            }
            const auto n = p.at("page").get<int>();
            ++owners[n];
            auto &summary = p.at("summary");
            ++matches[summary.at("ocr_match").get<S>()];
            if (summary.contains("run")) {
                runs.insert(summary.at("run").get<int>());
            }
            for (const auto &signal : p.at("signals")) {
                if (signal == "html_verified") {
                    row["html_verified_pages"].push_back(n);
                }
            }
        }
        row["ocr_match"] = matches;
        row["summary_runs"] = runs;
        if (!report.at("manifest").is_null()) {
            auto blocks = delimit_work(report.at("manifest"),
                                       [&](int n) { return input.read(n); });
            candidates[rows.size()] = count_tokens(joined(blocks));
            row["status"] = "candidate";
            row["manifest"] = std::move(report.at("manifest"));
        }
        rows.push_back(std::move(row));
    }
    std::size_t fits = 0;
    for (std::size_t i = 0; i < rows.size(); ++i) {
        auto &row = rows.at(i);
        if (!row.contains("first")) {
            continue;
        }
        const int first = row.at("first").get<int>(),
                  last = row.at("last").get<int>();
        std::size_t total = 0;
        int measured = 0;
        for (auto it = owners.lower_bound(first);
             it != owners.end() && it->first <= last; ++it) {
            auto n = it->first;
            if (it->second > 1) {
                row["shared_pages"].push_back(n);
            }
            if (page_tokens.contains(n)) {
                total += page_tokens.at(n);
                ++measured;
            }
        }
        row["measured_pages"] = measured;
        row["measured_tokens"] = total;
        if (measured == last - first + 1) {
            row["interval_tokens"] = total;
        }
        if (candidates.contains(i)) {
            total = candidates.at(i);
            row["candidate_tokens"] = total;
        } else if (row.at("interval_tokens").is_null()) {
            continue;
        }
        const auto estimate = total + (total + 19) / 20 + overhead + output;
        row["estimated_total"] = estimate;
        row["fits_estimate"] = estimate <= static_cast<std::size_t>(context);
        if (candidates.contains(i) && row.at("fits_estimate") == true) {
            ++fits;
        }
    }
    J totals = {
        {"works", rows.size()},
        {"candidates", candidates.size()},
        {"blocked", rows.size() - candidates.size()},
        {"candidates_fitting", fits},
        {"indexed_pages", owners.size()},
        {"shared_pages", std::ranges::count_if(owners, [](const auto &p) {
             return p.second > 1;
         })}};
    return {{"schema_version", "kg-volume-v1"},
            {"mode", "dry_run"},
            {"volume", volume},
            {"run", run},
            {"budget",
             {{"encoding", "o200k_base"},
              {"context", context},
              {"max_tokens", output},
              {"overhead", overhead},
              {"markup_percent", 5}}},
            {"totals", totals},
            {"works", std::move(rows)}};
}
} // namespace pdfocr::ocr::kg
