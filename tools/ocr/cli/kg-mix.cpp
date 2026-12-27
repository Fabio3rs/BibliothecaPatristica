#!/usr/bin/env -S cxx_execute --package=openssl --package=tiktokencxx --package=libpcre2-8

import std;
import argparse;
import nlohmann_json;
import pdfocr.ocr.kg_contract;
import pdfocr.ocr.kg_single;
import pdfocr.ocr.kg_summaries;
import pdfocr.ocr.kg_volume;
import pdfocr.ocr.kg_mix;

namespace {
namespace planning = pdfocr::ocr::kg::planning;
using S = std::string;
struct Options {
    static constexpr argparse::info argparse_info{
        .description = "Comparar estratégias de KG offline. Sem inferência."};
    argparse::positional<S> report{.help = "Relatório kg-boundaries-v2"};
    argparse::option<S> work{.help = "work_key"};
    argparse::option<S> hints{.help = "Pistas literais opcionais por seção"};
    argparse::option<S> index{.value = "data/patristic_indices.db",
                              .help = "Índice bibliográfico"};
    argparse::option<S> corpus{.value = "teste", .help = "Raiz do OCR"};
    argparse::option<int> context{.value = planning::context_tokens,
                                  .help = "Janela de contexto"};
    argparse::option<int> max_tokens{.value = planning::output_tokens,
                                     .help = "Reserva de saída"};
    argparse::option<int> reserve{
        .value = 4096, .help = "Margem para envelope e schema externo"};
    argparse::option<int> small_tokens{
        .value = 3000, .help = "Tamanho máximo de uma seção pequena"};
    argparse::option<int> group_tokens{
        .value = 8000,
        .help = "Soma máxima dos blocos em grupos de seções pequenas"};
    argparse::flag dry_run{.help = "Modo local (único)"};
};
} // namespace
int main(int argc, char **argv) try {
    using namespace pdfocr::ocr::kg;
    using J = nlohmann::json;
    auto o = argparse::parse_or_exit<Options>(argc, argv);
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
    summaries::Reader db(*o.index);
    auto catalog = db.rows(
        "SELECT "
        "json_object('volume',volume_id,'work_key',work_key,'title',title_raw,'"
        "author',author_raw) FROM works WHERE volume_id=? AND work_key=?",
        {volume, *o.work});
    if (catalog.size() != 1) {
        throw std::invalid_argument("Obra ausente no índice");
    }
    J hints = {{"work_key", *o.work}, {"sections", J::object()}};
    if (!o.hints->empty()) {
        hints = parse_json(read_kg_input(*o.hints));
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
    auto out = plan_mixes(
        manifest,
        [&](std::size_t page) {
            return read_kg_input(files.at(page).string());
        },
        catalog.front(), hints, *o.context, *o.max_tokens, *o.reserve,
        *o.small_tokens, *o.group_tokens);
    std::println("{}", out.dump());
} catch (const std::exception &e) {
    std::println(stderr, "kg-mix: {}", e.what());
    return 2;
}
