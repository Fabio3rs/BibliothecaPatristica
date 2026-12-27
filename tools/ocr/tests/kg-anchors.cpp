#!/usr/bin/env -S cxx_execute --package=openssl

import std;
import nlohmann_json;
import pdfocr.ocr.cache_digest;
import pdfocr.ocr.kg_contract;
import pdfocr.ocr.kg_anchors;

int main() try {
    using namespace pdfocr::ocr::kg;
    using anchors::J;
    auto check = [](bool ok, const std::string &label) {
        if (!ok) {
            throw std::runtime_error(label);
        }
    };
    auto input = parse_json(R"({
      "blocks":[{"id":"PG001:p3:b4@263","text":"α pax pax fide"},
                {"id":"PG001:p3:b5@0","text":"pax fide"},
                {"id":"PG001:p4:b1@0","text":"β"}],
      "arguments":[{"id":"A","text":"Paz","evidence_ids":["E1"]},{"id":"B","text":"Outro","evidence_ids":["E2"]}],
      "evidence":[{"id":"E1","locator":"PG001:p3:b4@263","quote":"pax fide"},
                  {"id":"E2","locator":"PG001:p4:b1@0","quote":"β"}]})");
    auto index = parse_json(R"({
      "schema_version":"kg-work-index-v1",
      "entities":[{"id":"P","label":"Termos","forms":["pax","bellum"],"evidence_ids":["E1"]}],
      "issues":[], "extra_evidence":[],
      "links":[{"source":"A","target":"B","predicate":"SUPPORTS","scope":"Exemplo"}]})");
    J record, raw;
    raw["choices"][0]["message"]["content"] = index.dump();
    record["request"]["body"]["messages"][1]["content"] = input.dump();
    record["request_sha256"] =
        pdfocr::ocr::sha256_hex(record.at("request").dump());
    record["prompt"] = {{"kind", "kg-work-index-v1"}, {"work_key", "demo"}};
    record["result"] = {{"index", index},
                        {"validation", {{"schema_valid", true}}},
                        {"finish_reason", "stop"},
                        {"raw_response", raw.dump()}};
    const anchors::Experiment exp(record);
    const auto sample = exp.simulate();
    auto report = exp.validate(sample);
    check(report.at("valid") == true && report.at("located") == 3 &&
              report.at("review").size() == 1,
          report.dump());
    check(report.at("matches")[0].at("start_byte") == 270 &&
              report.at("matches")[0].at("end_byte") == 278,
          "offset");
    const auto rows = exp.benchmark().at("windows_by_length");
    check(rows[1].at("unique_span") == 1 && rows[1].at("unique_page") == 0,
          "escala");
    check(exp.validate(sample, true).at("valid") == false, "truncated");
    for (const auto &text : {"pax", "Pax", "fide", ""}) {
        auto bad = sample;
        bad["anchors"][0]["text"] = text;
        check(exp.validate(bad).at("valid") == false, text);
    }
    auto bad = sample;
    bad["anchors"].erase(0);
    check(exp.validate(bad).at("valid") == false, "missing");
    bad = sample;
    bad["unresolved"].push_back("T1");
    check(exp.validate(bad).at("valid") == false, "duplicate");
    bad = sample;
    bad["anchors"][0]["locator"] = "PG001:p3:b5@0";
    check(exp.validate(bad).at("review").size() == 2, "outside support");
    check(anchors::Block("PG001:p1:b1@0", "α\u0301").find("α").empty(),
          "grapheme");
    std::println("kg-anchors OK");
} catch (const std::exception &e) {
    std::println(stderr, "kg-anchors test: {}", e.what());
    return 1;
}
