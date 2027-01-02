#!/usr/bin/env -S cxx_execute --package=openssl
import std;
import nlohmann_json;
import pdfocr.ocr.kg_single;
import pdfocr.ocr.kg_contract;
import pdfocr.ocr.kg_scope_metrics;
int main(int argc, char **argv) try {
    using namespace pdfocr::ocr::kg;
    if (argc != 2) {
        throw std::invalid_argument("Uso: kg-scope-compare.cpp relatório.json");
    }
    std::println("{}",
                 compare_scope(parse_json(read_kg_input(argv[1]))).dump());
} catch (const std::exception &e) {
    std::println(stderr, "kg-scope-compare: {}", e.what());
    return 2;
}
