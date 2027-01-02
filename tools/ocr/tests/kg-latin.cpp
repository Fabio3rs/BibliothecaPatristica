#!/usr/bin/env -S cxx_execute --package=openssl

import std;
import nlohmann_json;
import pdfocr.ocr.kg_latin;

int main() try {
    using J = nlohmann::json;
    J missing = J::array();
    auto add = [&](std::string term, std::string quote) {
        missing.push_back({{"path", std::to_string(missing.size())},
                           {"term", term},
                           {"locator", "PL010:p311:b6"},
                           {"start_byte", 263},
                           {"quote", quote}});
    };
    add("rex", "α. regis et regem");
    add("rex", "fidem");
    add("rex regis", "regem");
    add("λόγος", "λογου");
    add("rex", "αregis");
    const auto empty = pdfocr::ocr::kg::latin::analyze(J::array());
    if (empty.at("review_required") != false || empty.at("unique_words") != 0) {
        throw std::runtime_error("Lote vazio");
    }
    auto report = pdfocr::ocr::kg::latin::analyze(missing);
    const auto &c = report.at("candidates");
    if (c.size() != 2 || c[0].at("surface") != "regis" ||
        c[0].at("start_byte") != 267 || c[0].at("end_byte") != 272 ||
        c[0].at("shared_lexemes")[0].at("dictionary_form") != "rex, regis" ||
        c[0].at("alternative_lexemes").empty() ||
        c[1].at("surface") != "regem" || report.at("skipped").size() != 3 ||
        report.at("unmatched").size() != 1 || report.at("unique_words") != 5) {
        throw std::runtime_error(report.dump());
    }
    std::println("kg-latin OK");
} catch (const std::exception &e) {
    std::println(stderr, "kg-latin test: {}", e.what());
    return 1;
}
