#!/usr/bin/env -S cxx_execute --package=openssl --package=tiktokencxx --package=libpcre2-8 --package=gradus

import std;
import nlohmann_json;
import pdfocr.ocr.kg_contract;
import pdfocr.ocr.kg_single;
import pdfocr.ocr.kg_relation_discovery;

int main(int argc, char **argv) try {
    using namespace pdfocr::ocr::kg;
    if (argc < 3) {
        throw std::invalid_argument(
            "Uso: kg-relation-merge.cpp E2.json descoberta.json [expansões...] "
            "[juiz.json]");
    }
    auto reports = nlohmann::json::array();
    for (int i = 2; i < argc; ++i) {
        reports.push_back(parse_json(read_kg_input(argv[i])));
    }
    std::println(
        "{}",
        discovery::merge(parse_json(read_kg_input(argv[1])), reports).dump());
    return 0;
} catch (const std::exception &e) {
    std::println(stderr, "kg-relation-merge: {}", e.what());
    return 2;
}
