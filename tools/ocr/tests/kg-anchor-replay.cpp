#!/usr/bin/env -S cxx_execute --package=openssl

import std;
import nlohmann_json;
import pdfocr.ocr.cache_digest;
import pdfocr.ocr.kg_anchors;
import pdfocr.ocr.kg_anchor_review;
import pdfocr.ocr.kg_contract;
import pdfocr.ocr.kg_single;

namespace {
using namespace pdfocr::ocr::kg;
using J = nlohmann::json;
void require(bool condition, const std::string &why) {
    if (!condition) {
        throw std::invalid_argument(why);
    }
}
void regression() {
    const auto match = [](const std::string &text, const std::string &query) {
        return anchors::anchor_candidate("T1", "PG001:p1:b1@263", text, query);
    };
    const std::string original = "in\n    Alexandria in (j) Ariana ecclesia";
    const std::string quote = "in Alexandria in (j) Ariana ecclesia";
    auto hit = match(original, quote);
    require(hit.at("accepted") == true && hit.at("method") == "whitespace" &&
                hit.at("candidates")[0].at("segments")[0].at("matched_quote") ==
                    original,
            "whitespace");
    require(match(original + " " + original, quote).at("method") == "ambiguous",
            "ambiguity");
    require(match("α\n\tβ", "α β").at("accepted") == true, "unicode");
    require(match("Pax fide", "pax fide").at("accepted") == false, "case");
    require(match("pax fide", "paxfide").at("accepted") == false,
            "word boundary");
    require(match("pax fide", "pax fida").at("method") == "not_found", "short");
    hit = match(original, "in Alexandria in (j) AriXna ecclesia");
    require(hit.at("accepted") == false && hit.at("method") == "fuzzy" &&
                hit.at("candidates")[0].at("segments")[0].at("distance") == 1,
            "Levenshtein");
}
} // namespace
int main(int argc, char **argv) try {
    regression();
    if (argc == 1) {
        std::println("kg-anchor-replay OK");
        return 0;
    }
    require(argc == 3, "Uso: kg-anchor-replay.cpp [indice.json ancoras.json]");
    const anchors::Experiment exp(parse_json(read_kg_input(argv[1])));
    auto record = parse_json(read_kg_input(argv[2]));
    const auto &request = record.at("request");
    const auto user = parse_json(request.at("body")
                                     .at("messages")
                                     .at(1)
                                     .at("content")
                                     .get<std::string>());
    require(record.at("request_sha256") ==
                    pdfocr::ocr::sha256_hex(request.dump()) &&
                user.at("source_sha256") == exp.hash &&
                user.at("targets") == exp.targets &&
                user.at("blocks") == exp.input.at("blocks"),
            "Pedido divergente");
    const auto &result = record.at("result");
    const auto raw = parse_json(result.at("raw_response").get<std::string>());
    const auto &choice = raw.at("choices").at(0);
    require(
        choice.at("finish_reason") == "stop" &&
            parse_json(choice.at("message").at("content").get<std::string>()) ==
                result.at("anchors"),
        "Resposta divergente ou incompleta");
    auto report = anchors::review_anchors(exp, result.at("anchors"));
    report["request_sha256"] = record.at("request_sha256");
    std::println("{}", report.dump());
    return report.at("reconciled").at("valid").get<bool>() ? 0 : 1;
} catch (const std::exception &e) {
    std::println(stderr, "kg-anchor-replay: {}", e.what());
    return 2;
}
