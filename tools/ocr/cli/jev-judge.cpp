#!/usr/bin/env -S cxx_execute

#if 0
echo "This is a C++ program. Check the shebang." >&2
exit 126
#endif

import std;
import argparse;
import cpprequests;
import sqlite3;
import pdfocr.ocr.cache_digest;
import pdfocr.ocr.jev;
import pdfocr.ocr.jev_judge;
import pdfocr.ocr.jev_judge_store;
import pdfocr.ocr.jev_judge_report;

namespace judge = pdfocr::ocr::judge;
namespace jev = pdfocr::ocr::jev;
using J = nlohmann::json;
using S = std::string;
template <class T> using Opt = argparse::option<std::optional<T>>;
struct Options {
    static constexpr argparse::info argparse_info{
        .description = "Auditoria de transcrições JEV. Escolha --dry-run ou "
                       "--evaluate (pago).",
        .examples = "./tools/ocr/cli/jev-judge.cpp --mode benchmark --limit 10 --dry-run"};
    Opt<S> training_manifest{
        .help =
            "JSONL do export_training.py para score ou benchmark (peso >= 3)"};
    Opt<S> mode{.help = "score, choice ou benchmark"};
    Opt<S> db{.help = "Banco SQLite (ocr.db)"};
    Opt<S> report{.help = "Relatório local pelo run_id"};
    Opt<S> reference{.help = "benchmark: reviewed (padrão) ou consensus"};
    Opt<S> model{.help = "Modelo do juiz (typesafe-ai/jev-1.16.0)"};
    Opt<S> volume{.help = "Restringe o lote ao volume indicado"};
    Opt<int> min_length{.help = "Mínimo em grafemas no benchmark (40)"};
    Opt<int> permutations{
        .help = "Ordens distintas até o número de alternativas (2)"};
    Opt<int> seed{.help = "Semente (42)"};
    Opt<int> jobs{.help = "Threads (4)"};
    Opt<int> max_retries{.help = "Repetições HTTP (2)"};
    Opt<int> limit{.help = "Máximo de linhas"};
    Opt<std::int64_t> line_id{.help = "Linha individual"};
    argparse::flag pending{.help = "Seleciona pendências"};
    argparse::flag dry_run{.help = "Simula sem gravação ou rede"};
    argparse::flag evaluate{.help = "Envia para o gateway e grava (pago)"};
};
int execute(const Options &o) {
    auto path = o.db->value_or("ocr.db");
    auto invalid = []() {
        throw std::invalid_argument("Opções inválidas. Consulte --help.");
    };
    if (*o.report) {
        if (*o.training_manifest || o.evaluate || o.dry_run || *o.mode ||
            o.pending || *o.line_id || *o.limit) {
            invalid();
        }
        judge::Database db(path, false);
        std::cout << judge::report(db, **o.report).dump() << '\n';
        return 0;
    }
    auto mode = o.mode->value_or(""), ref = o.reference->value_or("reviewed"),
         model = o.model->value_or("typesafe-ai/jev-1.16.0");
    bool bench = mode == "benchmark";
    const bool training = o.training_manifest->has_value();
    if (training) {
        if (*o.reference || mode == "choice") {
            invalid();
        }
        ref = "weighted_consensus";
    }
    int limit = o.limit->value_or(1), jobs = o.jobs->value_or(4),
        seed = o.seed->value_or(42), minimum = o.min_length->value_or(40),
        perms = o.permutations->value_or(2),
        retries = o.max_retries->value_or(2);
    if ((!bench && mode != "score" && mode != "choice") ||
        *o.evaluate == *o.dry_run ||
        (!bench && (*o.reference || *o.min_length)) ||
        (!training && ref != "reviewed" && ref != "consensus") || limit < 1 ||
        jobs < 1 || jobs > 128 || minimum < 1 || perms < 1 || perms > 254 ||
        retries < 0 || retries > 10 || model.empty() ||
        (*o.line_id ? **o.line_id <= 0 || *o.limit || o.pending || *o.volume
                    : !*o.limit || (!bench && !o.pending))) {
        invalid();
    }
    if (o.evaluate) {
        auto key = std::getenv("AI_GATEWAY_API_KEY");
        if (!key || !*key) {
            throw std::runtime_error("invalid_key");
        }
    }
    judge::TrainingManifest manifest;
    if (training) {
        std::ifstream input(**o.training_manifest);
        if (!input) {
            throw std::runtime_error("manifest_not_found");
        }
        manifest.read(input, o.volume->value_or(""));
        if (*o.line_id && !manifest.items.contains(**o.line_id)) {
            throw std::invalid_argument("line_not_in_manifest");
        }
    }
    auto entry = [&](std::int64_t id) -> const J * {
        return training ? &manifest.items.at(id) : nullptr;
    };
    judge::Database db(path, *o.evaluate);
    S run = std::format(
        "judge-{}",
        std::chrono::system_clock::now().time_since_epoch().count());
    J versions = {{"judge", judge::version},
                  {"preprocessing", jev::preprocessing_version},
                  {"transport", jev::transport_version},
                  {"model", model}};
    J config = versions;
    config.update(J{{"mode", mode},
                    {"seed", seed},
                    {"reference", bench ? ref : ""},
                    {"min_length", minimum},
                    {"permutations", perms}});
    if (training) {
        config["training_manifest"] = **o.training_manifest;
        config["reference"] = ref;
    }
    if (o.evaluate) {
        db.start(run, config);
        std::cerr << "run_id=" << run << '\n';
    }
    auto ids = [&](bool single) {
        std::vector<std::int64_t> result;
        if (single && *o.line_id) {
            result.push_back(**o.line_id);
            return result;
        }
        if (training) {
            return manifest.ids;
        }
        S sql = "SELECT id FROM lines WHERE ";
        if (bench) {
            sql += ref == "reviewed" ? "status IN ('approved','corrected') AND "
                                       "reviewed_text IS NOT NULL"
                                     : "status='inferred'";
        } else {
            sql += "status IN ('inferred','approved','corrected','pending')";
        }
        if (*o.volume) {
            sql += " AND volume=?1";
        }
        sql += " ORDER BY id";
        auto stmt = *o.volume ? db.query(sql, {**o.volume}) : db.query(sql);
        while (db.row(stmt)) {
            result.push_back(sqlite3_column_int64(stmt, 0));
        }
        return result;
    };
    auto queue = ids(true);
    std::vector<std::pair<std::int64_t, S>> controls;
    if (bench) {
        auto extra = *o.line_id ? ids(false) : std::vector<std::int64_t>{};
        const auto &pool = *o.line_id ? extra : queue;
        for (std::size_t i = 0; i < pool.size() && controls.size() < 2; ++i) {
            auto id = pool[i];
            judge::Sample line{.id = id};
            if (db.load(line, mode, ref, minimum, entry(id)).empty() &&
                std::ranges::none_of(controls, [&](const auto &x) {
                    return judge::comparison_key(x.second) ==
                           judge::comparison_key(line.reference);
                })) {
                controls.emplace_back(id, line.reference);
            }
        }
    }
    jev::RetryPolicy retry(retries);
    std::map<S, int> reasons;
    std::size_t variants = 0;
    int selected = 0, failures = 0, streak = 0;
    std::size_t index = 0, requests = 0, cached = 0;
    std::mutex mutex;
    bool stop = false;
    std::exception_ptr fatal;
    auto next = [&]() -> std::optional<judge::Sample> {
        std::lock_guard lock(mutex);
        while (!stop && index < queue.size() && selected < limit) {
            judge::Sample l{.id = queue[index++]};
            auto reason = db.load(l, mode, ref, minimum, entry(l.id));
            if (!reason.empty()) {
                ++reasons[reason];
                continue;
            }
            S negative;
            std::int64_t donor = 0;
            for (auto &[id, t] : controls) {
                if (id != l.id && judge::comparison_key(t) !=
                                      judge::comparison_key(l.reference)) {
                    negative = t;
                    donor = id;
                    break;
                }
            }
            auto tasks =
                judge::experiments(mode, l.candidates, l.reference, negative,
                                   std::uint64_t(seed) ^ l.id, perms);
            for (auto &t : tasks) {
                if (training) {
                    const auto &row = *entry(l.id);
                    t["consensus_score"] = row.at("consensus_score");
                    t["models"] = row.at("models");
                }
                if (t.at("kind") == "unrelated") {
                    t["donor_id"] = donor;
                }
                // A procedência e a contagem de votos não alteram o pedido
                // enviado.
                S hash =
                    pdfocr::ocr::sha256_hex(J::array({versions, mode, l.source,
                                                      l.digest, t.at("input")})
                                                .dump());
                t["hash"] = hash;
                if (t.at("input").is_string()) {
                    t["text_sha256"] =
                        pdfocr::ocr::sha256_hex(t.at("input").get<S>());
                } else {
                    for (auto item : t.at("input").items()) {
                        t["text_sha256"][item.key()] =
                            pdfocr::ocr::sha256_hex(item.value().get<S>());
                    }
                }
                if (auto hit = db.cached(l, hash)) {
                    ++cached;
                    l.previous.emplace_back(t, *hit);
                    continue;
                }
                l.tasks.push_back(std::move(t));
            }
            if (l.tasks.empty()) {
                ++reasons[tasks.empty() ? "no_tasks" : "cached"];
                continue;
            }

            variants += bench ? 1 : l.candidates.size();
            ++selected;
            requests += l.tasks.size();
            return l;
        }
        return {};
    };
    auto worker = [&]() {
        try {
            while (auto line = next()) {
                auto &l = *line;
                // Preservar a ordem dos controles na retomada parcial.
                if (o.evaluate) {
                    std::lock_guard lock(mutex);
                    for (auto &[old, answer] : l.previous) {
                        db.save(run, l, old, answer, {});
                    }
                }
                for (auto &task : l.tasks) {
                    {
                        std::lock_guard lock(mutex);
                        if (stop) {
                            return;
                        }
                    }
                    J answer;
                    S error;
                    if (o.evaluate) {
                        try {
                            auto request =
                                judge::payload(l.image, task, model).dump();
                            answer =
                                judge::parse(jev::post(request, retry), task);
                            if (answer.contains("model") &&
                                answer.at("model") != model) {
                                answer = nullptr;
                                throw std::runtime_error("unexpected_model");
                            }
                        } catch (const std::runtime_error &e) {
                            error = e.what();
                        }
                    }
                    std::lock_guard lock(mutex);
                    J out = {{"line_id", l.id},
                             {"task", task},
                             {"origin", l.origin}};
                    if (o.evaluate) {
                        db.save(run, l, task, answer, error);
                        out["run_id"] = run;
                        if (error.empty()) {
                            streak = 0;
                            out["result"] = answer;
                        } else {
                            out["error"] = error;
                            ++failures;
                            ++streak;
                            if (jev::stop_batch(error, streak, jobs)) {
                                stop = true;
                                std::cerr << "Lote interrompido por " << error
                                          << '\n';
                            }
                        }
                    } else {
                        out["dry_run"] = true;
                    }
                    std::cout << out.dump() << std::endl;
                }
            }
        } catch (...) {
            std::lock_guard lock(mutex);
            stop = true;
            if (!fatal) {
                fatal = std::current_exception();
            }
        }
    };
    jev::run_workers(o.dry_run ? 1 : jobs, limit, worker);
    if (fatal) {
        std::rethrow_exception(fatal);
    }
    J summary = {{"lines", selected},
                 {"candidates", variants},
                 {"requests_planned", requests},
                 {"cached", cached},
                 {"excluded", reasons},
                 {"errors", failures}};
    std::cerr << summary.dump() << '\n';
    return failures ? 1 : 0;
}
int main(int argc, char **argv) {
    auto o = argparse::parse_or_exit<Options>(argc, argv);
    try {
        return execute(o);
    } catch (const std::invalid_argument &e) {
        std::cerr << e.what() << '\n';
        return 2;
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
