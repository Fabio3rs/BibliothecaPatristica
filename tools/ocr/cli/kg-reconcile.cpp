#!/usr/bin/env -S cxx_execute --package=openssl

import std;
import argparse;
import pdfocr.ocr.kg_store;
import pdfocr.ocr.kg_reconcile;

namespace {
struct Options {
    static constexpr argparse::info argparse_info{
        .description = "Reconciliar evidências de uma obra usando o OCR da "
                       "requisição salva. Somente leitura, sem rede."};
    argparse::positional<std::string> database{.help = "Banco de kg-work"};
    argparse::option<std::int64_t> run{.value = 0, .help = "ID da execução"};
};
} // namespace

int main(int argc, char **argv) try {
    using namespace pdfocr::ocr::kg;
    const auto o = argparse::parse_or_exit<Options>(argc, argv);
    if (*o.run <= 0) {
        throw std::invalid_argument("Informe --run ID positivo");
    }
    RunStore store(*o.database, false);
    const auto report = reconcile_work(store.record(*o.run));
    std::println("{}", report.dump());
    return report.at("validation").at("valid").get<bool>() ? 0 : 1;
} catch (const std::exception &e) {
    std::println(stderr, "kg-reconcile: {}", e.what());
    return 2;
}
