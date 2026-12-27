#!/usr/bin/env -S cxx_execute --package=openssl

import std;
import nlohmann_json;
import pdfocr.ocr.kg_search;

namespace {
using J = nlohmann::json;
void check(bool ok) {
    if (!ok) {
        throw std::runtime_error("Falha no teste kg-search");
    }
}
} // namespace
int main() try {
    using namespace pdfocr::ocr::kg;
    auto input = J::parse(
        R"json({"blocks":[{"id":"b","text":"λόγος (Joan. x, 30)"}],"evidence":[{"id":"E","locator":"b","quote":"λόγος"}],"concepts":[{"id":"C","label":"Fé","meaning":"Sentido","evidence_ids":["E"]},{"id":"D","label":"Outro","meaning":"Outro","evidence_ids":[]}],"arguments":[{"id":"A","text":"Texto","concept_ids":["C"],"evidence_ids":["E"]}]})json");
    const auto plan = J::parse(
        R"({"questions":{"C":"O quê?","D":"Quem?"},"queries":[["João 10,30","C"],["João 30,10","D"],["ΛΌΓΟΣ","C"]]})");
    const auto report = J::parse(
        R"({"cross_references":{"scripture":[{"occurrence":{"ref_norm":"São João 10,30"},"locator":"b","raw":"Joan. x, 30"}]}})");
    const SearchTrial trial(input, plan, report);
    auto vectors = J::parse(
        R"({"embeddings":[[1,0],[1,0],[0,1],[0,1],[1,0],[0,1],[0,1],[0,1]]})");
    const auto rows = trial.evaluate(vectors).at("queries");
    check(rows[0]["concept"]["rank"] == 2 && rows[0]["hybrid"]["rank"] == 1);
    check(rows[0]["references"][0]["gap_bytes"] == 2 &&
          rows[1]["references"].empty());
    check(rows[2]["lexical"].size() == 2 && rows[2]["hybrid"]["rank"] == 1);
    for (const auto &bad : {J::array({0, 0}), J::array({1})}) {
        vectors["embeddings"][0] = bad;
        bool rejected = false;
        try {
            trial.evaluate(vectors);
        } catch (const std::invalid_argument &) {
            rejected = true;
        }
        check(rejected);
    }
    std::println("kg-search OK");
} catch (const std::exception &e) {
    std::println(stderr, "{}", e.what());
    return 1;
}
