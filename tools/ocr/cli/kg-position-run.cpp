#!/usr/bin/env -S cxx_execute --package=openssl --package=tiktokencxx --package=libpcre2-8

import std;
import argparse;
import pdfocr.ocr.kg_contract;
import pdfocr.ocr.kg_single;
import pdfocr.ocr.kg_provider;
import pdfocr.ocr.kg_position_run;

namespace {
using S = std::string;
struct Options {
    static constexpr argparse::info argparse_info{
        .description =
            "Benchmark de recuperação posicional. Offline sem --execute."};
    argparse::positional<S> plan{
        .help = "Plano JSON completo produzido por kg-position.cpp"};
    argparse::option<S> suite{
        .value = "smoke", .help = "smoke (12 casos) ou full (plano completo)"};
    argparse::option<S> service_tier{.help =
                                         "Tier OpenAI opcional: auto, default "
                                         "ou flex em modelos compatíveis"};
    argparse::flag export_batch{
        .help = "Escrever JSONL da Batch API em stdout, sem enviar"};
    argparse::option<S> batch_results{
        .help = "Pontuar JSONL da Batch API sem rede"};
    argparse::option<S> model{.value = "gpt-6.2-sol", .help = "Modelo OpenAI"};
    argparse::option<S> reasoning{.value = "low",
                                  .help = "Esforço de raciocínio"};
    argparse::option<int> max_tokens{.value = 2048,
                                     .help = "Limite de saída por teste"};
    argparse::option<int> timeout{.value = 300,
                                  .help = "Tempo por chamada em segundos"};
    argparse::option<int> limit{
        .value = 0, .help = "Máximo de novas chamadas, 0 para todas"};
    argparse::option<S> db{.help =
                               "Histórico SQLite. Obrigatório com --execute"};
    argparse::option<std::int64_t> resume_run{
        .value = 0, .help = "Substituir run interrompido"};
    argparse::option<S> base_url{.help = "URL compatível incluindo /v1"};
    argparse::option<S> key_env{.help = "Nome da variável da chave"};
    argparse::flag dry_run{
        .help = "Prever consumo e consultar resultados locais (padrão)"};
    argparse::flag execute{.help =
                               "Enviar casos pendentes, possivelmente pagos"};
};
} // namespace
int main(int argc, char **argv) try {
    using namespace pdfocr::ocr::kg;
    auto o = argparse::parse_or_exit<Options>(argc, argv);
    if (*o.dry_run && *o.execute) {
        throw std::invalid_argument("Modos incompatíveis");
    }
    PositionRun options;
    options.provider = {.provider =
                            o.base_url->empty() ? "openai" : "compatible",
                        .model = *o.model,
                        .base_url = *o.base_url,
                        .key_env = *o.key_env,
                        .format = "json",
                        .reasoning = *o.reasoning,
                        .max_tokens = *o.max_tokens,
                        .timeout = *o.timeout};
    options.provider.tier = *o.service_tier;
    options.export_batch = *o.export_batch;
    options.batch_results = *o.batch_results;
    options.database = *o.db;
    options.suite = *o.suite;
    options.execute = *o.execute;
    options.limit = *o.limit;
    options.resume = *o.resume_run;
    auto result = run_position(parse_json(read_kg_input(*o.plan)), options);
    if (options.export_batch) {
        for (const auto &line : result) {
            std::println("{}", line.dump());
        }
        return 0;
    }
    std::println("{}", result.dump());
} catch (const std::exception &e) {
    std::println(stderr, "kg-position-run: {}", e.what());
    return 2;
}
