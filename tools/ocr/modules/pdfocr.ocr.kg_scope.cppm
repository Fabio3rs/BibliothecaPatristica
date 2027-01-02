export module pdfocr.ocr.kg_scope;
import std;
import nlohmann_json;
import pdfocr.ocr.kg_provider;
import pdfocr.ocr.kg_spans;
import pdfocr.ocr.kg_volume;
import pdfocr.ocr.kg_work;
import pdfocr.ocr.kg_expansion;
import pdfocr.ocr.kg_scope_metrics;

namespace pdfocr::ocr::kg {
export nlohmann::json
run_scope(const nlohmann::json &manifest,
          const std::function<std::string(std::size_t)> &read,
          const ExpansionRun &o, int local = 0,
          decltype(&send_sdk_chat) send = send_sdk_chat) {
    using J = nlohmann::json;
    using S = std::string;
    using N = std::size_t;
    if (local < 0 || o.start_span < 0 || manifest.contains("reading_context")) {
        throw std::invalid_argument(
            "Confira o início e o contexto local. Use manifesto sem pistas.");
    }
    const auto blocks = delimit_work(manifest, read);
    const auto &spans = manifest.at("spans");
    std::vector<S> texts;
    for (const auto &b : blocks) {
        texts.push_back(b.at("text").get<S>());
    }
    auto sizes = count_kg_tokens(texts);
    std::vector<N> prefix{0};
    for (auto n : sizes) {
        prefix.push_back(prefix.back() + n);
    }
    // Use the same cumulative OCR budgets as kg-expansion, without splitting a
    // span.
    std::array<N, 5> cut{N(o.start_span)};
    J units = J::array();
    auto labeled = manifest;
    for (int u = 0; u < 4; ++u) {
        N start = cut[u], end = start, target = 8000 * (u + 1);
        while (end < blocks.size() &&
               prefix[end + 1] - prefix[cut[0]] <= target) {
            ++end;
        }
        if (end == start || prefix[end] - prefix[cut[0]] < target * 9 / 10) {
            throw std::invalid_argument(
                "Trechos insuficientes para quatro unidades de OCR");
        }
        cut[u + 1] = end;
        for (N i = start; i < end; ++i) {
            labeled["spans"][i]["section"] = "s" + std::to_string(u + 1);
        }
        units.push_back({{"unit", u + 1},
                         {"start_span", start},
                         {"end_span_exclusive", end},
                         {"first", blocks.at(start).at("id")},
                         {"last", blocks.at(end - 1).at("id")},
                         {"ocr_tokens", prefix[end] - prefix[start]}});
    }
    texts.clear();
    std::vector<WorkSample> samples;
    auto add = [&](S id, int u, N begin, N end, bool scoped) {
        auto clip = scoped ? labeled : manifest;
        const auto &src = clip.at("spans");
        auto subset = J(src.begin() + begin, src.begin() + end);
        clip["spans"] = std::move(subset);
        S target = scoped ? "s" + std::to_string(u + 1) : "all";
        auto out =
            prepare_work(o.provider, clip, read, target, false, "execute");
        auto &body = out.at("request").at("body");
        for (const auto &msg : body.at("messages")) {
            texts.push_back(msg.at("content").get<S>());
        }
        texts.push_back(body.at("response_format").dump());
        J row = {{"case", id},
                 {"target", id},
                 {"unit", u + 1},
                 {"status", "pending"},
                 {"ocr_tokens", u < 0 ? prefix[end] - prefix[begin]
                                      : prefix[cut[u + 1]] - prefix[cut[u]]},
                 {"context_tokens", prefix[end] - prefix[begin]},
                 {"start_span", begin},
                 {"end_span_exclusive", end},
                 {"request_sha256", out.at("request_sha256")}};
        samples.push_back({row, std::move(out)});
    };
    // Complete the first pair early and keep the shared-prefix calls together.
    add("A1", 0, cut[0], cut[1], false);
    for (int u = 0; u < 4; ++u) {
        add("B" + std::to_string(u + 1), u, cut.front(), cut.back(), true);
    }
    for (int u = 1; u < 4; ++u) {
        add("A" + std::to_string(u + 1), u, cut[u], cut[u + 1], false);
    }
    add("C1", -1, cut.front(), cut.back(), false);
    if (local) {
        for (int u = 0; u < 4; ++u) {
            N begin = cut[u], end = cut[u + 1];
            while (begin > cut.front() &&
                   prefix[cut[u]] - prefix[begin - 1] <= N(local)) {
                --begin;
            }
            while (end < cut.back() &&
                   prefix[end + 1] - prefix[cut[u + 1]] <= N(local)) {
                ++end;
            }
            if (begin == cut[u] && end == cut[u + 1]) {
                throw std::invalid_argument(
                    "Contexto local insuficiente para incluir outro trecho");
            }
            if (begin == cut.front() && end == cut.back()) {
                throw std::invalid_argument("Contexto local igual ao global");
            }
            add("D" + std::to_string(u + 1), u, begin, end, true);
        }
    }
    auto tokens = count_kg_tokens(texts);
    N i = 0;
    for (auto &sample : samples) {
        sample.row["estimated_prompt_tokens"] =
            tokens.at(i) + tokens.at(i + 1) + tokens.at(i + 2);
        i += 3;
    }
    auto report = run_work_samples(manifest, samples, o, send);
    report["schema_version"] = "kg-scope-v1";
    report["units"] = units;
    report["local_tokens"] = local;
    report.erase("largest_valid_target_with_25pct_margin");
    report["cases"] = J::object();
    report["order"] = J::array();
    i = 0;
    for (auto &row : report.at("samples")) {
        const auto &out = samples.at(i++).out;
        if (out.contains("result")) {
            const auto &r = out.at("result");
            if (r.contains("validation")) {
                row["errors"] = r.at("validation").value("errors", J::array());
            }
            if (row.at("status") == "valid") {
                row["warnings"] = r.at("extraction").at("warnings");
                for (int u = 0; u < 4; ++u) {
                    if (row.at("unit") == 0 || row.at("unit") == u + 1) {
                        row["profiles"][std::to_string(u + 1)] =
                            scope_profile(J(blocks.begin() + cut[u],
                                            blocks.begin() + cut[u + 1]),
                                          r);
                    }
                }
            }
        }
        auto id = row.at("case").get<S>();
        report["order"].push_back(id);
        report["cases"][id] = std::move(row);
    }
    report.erase("samples");
    return report;
}
} // namespace pdfocr::ocr::kg
