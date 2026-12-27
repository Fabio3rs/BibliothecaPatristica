#!/usr/bin/env -S cxx_execute --package=openssl --package=tiktokencxx --package=libpcre2-8

import std;
import argparse;
import pdfocr.ocr.kg_summaries;
import pdfocr.ocr.kg_volume;
import pdfocr.ocr.kg_boundaries_v2;

namespace {
namespace planning = pdfocr::ocr::kg::planning;
using S = std::string;
struct Options {
    static constexpr argparse::info argparse_info{
        .description =
            "Fronteiras e plano por subdivisão. Offline e somente leitura."};
    argparse::option<S> volume{.help = "Volume físico"};
    argparse::option<std::int64_t> run{.value = 0,
                                       .help = "Execução de resumo v2"};
    argparse::option<S> corpus{.value = "teste", .help = "Raiz do OCR"};
    argparse::option<S> index{.value = "data/patristic_indices.db",
                              .help = "Índice bibliográfico"};
    argparse::option<S> summaries{.value = "data/patristica_resumos.db",
                                  .help = "Resumos v2"};
    argparse::option<S> history{.value = "data/ocr_versions.db",
                                .help = "Histórico OCR"};
    argparse::option<S> alphabetical{.value = "data/alphabetical_indices.db",
                                     .help = "Índice alfabético"};
    argparse::flag dry_run{.help = "Inventariar sem inferência (único modo)"};
    argparse::option<int> context{.value = planning::context_tokens,
                                  .help = "Janela total em tokens"};
    argparse::option<int> max_tokens{.value = planning::output_tokens,
                                     .help = "Reserva de saída"};
    argparse::option<int> overhead{
        .value = 4096, .help = "Reserva fixa para instruções e contrato"};
};
} // namespace
int main(int argc, char **argv) try {
    using namespace pdfocr::ocr::kg;
    const auto o = argparse::parse_or_exit<Options>(argc, argv);
    SummarySources sources(*o.index, *o.summaries, *o.history);
    auto report =
        boundaries_v2(sources, *o.index, *o.alphabetical, *o.volume, *o.corpus,
                      *o.run, *o.context, *o.max_tokens, *o.overhead);
    std::println("{}", report.dump());
    return 0;
} catch (const std::exception &e) {
    std::println(stderr, "kg-boundaries-v2: {}", e.what());
    return 2;
}
