export module pdfocr.ocr.kg_batch;
import std;
import nlohmann_json;
import pdfocr.ocr.kg_store;
import pdfocr.ocr.kg_provider;
import pdfocr.ocr.kg_prompts;
import pdfocr.ocr.kg_contract;
import pdfocr.ocr.kg_judge;

namespace pdfocr::ocr::kg {
using Json = nlohmann::json;
using Str = std::string;
namespace {
Json read_file(const std::filesystem::path &path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        throw std::runtime_error("Não foi possível abrir " + path.string());
    }
    return parse_json(Str(std::istreambuf_iterator<char>(in), {}));
}
void fields(const Json &obj, std::initializer_list<std::string_view> allowed) {
    if (!obj.is_object()) {
        throw std::invalid_argument("Objeto JSON esperado");
    }
    for (auto it = obj.begin(); it != obj.end(); ++it) {
        const auto &key = it.key();
        if (std::ranges::find(allowed, key) == allowed.end()) {
            throw std::invalid_argument("Campo desconhecido: " + key);
        }
    }
}
ProviderConfig config_for(const Json &model) {
    fields(model, {"model", "provider", "base_url", "key_env", "format",
                   "reasoning", "tier", "max_tokens", "timeout", "retries"});
    ProviderConfig c;
    c.model = model.at("model").get<Str>();
    c.provider = model.value("provider", c.provider);
    c.base_url = model.value("base_url", c.base_url);
    c.key_env = model.value("key_env", c.key_env);
    c.format = model.value("format", c.format);
    c.reasoning = model.value("reasoning", c.reasoning);
    c.tier = model.value("tier", c.tier);
    auto integer = [&](const char *key, int &dest) {
        if (model.contains(key)) {
            const auto &n = model.at(key);
            if (!n.is_number_integer() || n < 0 ||
                n > std::numeric_limits<int>::max()) {
                throw std::invalid_argument(Str("Inteiro inválido: ") + key);
            }
            dest = n.get<int>();
        }
    };
    integer("max_tokens", c.max_tokens);
    integer("timeout", c.timeout);
    integer("retries", c.retries);
    return c;
}
} // namespace

export void plan_judgments(RunStore &source, const Json &plan,
                           const JobSink &sink) {
    fields(plan, {"source_batch", "judges"});
    const auto batch = plan.at("source_batch").get<Str>();
    const auto &judges = plan.at("judges");
    if (batch.empty() || !judges.is_array() || judges.empty()) {
        throw std::invalid_argument(
            "Informe source_batch e uma lista de revisores em judges");
    }
    std::vector<ProviderConfig> configs;
    for (const auto &model : judges) {
        configs.push_back(config_for(model));
    }
    std::size_t eligible = 0;
    for (const auto &row : source.review_candidates(batch)) {
        if (!row.at("kind").is_null()) {
            throw std::invalid_argument(
                "A origem deve ser um lote de extrações");
        }
        if (row.at("eligible") != 1) {
            std::println(
                stderr,
                "kg-batch: tarefa {} ignorada, sem extração elegível ({})",
                row.at("job_id").dump(), row.at("status").get<Str>());
            continue;
        }
        const auto record = source.record(row.at("run_id").get<std::int64_t>());
        const JudgmentInput input(record);
        Json origin = {{"batch", batch},
                       {"job_id", row.at("job_id")},
                       {"prompt", record.at("prompt")},
                       {"config", row.at("config")},
                       {"provider", record.at("request").at("provider")},
                       {"url", record.at("request").at("url")}};
        std::set<Str> seen;
        for (std::size_t i = 0; i < configs.size(); ++i) {
            auto job = input.prepare(configs[i], "execute");
            if (!seen.insert(job.at("request_sha256").get<Str>()).second) {
                throw std::invalid_argument("Revisor duplicado na matriz");
            }
            // Keep provenance outside the provider request and the single-run
            // cache key.
            job["origin"] = origin;
            sink(judges.at(i), job);
        }
        ++eligible;
    }
    if (!eligible) {
        throw std::invalid_argument(
            "Lote sem extrações elegíveis para revisão");
    }
}

