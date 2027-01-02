export module pdfocr.ocr.kg_position_run;
import std;
import nlohmann_json;
import pdfocr.ocr.cache_digest;
import pdfocr.ocr.kg_contract;
import pdfocr.ocr.kg_provider;
import pdfocr.ocr.kg_position;
import pdfocr.ocr.kg_store;

namespace pdfocr::ocr::kg {
export struct PositionRun {
    ProviderConfig provider{.provider = "openai",
                            .model = "gpt-6.2-sol",
                            .format = "json",
                            .reasoning = "low",
                            .max_tokens = 2048,
                            .timeout = 300};
    std::string suite = "smoke", database;
    std::string batch_results;
    bool export_batch = false;
    bool execute = false;
    int limit = 0;
    std::int64_t resume = 0;
};
namespace position_run {
using J = nlohmann::json;
using S = std::string;
struct Case {
    J metadata, request, ref;
    std::optional<J> previous;
};

bool smoke(int probe, int window, int position) {
    return (probe == 2 || probe == 3) && (window == 8000 || window == 32000) &&
           (position == 10 || position == 50 || position == 90);
}

std::vector<Case> prepare(const J &plan, const PositionRun &options) {
    const auto &cfg = options.provider;
    if (cfg.tier == "flex" &&
        (cfg.model == "gpt-6.2-sol" || cfg.model == "gpt-6.2-astra" ||
         cfg.model == "gpt-6.3-astra")) {
        throw std::invalid_argument("Flex indisponível para " + cfg.model +
                                    ". Use --export-batch sem --service-tier.");
    }
    if ((options.export_batch || !options.batch_results.empty()) &&
        (options.execute || !options.database.empty() ||
         cfg.provider != "openai" || !cfg.tier.empty() ||
         (!options.batch_results.empty() &&
          (options.export_batch || options.limit)))) {
        throw std::invalid_argument("Batch usa o plano OpenAI sem execução "
                                    "direta, banco ou tier explícito");
    }
    if (plan.at("schema_version") != "kg-position-v1" ||
        !plan.at("trials").is_array() || !plan.at("references").is_array() ||
        (options.suite != "smoke" && options.suite != "full") ||
        options.limit < 0 || options.resume < 0 ||
        (!options.execute && options.resume) ||
        (options.execute && options.database.empty()) || cfg.retries != 0 ||
        (cfg.model == "gpt-6.2-sol" &&
         (cfg.reasoning == "none" || cfg.max_tokens > 128000))) {
        throw std::invalid_argument(
            "Confira plano, modelo, seleção e banco de execução");
    }
    std::set<S> ids;
    std::set<std::tuple<int, int, int>> coords;
    std::vector<Case> cases;
    for (const auto &trial : plan.at("trials")) {
        const int probe = trial.at("probe").get<int>(),
                  window = trial.at("window").get<int>(),
                  pos = trial.at("target_percent").get<int>();
        if (options.suite == "smoke" && !smoke(probe, window, pos)) {
            continue;
        }
        const auto &messages = trial.at("messages");
        const auto id = trial.at("id").get<S>();
        auto actual = trial.at("actual_percent").get<double>();
        if (probe <= 0 || window <= 0 || pos < 0 || pos > 100 || actual < 0 ||
            actual > 100 || !trial.at("input_tokens").is_number_unsigned() ||
            !coords.emplace(probe, window, pos).second ||
            !ids.insert(id).second || sha256_hex(messages.dump()) != id ||
            messages.size() != 2 || messages.at(0).at("role") != "system" ||
            messages.at(1).at("role") != "user") {
            throw std::invalid_argument("Caso duplicado ou inconsistente: " +
                                        id);
        }
        const auto &ref = plan.at("references").at(probe - 1);
        const auto &user = messages.at(1).at("content").get_ref<const S &>();
        if (ref.at("probe") != probe ||
            !user.ends_with("\nCue: " + ref.at("cue").get<S>()) ||
            !user.contains("[" + ref.at("locator").get<S>() + "]\n") ||
            !user.contains(ref.at("quote").get<S>())) {
            throw std::invalid_argument("Referência incompatível com o teste " +
                                        id);
        }
        // Only the two messages are passed to the SDK. Keep labels local.
        auto request = chat_request(cfg, messages.at(0).at("content").get<S>(),
                                    user, nullptr, "");
        if (request.at("body").at("messages") != messages) {
            throw std::invalid_argument("Mensagens divergentes");
        }
        J meta = {{"id", id},
                  {"probe", probe},
                  {"window", window},
                  {"target_percent", pos},
                  {"actual_percent", actual},
                  {"input_tokens", trial.at("input_tokens")},
                  {"selected", false}};
        J out = {{"mode", "execute"},
                 {"request_sha256", sha256_hex(request.dump())},
                 {"prompt",
                  {{"kind", "kg-position-v1"},
                   {"work_key", plan.at("work_key")},
                   {"trial_id", id}}},
                 {"request", std::move(request)}};
        cases.push_back({std::move(meta), std::move(out), ref, {}});
    }
    if (cases.empty() || (options.suite == "smoke" && cases.size() != 12)) {
        throw std::invalid_argument(
            "Amostra ausente ou incompleta no plano. Confira --suite");
    }
    return cases;
}
J decode(const J &request, const S &raw) {
    auto out =
        decode_chat(request, raw, "answer", [](const J &a, bool truncated) {
            bool valid =
                !truncated && a.is_object() && a.size() == 2 &&
                a.contains("locator") && a.contains("quote") &&
                ((a.at("locator").is_string() && a.at("quote").is_string()) ||
                 (a.at("locator").is_null() && a.at("quote").is_null()));
            return J{{"valid", valid}};
        });
    if (out.at("status") != "invalid_envelope") {
        const auto envelope = parse_json(raw);
        out["service_tier"] = envelope.value("service_tier", J(nullptr));
        out["response_model"] = envelope.value("model", J(nullptr));
    }
    return out;
}

J batch_items(const std::vector<Case> &cases, int limit) {
    J rows = J::array();
    for (const auto &c : cases) {
        if (limit && rows.size() >= std::size_t(limit)) {
            break;
        }
        rows.push_back({{"custom_id", c.request.at("request_sha256")},
                        {"method", "POST"},
                        {"url", "/v1/chat/completions"},
                        {"body", c.request.at("request").at("body")}});
    }
    return rows;
}

void read_batch(std::vector<Case> &cases, const S &path) {
    std::ifstream input(path);
    if (!input) {
        throw std::invalid_argument("Não foi possível abrir o arquivo Batch");
    }
    std::map<S, Case *> expected;
    for (auto &c : cases) {
        expected.emplace(c.request.at("request_sha256").get<S>(), &c);
    }
    for (S line; std::getline(input, line);) {
        if (line.empty()) {
            continue;
        }
        auto item = parse_json(line);
        auto id = item.at("custom_id").get<S>();
        auto it = expected.find(id);
        if (it == expected.end()) {
            throw std::invalid_argument("custom_id desconhecido ou repetido: " +
                                        id);
        }
        auto &out = it->second->request;
        expected.erase(it);
        if ((item.contains("error") && !item.at("error").is_null()) ||
            item.at("response").at("status_code") != 200) {
            out["result"] = {{"valid", false}, {"status", "batch_error"}};
        } else {
            out["result"] = decode(out.at("request"),
                                   item.at("response").at("body").dump());
        }
        out["cached"] = false;
        out["run_id"] = nullptr;
    }
    if (input.bad() || expected.size() == cases.size()) {
        throw std::invalid_argument("Arquivo Batch vazio ou ilegível");
    }
}

struct Stats {
    int scheduled = 0, completed = 0, valid = 0, truncated = 0, locator = 0,
        quote = 0, both = 0;
    void add(const J &row) {
        ++scheduled;
        if (!row.contains("score")) {
            return;
        }
        ++completed;
        valid += row.at("status") == "valid";
        truncated += row.at("status") == "truncated";
        locator += row.at("score").at("locator") == true;
        quote += row.at("score").at("quote") == true;
        both += row.at("score").at("both") == true;
    }
    J json() const {
        return {
            {"scheduled", scheduled},
            {"completed", completed},
            {"valid", valid},
            {"truncated", truncated},
            {"locator", locator},
            {"quote", quote},
            {"both", both},
            {"accuracy", completed ? J(double(both) / completed) : J(nullptr)}};
    }
};

// Compare the same probe at all three positions. Do not attribute a
// transport/format failure to the location of a passage.
J center_gap(const J &rows) {
    std::map<int, std::map<int, std::map<int, bool>>> scores;
    for (const auto &row : rows) {
        auto &probe =
            scores[row.at("window").get<int>()][row.at("probe").get<int>()];
        if (row.at("status") == "valid") {
            probe[row.at("target_percent").get<int>()] =
                row.at("score").at("both").get<bool>();
        }
    }
    J result = J::array();
    for (const auto &[window, probes] : scores) {
        int paired = 0, center = 0, edges = 0;
        for (const auto &[id, hits] : probes) {
            if (hits.contains(10) && hits.contains(50) && hits.contains(90)) {
                ++paired;
                center += hits.at(50);
                edges += hits.at(10) + hits.at(90);
            }
        }
        result.push_back({{"window", window},
                          {"paired_probes", paired},
                          {"edges_minus_center_pp",
                           paired ? J(100.0 * (edges / 2.0 - center) / paired)
                                  : J(nullptr)}});
    }
    return result;
}
} // namespace position_run

export nlohmann::json
run_position(const nlohmann::json &plan, const PositionRun &options,
             decltype(&send_sdk_chat) send = send_sdk_chat) {
    using namespace position_run;
    auto cases = prepare(plan, options);
    if (options.export_batch) {
        return batch_items(cases, options.limit);
    }
    const bool batch = !options.batch_results.empty();
    if (batch) {
        read_batch(cases, options.batch_results);
    }
    std::optional<RunStore> store;
    if (!options.database.empty()) {
        store.emplace(options.database, options.execute);
    }
    bool resume_found = false;
    std::int64_t estimated = 0, prompt_tokens = 0, completion_tokens = 0;
    int pending = 0, submitted = 0, cached = 0, usage_count = 0;
    for (auto &c : cases) {
        if (batch) {
            continue;
        }
        if (store) {
            c.previous = store->lookup_execution(c.request);
        }
        if (c.previous) {
            if (c.previous->at("status") == "running" &&
                c.previous->at("run_id") == options.resume) {
                resume_found = true;
            } else {
                continue;
            }
        }
        if (!options.limit || pending < options.limit) {
            ++pending;
            estimated += c.metadata.at("input_tokens").get<std::int64_t>();
            c.metadata["selected"] = true;
        } else if (c.previous) {
            throw std::invalid_argument(
                "O limite não inclui o run solicitado para retomada");
        }
    }
    if (options.resume && !resume_found) {
        throw std::invalid_argument(
            "Execução interrompida ausente nesta seleção");
    }
    Stats all;
    std::map<std::pair<int, int>, Stats> groups;
    J rows = J::array();
    for (auto &c : cases) {
        auto &row = c.metadata;
        auto &out = c.request;
        row["status"] = batch ? "missing" : "pending";
        row["request_sha256"] = out.at("request_sha256");
        if (c.previous && c.previous->contains("result")) {
            out["result"] = std::move(c.previous->at("result"));
            out["run_id"] = c.previous->at("run_id");
            out["cached"] = true;
        } else if (c.previous && c.previous->at("run_id") != options.resume) {
            row["status"] = "running";
            row["run_id"] = c.previous->at("run_id");
        } else if (options.execute && row.value("selected", false)) {
            if (store->reserve(out, "", false,
                               c.previous ? options.resume : 0)) {
                auto id = out.at("run_id").get<std::int64_t>();
                ++submitted;
                std::println(stderr,
                             "kg-position-run [{}/{}] run={} probe={} "
                             "window={} position={}%",
                             submitted, pending, id, row.at("probe").dump(),
                             row.at("window").dump(),
                             row.at("target_percent").dump());
                auto start = std::chrono::steady_clock::now();
                try {
                    out["result"] =
                        send(options.provider, out.at("request"), decode);
                } catch (...) {
                    store->fail(id);
                    throw;
                }
                out["result"]["elapsed_ms"] =
                    std::chrono::duration_cast<std::chrono::milliseconds>(
                        std::chrono::steady_clock::now() - start)
                        .count();
                store->finish(id, out.at("result"));
            }
        }
        if (out.contains("result")) {
            const auto &r = out.at("result");
            row["run_id"] = out.at("run_id");
            row["cached"] = out.at("cached");
            cached += out.at("cached") == true;
            row["status"] = r.at("status");
            row["elapsed_ms"] = r.value("elapsed_ms", J(nullptr));
            row["service_tier"] = r.value("service_tier", J(nullptr));
            row["response_model"] = r.value("response_model", J(nullptr));
            row["answer"] = r.value("answer", J(nullptr));
            row["score"] = score_position(
                c.ref, r.at("valid") == true ? row.at("answer") : J(nullptr));
            row["usage"] = r.value("usage", J(nullptr));
            const auto &usage = row.at("usage");
            if (usage.is_object() && usage.contains("prompt_tokens") &&
                usage.at("prompt_tokens").is_number_integer() &&
                usage.contains("completion_tokens") &&
                usage.at("completion_tokens").is_number_integer()) {
                prompt_tokens += usage.at("prompt_tokens").get<std::int64_t>();
                completion_tokens +=
                    usage.at("completion_tokens").get<std::int64_t>();
                ++usage_count;
            }
        }
        all.add(row);
        groups[{row.at("window").get<int>(),
                row.at("target_percent").get<int>()}]
            .add(row);
        rows.push_back(std::move(row));
    }
    J breakdown = J::array();
    for (const auto &[key, stats] : groups) {
        auto item = stats.json();
        item["window"] = key.first;
        item["target_percent"] = key.second;
        breakdown.push_back(std::move(item));
    }
    const auto &cfg = options.provider;
    return {
        {"schema_version", "kg-position-results-v1"},
        {"mode", batch             ? "batch_results"
                 : options.execute ? "execute"
                                   : "dry_run"},
        {"model", cfg.model},
        {"requested_service_tier", cfg.tier.empty() ? J(nullptr) : J(cfg.tier)},
        {"reasoning", cfg.reasoning},
        {"suite", options.suite},
        {"work_key", plan.at("work_key")},
        {"max_tokens", cfg.max_tokens},
        {"planned_calls", pending},
        {"estimated_input_tokens", estimated},
        {"submitted", submitted},
        {"cached", cached},
        {"usage",
         {{"reported", usage_count},
          {"prompt_tokens", prompt_tokens},
          {"completion_tokens", completion_tokens}}},
        {"totals", all.json()},
        {"by_position", std::move(breakdown)},
        {"center_gap", center_gap(rows)},
        {"trials", std::move(rows)}};
}
} // namespace pdfocr::ocr::kg
