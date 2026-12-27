#!/usr/bin/env -S cxx_execute --package=openssl --package=tiktokencxx --package=libpcre2-8

import std;
import argparse;
import nlohmann_json;
import pdfocr.ocr.kg_contract;
import pdfocr.ocr.kg_single;
import pdfocr.ocr.kg_provider;
import pdfocr.ocr.kg_expansion;
import pdfocr.ocr.kg_scope;
namespace {
using S = std::string;
struct Options {
    static constexpr argparse::info argparse_info{
        .description = "Comparar extrações por escopo. Offline sem --execute."};
    argparse::positional<S> report{.help = "Relatório kg-boundaries-v2"};
    argparse::option<S> work{.value = "PL010_fragmenta_historica",
                             .help = "work_key"};
    argparse::option<S> corpus{.value = "teste", .help = "Raiz do OCR"};
    argparse::option<int> local_tokens{
        .value = 0, .help = "Adicionar D1-D4 com este orçamento por lado"};
    argparse::option<int> start_span{.value = 0,
                                     .help = "Índice inicial a partir de zero"};
    argparse::option<S> model{.value = "gpt-6.2-sol", .help = "Modelo OpenAI"};
    argparse::option<S> reasoning{.value = "low",
                                  .help = "Esforço de raciocínio"};
    argparse::option<int> max_tokens{.value = 128000,
                                     .help = "Limite de saída por teste"};
    argparse::option<int> timeout{.value = 900,
                                  .help = "Tempo por chamada em segundos"};
    argparse::option<int> limit{
        .value = 0, .help = "Máximo de novas chamadas, 0 para todas"};
    argparse::option<S> db{.help =
                               "Histórico SQLite. Obrigatório com --execute"};
    argparse::option<std::int64_t> resume_run{
        .value = 0, .help = "Reenviar somente o run interrompido"};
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
    using J = nlohmann::json;
    ExpansionRun options;
    options.provider = {.provider =
                            o.base_url->empty() ? "openai" : "compatible",
                        .model = *o.model,
                        .base_url = *o.base_url,
                        .key_env = *o.key_env,
                        .format = "schema",
                        .reasoning = *o.reasoning,
                        .max_tokens = *o.max_tokens,
                        .timeout = *o.timeout};
    options.database = *o.db;
    options.execute = *o.execute;
    options.limit = *o.limit;
    options.resume = *o.resume_run;
    options.start_span = *o.start_span;
    auto report = parse_json(read_kg_input(*o.report));
    const auto &rows = report.at("works");
    auto work = std::ranges::find_if(
        rows, [&](const J &row) { return row.at("work_key") == *o.work; });
    if (report.at("schema_version") != "kg-boundaries-v2" ||
        work == rows.end() || work->at("status") != "candidate" ||
        !work->at("blockers").empty()) {
        throw std::invalid_argument(
            "Informe obra candidata sem bloqueios no relatório v2");
    }
    const auto &manifest = work->at("manifest");
    const auto volume = report.at("volume").get<S>();
    if (!std::regex_match(volume, std::regex("[A-Za-z]+[0-9]+(\\.[0-9]+)?")) ||
        manifest.at("work_key") != *o.work || manifest.at("volume") != volume) {
        throw std::invalid_argument("Manifesto incompatível");
    }
    std::map<std::size_t, std::filesystem::path> files;
    const std::regex pattern(R"(^.*-([0-9]+)\.txt$)");
    for (const auto &entry : std::filesystem::directory_iterator(
             std::filesystem::path(*o.corpus) / volume / "text")) {
        auto name = entry.path().filename().string();
        std::smatch match;
        if (std::regex_match(name, match, pattern) &&
            !files.emplace(std::stoull(match[1]), entry.path()).second) {
            throw std::invalid_argument("Página duplicada");
        }
    }
    auto out = run_scope(
        manifest,
        [&](std::size_t page) {
            return read_kg_input(files.at(page).string());
        },
        options, *o.local_tokens);
    std::println("{}", out.dump());
} catch (const std::exception &e) {
    std::println(stderr, "kg-scope: {}", e.what());
    return 2;
}
