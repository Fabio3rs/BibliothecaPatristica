#!/usr/bin/env -S cxx_execute --package=openssl

import std;
import argparse;
import nlohmann_json;
import pdfocr.ocr.kg_store;

namespace {
struct Options {
    static constexpr argparse::info argparse_info{
        .description = "Compara execuções por página ou exporta uma resposta."};
    argparse::positional<std::string> database{
        .help = "Banco SQLite de kg-extract"};
    argparse::option<std::string> volume{.help = "Volume do corpus"};
    argparse::option<int> page{.value = -1, .help = "Página a comparar"};
    argparse::option<std::int64_t> id{.value = 0,
                                      .help = "Exportar execução completa"};
};
} // namespace

int main(int argc, char **argv) try {
    const auto o = argparse::parse_or_exit<Options>(argc, argv);
    pdfocr::ocr::kg::RunStore store(*o.database, false);
    if (*o.id > 0 && o.volume->empty() && *o.page == -1) {
        std::println("{}", store.record(*o.id).dump());
    } else if (*o.id == 0 && !o.volume->empty() && *o.page >= 0) {
        store.compare(std::cout, *o.volume, *o.page);
    } else {
        throw std::invalid_argument("Use --volume V --page P ou --id N");
    }
    return 0;
} catch (const std::exception &e) {
    std::println(stderr, "kg-runs: {}", e.what());
    return 2;
}
