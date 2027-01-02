#!/usr/bin/env -S cxx_execute --package=openssl --package=tiktokencxx --package=libpcre2-8

import std;
import argparse;
import nlohmann_json;
import pdfocr.ocr.kg_token_census;
namespace {
using S = std::string;
struct Options {
    static constexpr argparse::info argparse_info{
        .description = "Censo offline do OCR com cache SQLite por volume."};
    argparse::option<S> db{.help = "Banco dedicado ao censo"};
    argparse::option<S> volume{.help = "Volume físico"};
    argparse::flag all{.help = "Percorrer todos os volumes PG, PL e PO"};
    argparse::option<S> corpus{.value = "teste", .help = "Raiz do OCR"};
    argparse::option<S> index{.value = "data/patristic_indices.db",
                              .help = "Índice bibliográfico SQLite"};
    argparse::flag no_index{.help = "Contar apenas o OCR físico"};
    argparse::option<S> boundaries{
        .help = "Relatório kg-boundaries-v2 ou diretório com VOLUME.json"};
};
} // namespace
int main(int argc, char **argv) try {
    auto o = argparse::parse_or_exit<Options>(argc, argv);
    auto report =
        pdfocr::ocr::kg::token_census({.corpus = *o.corpus,
                                       .database = *o.db,
                                       .volume = *o.volume,
                                       .index = *o.no_index ? S{} : *o.index,
                                       .boundaries = *o.boundaries,
                                       .all = *o.all});
    std::println("{}", report.dump());
} catch (const std::exception &e) {
    std::println(stderr, "kg-token-census: {}", e.what());
    return 2;
}
