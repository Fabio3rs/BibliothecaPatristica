#!/usr/bin/env -S cxx_execute --package=openssl

import std;
import argparse;
import nlohmann_json;
import pdfocr.ocr.kg_store;
import pdfocr.ocr.kg_batch;

namespace {
using Str = std::string;
struct Options {
    static constexpr argparse::info argparse_info{
        .description =
            "Planeja, salva e executa uma matriz de extrações ou revisões KG."};
    argparse::option<Str> plan{.help = "Manifesto JSON da matriz"};
    argparse::option<Str> db{.help = "Banco SQLite de kg-extract"};
    argparse::option<Str> batch{.help = "Nome único do lote"};
    argparse::flag dry_run{
        .help = "Prévia de --plan sem gravar nem enviar (padrão)"};
    argparse::flag enqueue{.help = "Gravar --plan sem enviar"};
    argparse::flag status{.help = "Consultar fila sem enviar"};
    argparse::flag execute{
        .help = "Enviar pendências do lote, possivelmente pagas"};
    argparse::option<int> workers{.value = 1,
                                  .help = "Trabalhadores concorrentes (1–64)"};
    argparse::option<int> limit{
        .value = 0, .help = "Máximo de tarefas nesta chamada, 0 para todas"};
    argparse::flag retry_failed{
        .help = "Recolocar falhas na fila antes de executar"};
    argparse::option<std::int64_t> resume_run{
        .value = 0, .help = "Substituir execução interrompida pelo ID"};
};
} // namespace
int main(int argc, char **argv) try {
    using namespace pdfocr::ocr::kg;
    const auto o = argparse::parse_or_exit<Options>(argc, argv);
    const bool preview = !*o.enqueue && !*o.status && !*o.execute;
    if (int(*o.enqueue) + int(*o.status) + int(*o.execute) + int(*o.dry_run) >
            1 ||
        (preview || *o.enqueue) == o.plan->empty() ||
        (preview ? !o.batch->empty() : (o.db->empty() || o.batch->empty())) ||
        (!*o.execute &&
         (*o.retry_failed || *o.resume_run || *o.limit || *o.workers != 1)) ||
        *o.resume_run < 0 || (*o.retry_failed && *o.resume_run) ||
        *o.limit < 0 || *o.workers < 1 || *o.workers > 64) {
        throw std::invalid_argument("Opções incompatíveis. Consulte --help");
    }
    if (preview) {
        plan_jobs(
            *o.plan,
            [](const nlohmann::json &, const nlohmann::json &job) {
                auto summary = job.at("prompt");
                summary["request_sha256"] = job.at("request_sha256");
                summary["model"] = job.at("request").at("body").at("model");
                summary["url"] = job.at("request").at("url");
                if (job.contains("origin")) {
                    summary["origin"] = job.at("origin");
                }
                std::println("{}", summary.dump());
            },
            *o.db);
        return 0;
    }
    RunStore store(*o.db, !*o.status);
    if (*o.enqueue) {
        store.enqueue(*o.batch, [&](const JobSink &sink) {
            plan_jobs(*o.plan, sink, *o.db);
        });
    }
    if (*o.execute) {
        if (*o.retry_failed || *o.resume_run) {
            store.requeue(*o.batch, *o.resume_run);
        }
        return run_batch(store, *o.batch, *o.workers, *o.limit, std::cout);
    }
    store.jobs(*o.batch, std::cout);
    return 0;
} catch (const std::exception &e) {
    std::println(stderr, "kg-batch: {}", e.what());
    return 2;
}
