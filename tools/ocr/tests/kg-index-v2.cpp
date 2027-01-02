#!/usr/bin/env -S cxx_execute --package=openssl

import std;
import nlohmann_json;
import pdfocr.ocr.kg_contract;
import pdfocr.ocr.kg_provider;
import pdfocr.ocr.kg_spans;
import pdfocr.ocr.kg_work;
import pdfocr.ocr.kg_index_v2;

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
                  "30).</bloco><bloco>Alius: fides. Paulus.</bloco></pagina>";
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
        return index_v2::prepare(config, record, bounds, focus, "dry_run")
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
      "schema_version":"kg-work-index-v2",
      "entities":[{"id":"P","label":"Paulo","kind":"PERSON","forms":[{"term":"Paulus","locator":"PG001:p1:b1@0","text":"Paulus: pax"}]}],
      "issues":[{"id":"Q","label":"Paz","question":"O que é paz?","scope":"Sentido","source_terms":[{"term":"pax","locator":"PG001:p1:b1@0","text":"pax"}]}],
      "entries":[{"argument_id":"A1","issue_ids":["Q"],"holder_ids":["P"],"presenter_id":"P","presentation":"direct","discussed_entity_ids":[],"attribution_evidence_ids":["X1"],"references":[{"reference_id":"R1","usage":"cites","evidence_ids":["X1"]}]},
      {"argument_id":"A2","issue_ids":["Q"],"holder_ids":[],"presenter_id":null,"presentation":"uncertain","discussed_entity_ids":["P"],"attribution_evidence_ids":[],"references":[]}],
      "extra_evidence":[{"id":"X1","locator":"PG001:p1:b1@0","quote":"Paulus: pax (Joan. x, 30)."}],
      "links":[{"source":"A2","target":"A1","predicate":"QUALIFIES","scope":"Hipótese","grounding":"inferred","source_anchor":{"locator":"PG001:p1:b2@0","text":"fides"},"target_anchor":{"locator":"PG001:p1:b1@0","text":"pax"}}],
      "warnings":["Titular de A2 incerto"]
    })json");
    auto ok = index_v2::validate(request, answer);
    check(ok.at("valid") == true && ok["anchors"]["literal"] == 4 &&
              ok["anchors"]["matches"][0]["start_byte"] == 4 &&
              ok.at("review").size() == 2,
          ok.dump());
    check(index_v2::evaluate(request, envelope(answer, "length")).at("valid") ==
              false,
          "truncated");
    auto repeated = answer;
    auto &forms = repeated["entities"][0]["forms"];
    const J other = {
        {"term", "Paulus"}, {"locator", "PG001:p1:b2@0"}, {"text", "Paulus."}};
    forms.push_back(other);
    auto distinct = index_v2::validate(request, repeated);
    check(distinct.at("valid") == true && distinct["anchors"]["literal"] == 5,
          distinct.dump());
    forms.push_back(other);
    check(index_v2::validate(request, repeated).at("valid") == false,
          "duplicate anchor");
    auto spaced = answer;
    spaced["entities"][0]["forms"][0]["text"] = "Paulus:\n   pax";
    auto result = index_v2::validate(request, spaced);
    check(result.at("valid") == true && result["anchors"]["whitespace"] == 1,
          result.dump());
    const auto policy = J::object();
    auto refs = answer;
    auto &ref = refs["entries"][0]["references"][0];
    ref["evidence_ids"] = J::array({"E1"});
    auto second = ref;
    second["usage"] = "alludes";
    refs["entries"][0]["references"].push_back(second);
    check(index_v2::validate(request, refs).at("errors").size() == 2,
          "every reference");
    auto fixed = index_v2::validate(request, refs, false, &policy);
    check(fixed.at("valid") == true &&
              fixed["scripture"]["recovered_uses"] == 2,
          "marker recovery");
    auto swapped = answer;
    std::swap(swapped["links"][0]["source_anchor"],
              swapped["links"][0]["target_anchor"]);
    auto sides = index_v2::validate(request, swapped, false, &policy);
    check(sides.at("valid") == false && sides["errors"].size() == 2 &&
              sides["link_support"]["both_supported"] == 0,
          "swapped endpoints");
    auto shared = request;
    auto mixed = input;
    mixed["arguments"][1]["evidence_ids"].push_back("E1");
    shared["body"]["messages"][1]["content"] = mixed.dump();
    auto masking = answer;
    masking["links"][0]["source_anchor"]["text"] = "Paulus.";
    auto direct = index_v2::validate(shared, masking, false, &policy);
    check(direct.at("valid") == false &&
              direct["link_support"]["supported_endpoints"] == 1 &&
              direct["endpoints"][0]["side"] == "source" &&
              direct["endpoints"][0]["overlap"] == false,
          "shared evidence");
    auto relocated = answer;
    auto &mention = relocated["entities"][0]["forms"][0];
    mention["locator"] = "PG001:p1:b2@0";
    check(index_v2::validate(request, relocated).at("valid") == false,
          "strict locator");
    auto recovered = index_v2::validate(request, relocated, false, &policy);
    check(recovered.at("valid") == true &&
              recovered["anchors"]["located"] == 4 &&
              recovered["anchors"]["by_method"]["locator_recovered"] == 1 &&
              recovered["anchors"]["matches"][0]["segments"][0]["start_byte"] ==
                  4,
          recovered.dump());
    check(!index_v2::validate(request, relocated, true, &policy)
               .at("valid")
               .get<bool>(),
          "truncation still invalid");
    mention["locator"] = "PG001:p1:b1@0";
    mention["text"] = "Paulus: pax (Joan. x, 31).";
    auto fuzzy = index_v2::validate(request, relocated, false, &policy);
    check(fuzzy.at("valid") == false && fuzzy["anchors"]["unresolved"] == 1 &&
              fuzzy["anchors"]["review"][0]["method"] == "fuzzy" &&
              fuzzy["anchors"]["review"][0]["position_resolved"] == false,
          fuzzy.dump());
    auto invalid = [&](const S &path, const J &value) {
        auto bad = answer;
        bad.at(J::json_pointer(path)) = value;
        check(index_v2::validate(request, bad).at("valid") == false, path);
    };
    invalid("/schema_version", "kg-work-index-v1");
    invalid("/links/0/source_anchor/text", "Paulus");
    invalid("/links/0/target_anchor/locator", "PG001:p1:b3@0");
    invalid("/entities/0/forms", J::array());
    invalid("/entities/0/forms/0/term", "fides");
    invalid("/issues/0/source_terms/0/text", "Paulus");
    invalid("/entries/0/references/0/reference_id", "R2");
    invalid("/entries/1/argument_id", "A1");
    invalid("/links/0/source", "A1");
    invalid("/warnings", J::array());
    check(!index_v2::validate(prepare({"A1"}), answer).at("valid").get<bool>(),
          "focus");
    reject([&] { prepare({"A3"}); });
    std::println("kg-index-v2 OK");
} catch (const std::exception &e) {
    std::println(stderr, "kg-index-v2 test: {}", e.what());
    return 1;
}
