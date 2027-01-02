#!/usr/bin/env -S cxx_execute --package=openssl

import std;
import argparse;
import nlohmann_json;
import pdfocr.ocr.kg_store;
import pdfocr.ocr.kg_evaluation;

namespace {
struct Options {
    static constexpr argparse::info argparse_info{
        .description = "Compara extrações ou pareceres de um lote KG em modo "
                       "somente leitura."};
    argparse::positional<std::string> database{.help =
                                                   "Banco SQLite de kg-batch"};
    argparse::option<std::string> batch{.help = "Nome do lote"};
    argparse::option<std::string> reference{
        .help = "Rótulos de referência por página em JSONL"};
};
} // namespace
int main(int argc, char **argv) try {
    const auto o = argparse::parse_or_exit<Options>(argc, argv);
    if (o.batch->empty()) {
        throw std::invalid_argument("Informe --batch");
    }
    pdfocr::ocr::kg::Evaluation evaluation;
    if (!o.reference->empty()) {
        std::ifstream in(*o.reference);
        evaluation.load_reference(in);
    }
    pdfocr::ocr::kg::RunStore store(*o.database, false);
    store.evaluation_rows(
        *o.batch, [&](const nlohmann::json &row) { evaluation.add(row); });
    evaluation.write(std::cout, *o.batch);
    return 0;
} catch (const std::exception &e) {
    std::println(stderr, "kg-evaluate: {}", e.what());
    return 2;
}
