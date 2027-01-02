export module pdfocr.ocr.kg_expansion;
import std;
import nlohmann_json;
import pdfocr.ocr.kg_provider;
import pdfocr.ocr.kg_contract;
import pdfocr.ocr.kg_store;
import pdfocr.ocr.kg_spans;
import pdfocr.ocr.kg_volume;
import pdfocr.ocr.kg_work;

namespace pdfocr::ocr::kg {
export struct ExpansionRun {
    ProviderConfig provider{.provider = "openai",
                            .model = "gpt-6.2-sol",
                            .format = "schema",
                            .reasoning = "low",
                            .max_tokens = 128000,
                            .timeout = 900};
    std::string database;
    int start_span = 0, limit = 0;
    std::int64_t resume = 0;
    bool execute = false;
};
export struct WorkSample {
    nlohmann::json row, out;
};
namespace expansion {
using J = nlohmann::json;
using S = std::string;
using Reader = std::function<S(std::size_t)>;
using Sample = WorkSample;

std::vector<Sample> prepare(const J &manifest, const Reader &read,
                            const ExpansionRun &o) {
    auto blocks = delimit_work(manifest, read);
    const auto &spans = manifest.at("spans");
    if (o.start_span < 0 || std::size_t(o.start_span) >= blocks.size()) {
        throw std::invalid_argument("Início fora da obra");
    }
    std::vector<S> texts;
    for (const auto &b : blocks) {
        texts.push_back(b.at("text").get<S>());
    }
    auto sizes = count_kg_tokens(texts);
    std::size_t start = o.start_span, end = start, total = 0;
    std::set<S> sections;
    std::vector<Sample> samples;
    texts.clear();
    for (std::size_t target : {8000, 16000, 24000, 32000}) {
        while (end < blocks.size() && total + sizes.at(end) <= target) {
            sections.insert(blocks.at(end).at("section").get<S>());
            total += sizes.at(end++);
        }
        J row = {{"target", target},
                 {"ocr_tokens", total},
                 {"start_span", start},
                 {"end_span_exclusive", end},
                 {"status", "undersized"}};
        if (total * 10 < target * 9) {
            samples.push_back({row, nullptr});
            continue;
        }
        auto clip = manifest;
        clip["spans"] = J(spans.begin() + start, spans.begin() + end);
        auto out =
            prepare_work(o.provider, clip, read, "all", false, "execute");
        const auto &body = out.at("request").at("body");
        for (const auto &msg : body.at("messages")) {
            texts.push_back(msg.at("content").get<S>());
        }
        texts.push_back(body.at("response_format").dump());
        row.update(J{{"first", blocks.at(start).at("id")},
                     {"last", blocks.at(end - 1).at("id")},
                     {"sections", sections},
                     {"partial_end",
                      end < blocks.size() && blocks.at(end - 1).at("section") ==
                                                 blocks.at(end).at("section")},
                     {"request_sha256", out.at("request_sha256")},
                     {"status", "pending"}});
        samples.push_back({row, std::move(out)});
    }
    auto counts = count_kg_tokens(texts);
    std::size_t i = 0;
    for (auto &s : samples) {
        if (!s.out.is_null()) {
            s.row["estimated_prompt_tokens"] =
                counts.at(i) + counts.at(i + 1) + counts.at(i + 2);
            i += 3;
        }
    }
    if (!i) {
        throw std::invalid_argument(
            "Nenhum recorte com pelo menos 90% do alvo");
    }
    return samples;
}

void measure(Sample &s, int cap, std::vector<S> &visible) {
    auto &row = s.row;
    const auto &r = s.out.at("result");
    const auto ocr = row.at("ocr_tokens").get<double>();
    row.update(J{{"run_id", s.out.at("run_id")},
                 {"cached", s.out.at("cached")},
                 {"status", r.at("status")},
                 {"truncated", r.at("status") == "truncated"},
                 {"valid", r.at("valid")},
                 {"elapsed_ms", r.value("elapsed_ms", J(nullptr))},
                 {"finish_reason", r.value("finish_reason", J(nullptr))}});
    auto usage = r.value("usage", J(nullptr));
    if (!usage.is_object()) {
        usage = J::object();
    }
    for (auto key : {"prompt_tokens", "completion_tokens"}) {
        row[key] = usage.value(key, J(nullptr));
    }
    const auto input_details = usage.value("prompt_tokens_details", J(nullptr));
    row["cached_tokens"] =
        input_details.is_object()
            ? input_details.value("cached_tokens", J(nullptr))
            : J(nullptr);
    const auto details = usage.value("completion_tokens_details", J(nullptr));
    row["reasoning_tokens"] =
        details.is_object() ? details.value("reasoning_tokens", J(nullptr))
                            : J(nullptr);
    if (row.at("completion_tokens").is_number()) {
        double used = row.at("completion_tokens").get<double>();
        row["completion_per_ocr"] = used / ocr;
        row["cap_fraction"] = used / cap;
        row["remaining_tokens"] = cap - used;
    }
    if (r.contains("extraction")) {
        const auto &kg = r.at("extraction");
        if (kg.contains("warnings") && kg.at("warnings").is_array()) {
            row["coverage_limit"] =
                std::ranges::any_of(kg.at("warnings"), [](const J &w) {
                    return w.contains("code") &&
                           w.at("code") == "COVERAGE_LIMIT";
                });
        }
        for (S key : {"concepts", "arguments", "evidence"}) {
            if (kg.contains(key) && kg.at(key).is_array()) {
                row[key] = kg.at(key).size();
                row[key + "_per_1k"] = 1000.0 * kg.at(key).size() / ocr;
            }
        }
    }
    if (r.contains("finish_reason")) {
        auto envelope = parse_json(r.at("raw_response").get_ref<const S &>());
        const auto &msg = envelope.at("choices").at(0).at("message");
        if (msg.contains("content") && msg.at("content").is_string()) {
            visible.push_back(msg.at("content").get<S>());
            row["visible_bytes"] = visible.back().size();
        }
    }
}
} // namespace expansion

export nlohmann::json
run_work_samples(const nlohmann::json &manifest,
                 std::vector<WorkSample> &samples, const ExpansionRun &o,
                 decltype(&send_sdk_chat) send = send_sdk_chat) {
    using namespace expansion;
    const int cap = o.provider.max_tokens;
    if (o.limit < 0 || o.resume < 0 || (o.resume && !o.execute) ||
        (o.execute && o.database.empty()) || cap < 1 ||
        (o.provider.model == "gpt-6.2-sol" && cap > 128000)) {
        throw std::invalid_argument(
            "Confira os limites e informe --db com --execute");
    }
    std::optional<RunStore> db;
    if (!o.database.empty()) {
        db.emplace(o.database, o.execute);
    }
    int selected = 0, submitted = 0, cached = 0;
    std::size_t estimate = 0;
    bool stopped = false;
    std::vector<S> visible;
    for (auto &s : samples) {
        auto &[row, out] = s;
        if (out.is_null()) {
            continue;
        }
        auto old = db ? db->lookup_execution(out) : std::nullopt;
        const bool resume = o.resume && old && old->at("run_id") == o.resume &&
                            old->at("status") == "running";
        if (old && !resume) {
            row["run_id"] = old->at("run_id");
            if (!old->contains("result")) {
                row["status"] = "running";
                stopped = true;
                continue;
            }
            out["result"] = std::move(old->at("result"));
            out["run_id"] = row.at("run_id");
            out["cached"] = true;
        } else if (resume || (!o.resume && !stopped &&
                              (!o.limit || selected < o.limit))) {
            ++selected;
            estimate += row.at("estimated_prompt_tokens").get<std::size_t>();
            row["selected"] = true;
            if (!o.execute) {
                continue;
            }
            if (db->reserve(out, "", false, o.resume)) {
                auto id = out.at("run_id").get<std::int64_t>();
                ++submitted;
                std::println(stderr, "{} run={} target={} ocr={}",
                             row.contains("case") ? "kg-scope" : "kg-expansion",
                             id, row.at("target").dump(),
                             row.at("ocr_tokens").dump());
                auto start = std::chrono::steady_clock::now();
                try {
                    out["result"] =
                        send(o.provider, out.at("request"), evaluate_work);
                } catch (...) {
                    db->fail(id);
                    throw;
                }
                out["result"]["elapsed_ms"] =
                    std::chrono::duration_cast<std::chrono::milliseconds>(
                        std::chrono::steady_clock::now() - start)
                        .count();
                db->finish(id, out.at("result"));
            }
        } else {
            continue;
        }
        measure(s, cap, visible);
        cached += row.at("cached") == true;
        if (row.at("status") != "valid" && row.at("status") != "review") {
            stopped = true;
        }
    }
    if (o.resume && !selected) {
        throw std::invalid_argument("Run interrompido ausente nesta seleção");
    }
    auto tokens = count_kg_tokens(visible);
    std::size_t i = 0;
    J rows = J::array(), largest = nullptr;
    std::int64_t input = 0, output = 0, reported = 0;
    for (auto &s : samples) {
        auto &row = s.row;
        if (row.contains("visible_bytes")) {
            auto n = tokens.at(i++);
            row["visible_tokens"] = n;
            row["visible_per_ocr"] = n / row.at("ocr_tokens").get<double>();
        }
        if (row.contains("prompt_tokens") &&
            row.at("prompt_tokens").is_number_integer() &&
            row.at("completion_tokens").is_number_integer()) {
            input += row.at("prompt_tokens").get<std::int64_t>();
            output += row.at("completion_tokens").get<std::int64_t>();
            ++reported;
        }
        if (row.at("status") == "valid" && !row.value("coverage_limit", true) &&
            row.value("cap_fraction", 1.0) <= 0.75) {
            largest = row.at("target");
        }
        rows.push_back(std::move(row));
    }
    return J{{"schema_version", "kg-expansion-v1"},
             {"work_key", manifest.at("work_key")},
             {"model", o.provider.model},
             {"reasoning", o.provider.reasoning},
             {"max_tokens", cap},
             {"tokenizer", "o200k_base"},
             {"execute", o.execute},
             {"selected", selected},
             {"estimated_selected_input", estimate},
             {"selected_output_cap", std::int64_t(selected) * cap},
             {"submitted", submitted},
             {"cached", cached},
             {"usage",
              {{"reported", reported},
               {"prompt_tokens", input},
               {"completion_tokens", output}}},
             {"stopped", stopped},
             {"largest_valid_target_with_25pct_margin", largest},
             {"samples", rows}};
}
export nlohmann::json
run_expansion(const nlohmann::json &manifest,
              const std::function<std::string(std::size_t)> &read,
              const ExpansionRun &o,
              decltype(&send_sdk_chat) send = send_sdk_chat) {
    if (o.execute && o.database.empty()) {
        throw std::invalid_argument("Informe --db com --execute");
    }
    auto samples = expansion::prepare(manifest, read, o);
    return run_work_samples(manifest, samples, o, send);
}
} // namespace pdfocr::ocr::kg
