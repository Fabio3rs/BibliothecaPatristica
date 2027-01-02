#!/usr/bin/env -S cxx_execute --package=openssl

import std;
import nlohmann_json;
import pdfocr.ocr.kg_contract;
import pdfocr.ocr.kg_provider;
import pdfocr.ocr.kg_spans;
import pdfocr.ocr.kg_work;
import pdfocr.ocr.kg_index;

namespace {
using namespace pdfocr::ocr::kg;
using J = nlohmann::json;
using S = std::string;
void check(bool ok, const S &why) {
    if (!ok) {
        throw std::runtime_error(why);
    }
}
S envelope(const J &answer, const S &reason = "stop") {
    J doc;
    doc["choices"][0]["message"]["content"] = answer.dump();
    doc["choices"][0]["finish_reason"] = reason;
    return doc.dump();
}
template <typename Fn> void reject(Fn fn) {
    try {
        fn();
    } catch (const std::invalid_argument &) {
        return;
    }
    throw std::runtime_error("Entrada inválida aceita");
}
} // namespace

int main() try {
    const S xml = "<pagina><bloco>α. Paulus: pax (Joan. x, "
                  "30).</bloco><bloco>Alius: fides.</bloco></pagina>";
    auto manifest = parse_json(
        R"({"schema_version":"kg-work-manifest-v1","basis":"kg-ocr-model-text-1","volume":"PG001","work_key":"demo","spans":[]})");
    auto blocks = work_blocks(xml);
    for (auto &block : blocks) {
        block["page"] = 1u;
        block["section"] = "s1";
        block.erase("text");
        manifest["spans"].push_back(block);
    }
    const ProviderConfig config{.provider = "openai", .model = "fixture"};
    auto record = prepare_work(
        config, manifest, [&](std::size_t) { return xml; }, "all", false,
        "replay");
    record["run_id"] = 1;
    const auto work = parse_json(R"json({
        "schema_version":"kg-work-v1","concepts":[],"warnings":[],
        "arguments":[
        {"id":"A1","text":"Paz","speaker":"Paulus","stance":"reported","concept_ids":[],"evidence_ids":["E1"]},
        {"id":"A2","text":"Fé","speaker":"Alius","stance":"reported","concept_ids":[],"evidence_ids":["E2"]}],
        "evidence":[
        {"id":"E1","source":"ocr_block","locator":"PG001:p1:b1@0","quote":"pax"},
        {"id":"E2","source":"ocr_block","locator":"PG001:p1:b2@0","quote":"fides"},
        {"id":"E3","source":"ocr_block","locator":"PG001:p1:b2@0","quote":"absens"}]
    })json");
    record["result"] = evaluate_work(record.at("request"), envelope(work));
    auto bounds = parse_json(
        R"({"schema_version":"kg-boundaries-v1","cross_references":{"scripture":[{"locator":"PG001:p1:b1@0","raw":"Joan. x, 30"}]}})");
    bounds["manifest"] = manifest;
    auto prepare = [&](std::vector<S> focus) {
        return prepare_index(config, record, bounds, focus, "dry_run")
            .at("request");
    };
    const auto request = prepare({});
    const auto input =
        parse_json(request.at("body").at("messages")[1].at("content").get<S>());
    check(input.at("evidence").size() == 2 &&
              input.at("unresolved_evidence_ids")[0] == "E3",
          "pendência não excluída");
    check(!input.contains("focus_argument_ids"), "foco padrão");
    const auto answer = parse_json(R"json({
      "schema_version":"kg-work-index-v1",
      "entities":[{"id":"P","label":"Paulo","kind":"PERSON","forms":["Paulus"],"evidence_ids":["X1"]}],
      "issues":[{"id":"Q","label":"Paz","question":"O que é paz?","scope":"Sentido","source_terms":["pax"],"evidence_ids":["E1"]}],
      "entries":[{"argument_id":"A1","issue_ids":["Q"],"holder_ids":["P"],"presenter_id":"P","presentation":"direct","discussed_entity_ids":[],"attribution_evidence_ids":["X1"],"references":[{"reference_id":"R1","usage":"cites","evidence_ids":["X1"]}]},
      {"argument_id":"A2","issue_ids":["Q"],"holder_ids":[],"presenter_id":null,"presentation":"uncertain","discussed_entity_ids":["P"],"attribution_evidence_ids":[],"references":[]}],
      "extra_evidence":[{"id":"X1","locator":"PG001:p1:b1@0","quote":"Paulus: pax (Joan. x, 30)."}],
      "links":[{"source":"A2","target":"A1","predicate":"QUALIFIES","scope":"Hipótese","grounding":"inferred","evidence_ids":["E2","X1"]}],
      "warnings":["Titular de A2 incerto"]
    })json");
    const auto ok = validate_index(request, answer);
    check(ok.at("valid") == true && ok.at("review").size() == 2 &&
              ok.at("extra_evidence_matches")[0]
                      .at("prepared_block")
                      .at("start_byte") == 4,
          ok.dump());
    check(evaluate_index(request, envelope(answer, "length")).at("valid") ==
              false,
          "truncamento");
    auto invalid = [&](const S &path, const J &value) {
        auto bad = answer;
        bad.at(J::json_pointer(path)) = value;
        check(validate_index(request, bad).at("valid") == false, path);
    };
    invalid("/entities/0/id", "E3");
    invalid("/entities/0/kind", "PLACE");
    invalid("/entities/0/forms/0", "Petrus");
    auto mixed = answer;
    mixed["entities"][0]["forms"] = J::array({"fides", "Petrus"});
    mixed["entries"][0]["issue_ids"][0] = "missing";
    mixed["links"][0]["evidence_ids"] = J::array({"E1"});
    const auto report = validate_index(request, mixed);
    const auto &terms = report.at("unsupported_terms");
    check(!report.at("valid").get<bool>() && report.at("errors").size() == 4 &&
              terms.size() == 2 &&
              terms[0].at("candidate_evidence_ids") == J::array({"E2"}) &&
              terms[0].at("candidate_blocks") == J::array({"PG001:p1:b2@0"}) &&
              terms[1].at("candidate_blocks").empty(),
          report.dump());
    invalid("/entries/0/issue_ids/0", "P");
    invalid("/entries/0/references/0/reference_id", "R2");
    invalid("/entries/0/references/0/evidence_ids/0", "E2");
    invalid("/entries/1/argument_id", "A1");
    invalid("/issues/0/evidence_ids/0", "E3");
    invalid("/issues/0/source_terms/0", "Fides");
    invalid("/links/0/predicate", "SIMILAR");
    invalid("/links/0/evidence_ids", J::array({"E1"}));
    invalid("/links/0/source", "A1");
    invalid("/extra_evidence/0/quote", "Paulus: PAX");
    invalid("/warnings", J::array());
    const auto subset = prepare({"A1"});
    check(validate_index(subset, answer).at("valid") == false, "fora do foco");
    auto partial = answer;
    partial["entries"].erase(1);
    partial["links"].clear();
    check(validate_index(subset, partial).at("valid") == true &&
              validate_index(request, partial).at("valid") == false,
          "cobertura");
    reject([&] { prepare({"A1", "A1"}); });
    reject([&] { prepare({"A3"}); });
    bounds["manifest"]["volume"] = "PL010";
    reject([&] { prepare({}); });
    std::println("kg-index OK");
} catch (const std::exception &e) {
    std::println(stderr, "kg-index test: {}", e.what());
    return 1;
}
