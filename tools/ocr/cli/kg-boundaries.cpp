#!/usr/bin/env -S cxx_execute --package=openssl

import std;
import argparse;
import pdfocr.ocr.kg_summaries;
import pdfocr.ocr.kg_boundaries;

namespace {
using S = std::string;
struct Options {
    static constexpr argparse::info argparse_info{
        .description =
            "Fronteiras candidatas por obra. Offline e somente leitura."};
    argparse::option<S> volume{.help = "Volume físico"};
    argparse::option<S> work{.help = "work_key do índice"};
    argparse::option<std::int64_t> run{.value = 0,
                                       .help = "Execução de resumo v2"};
    argparse::option<S> corpus{.value = "teste", .help = "Raiz do OCR"};
    argparse::option<S> index{.value = "data/patristic_indices.db",
                              .help = "Índice bibliográfico"};
    argparse::option<S> summaries{.value = "data/patristica_resumos.db",
                                  .help = "Resumos v2"};
    argparse::option<S> history{.value = "data/ocr_versions.db",
                                .help = "Histórico OCR"};
    argparse::flag cross_check{.help = "Consultar índice alfabético e Bíblia"};
    argparse::option<S> alphabetical{.value = "data/alphabetical_indices.db",
                                     .help = "Índice alfabético"};
    argparse::option<S> bible{.value = "data/canonical_bibles.db",
                              .help = "Banco de versículos"};
    argparse::option<S> version{.value = "VulgClementine",
                                .help = "Versão bíblica"};
};
} // namespace
int main(int argc, char **argv) try {
    using namespace pdfocr::ocr::kg;
    const auto o = argparse::parse_or_exit<Options>(argc, argv);
    SummarySources sources(*o.index, *o.summaries, *o.history);
    std::optional<ReferenceSources> refs;
    if (*o.cross_check) {
        refs.emplace(*o.alphabetical, *o.bible);
    }
    auto report = boundary_report(sources, *o.volume, *o.work, *o.corpus,
                                  *o.run, refs ? &*refs : nullptr, *o.version);
    std::println("{}", report.dump());
    return report.at("manifest").is_null() ? 1 : 0;
} catch (const std::exception &e) {
    std::println(stderr, "kg-boundaries: {}", e.what());
    return 2;
}
