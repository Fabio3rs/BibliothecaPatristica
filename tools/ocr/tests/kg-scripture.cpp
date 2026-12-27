#!/usr/bin/env -S cxx_execute --package=openssl

import std;
import nlohmann_json;
import pdfocr.ocr.kg_scripture;
import pdfocr.ocr.kg_contract;

namespace {
using J = nlohmann::json;
using namespace pdfocr::ocr::kg;
void check(bool ok, const std::string &reason) {
    if (!ok) {
        throw std::runtime_error(reason);
    }
}
} // namespace

int main() try {
    auto input = parse_json(R"json({
        "blocks":[{"id":"PG001:p1:b1@263","text":"α. pax (Joan. x, 30). (Esai. I, 2) (Esai. lxvi, 1) (Esai. LXVII, 2) (Esai. IIII, 2) (num. 6)"},
                  {"id":"PG001:p1:b2@0","text":"alia"}],
        "reference_candidates":[{"id":"R1","locator":"PG001:p1:b1@263","raw":"Joan. x, 30"}],
        "concepts":[],"arguments":[],"unresolved_evidence_ids":["E3"],
        "evidence":[{"id":"E1","locator":"PG001:p1:b1@263","quote":"pax"},
                    {"id":"E2","locator":"PG001:p1:b2@0","quote":"alia"}]
    })json");
    const auto original = parse_json(R"json({
        "entities":[],"issues":[],"extra_evidence":[],
        "entries":[{"argument_id":"A1","attribution_evidence_ids":[],"references":[
            {"reference_id":"R1","usage":"cites","evidence_ids":["E1"]}]},
            {"argument_id":"A2","attribution_evidence_ids":[],"references":[
            {"reference_id":"R1","usage":"alludes","evidence_ids":["E2"]}]}]
    })json");
    auto copy = original;
    const auto report = scripture::reconcile(input, copy);
    check(report.at("markers")[0].at("span").at("start_byte") == 272 &&
              report.at("recovered_uses") == 2 &&
              copy.at("extra_evidence").size() == 1 &&
              report.at("uses")[0].at("same_span") == true &&
              report.at("uses")[1].at("same_span") == false &&
              report.at("uses")[0].at("usage_evidence_ids") == J::array({"E1"}),
          "recovery");
    check(report.at("additional_candidates").size() == 2 &&
              report.at("additional_candidates")[1].at("chapter") == 66,
          "alias");
    copy = original;
    copy["entries"][0]["references"][0]["evidence_ids"] = J::array({"E3"});
    check(scripture::reconcile(input, copy).at("uses")[0].at("status") ==
              "unresolved",
          "missing id");
    copy = original;
    input["evidence"][0]["quote"] = "pax (Joan. x, 30)";
    check(scripture::reconcile(input, copy).at("uses")[0].at("status") ==
              "supplied",
          "already cited");
    input["blocks"][0]["text"] = "Joan. x, 30 et Joan. x, 30";
    copy = original;
    check(scripture::reconcile(input, copy).at("recovered_uses") == 0 &&
              copy == original,
          "duplicate marker");
    std::println("kg-scripture OK");
} catch (const std::exception &e) {
    std::println(stderr, "kg-scripture test: {}", e.what());
    return 1;
}