export void plan_jobs(const std::filesystem::path &path, const JobSink &sink,
                      const Str &database = {}) {
    const auto plan = read_file(path);
    if (plan.contains("source_batch") || plan.contains("judges")) {
        if (database.empty()) {
            throw std::invalid_argument(
                "Informe --db para ler o lote de origem");
        }
        RunStore source(database, false);
        plan_judgments(source, plan, sink);
        return;
    }
    fields(plan, {"pages", "models", "arms", "structured"});
    for (const auto *key : {"pages", "models", "arms", "structured"}) {
        const auto &items = plan.at(key);
        if (!items.is_array() || items.empty()) {
            throw std::invalid_argument(Str("Lista vazia ou inválida: ") + key);
        }
    }
    std::set<Str> seen;
    for (const auto &file : plan.at("pages")) {
        auto page = read_file(path.parent_path() / file.get<Str>());
        for (const auto &arm : plan.at("arms")) {
            const auto name = arm.get<Str>();
            if (name.empty()) {
                throw std::invalid_argument("Variante vazia");
            }
            for (const auto &structure : plan.at("structured")) {
                const auto prompt =
                    page_prompt(page, name, structure.get<bool>());
                for (const auto &model : plan.at("models")) {
                    auto out =
                        prepare_run(config_for(model), prompt, "execute");
                    if (!seen.insert(out.at("request_sha256").get<Str>())
                             .second) {
                        throw std::invalid_argument(
                            "Requisição duplicada na matriz");
                    }
                    sink(model, out);
                }
            }
        }
    }
}

export using BatchSender =
    std::function<Json(const ProviderConfig &, const Json &)>;
export int run_batch(RunStore &store, const Str &batch, int workers, int limit,
                     std::ostream &output, const BatchSender &send = {}) {
    if (workers < 1 || workers > 64 || limit < 0) {
        throw std::invalid_argument(
            "Use 1 a 64 trabalhadores e limite não negativo");
    }
    store.require_batch(batch);
    std::mutex gate;
    int claimed = 0, code = 0;
    std::exception_ptr fatal;
    auto work = [&] {
        try {
            while (true) {
                std::optional<Json> job;
                {
                    std::lock_guard lock(gate);
                    if (fatal || (limit && claimed >= limit)) {
                        return;
                    }
                    job = store.claim(batch);
                    if (!job) {
                        return;
                    }
                    ++claimed;
                }
                const auto id = job->at("run_id").get<std::int64_t>();
                const bool cached = job->at("cached").get<bool>();
                Json result;
                std::optional<Str> error;
                if (cached) {
                    result = std::move(job->at("result"));
                } else {
                    const auto start = std::chrono::steady_clock::now();
                    try {
                        const auto config = config_for(job->at("config"));
                        const auto &request = job->at("request");
                        if (send) {
                            result = send(config, request);
                        } else if (job->at("prompt").value("kind", "") ==
                                   "kg-judge-v1") {
                            result =
                                send_chat(config, request, evaluate_judgment);
                        } else {
                            result = send_provider(config, request);
                        }
                        result["elapsed_ms"] =
                            std::chrono::duration_cast<
                                std::chrono::milliseconds>(
                                std::chrono::steady_clock::now() - start)
                                .count();
                    } catch (const std::exception &e) {
                        error = e.what();
                        result = {{"status", "failed"}, {"valid", false}};
                    }
                }
                std::lock_guard lock(gate);
                if (error) {
                    store.fail(id);
                    std::println(stderr, "kg-batch: execução {}: {}", id,
                                 *error);
                    code = 2;
                } else {
                    if (!cached) {
                        store.finish(id, result);
                    }
                    if (!result.at("valid").get<bool>()) {
                        code = std::max(code, 1);
                    }
                }
                Json row = {
                    {"batch", batch},
                    {"job_id", job->at("job_id")},
                    {"run_id", id},
                    {"cached", cached},
                    {"status", result.at("status")},
                    {"model", job->at("request").at("body").at("model")},
                    {"provider", job->at("request").at("provider")},
                    {"prompt", job->at("prompt")}};
                if (job->contains("origin")) {
                    row["origin"] = job->at("origin");
                }
                output << row.dump() << '\n' << std::flush;
            }
        } catch (...) {
            std::lock_guard lock(gate);
            fatal = std::current_exception();
        }
    };
    {
        std::vector<std::jthread> threads;
        for (int i = 0; i < workers; ++i) {
            threads.emplace_back(work);
        }
    }
    if (fatal) {
        std::rethrow_exception(fatal);
    }
    return code;
}
} // namespace pdfocr::ocr::kg
