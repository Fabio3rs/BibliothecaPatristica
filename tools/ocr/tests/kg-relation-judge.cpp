#!/usr/bin/env -S cxx_execute --package=openssl --package=tiktokencxx --package=libpcre2-8

import std;
import nlohmann_json;
import pdfocr.ocr.kg_contract;
import pdfocr.ocr.kg_consolidation;
import pdfocr.ocr.kg_provider;
import pdfocr.ocr.kg_relation_judge;
namespace {
using namespace pdfocr::ocr::kg;
using J = nlohmann::json;
void check(bool ok, const std::string &why) {
    if (!ok) {
        throw std::runtime_error(why);
    }
}
} // namespace
int main() try {
    const ProviderConfig config{.provider = "openai", .model = "offline"};
    const auto unit = parse_json(R"({
        "run":1,"sha256":"test","warnings":[],
        "concepts":{"c":{"id":"c","label":"Reino","meaning":"Duração","salience":"primary","evidence_ids":["e"]}},
        "arguments":{"a":{"id":"a","text":"Sem fim","speaker":"M","stance":"reported","concept_ids":["c"],"evidence_ids":["e"]}},
        "evidence":{"e":{"id":"e","locator":"b1","source":"ocr_block","quote":"ἄπειρον"}}
    })");
    J graph = {{"work", "demo"}, {"units", {{"u", unit}, {"v", unit}}}};
    graph["units"]["v"]["evidence"]["e"]["locator"] = "b2";
    auto answer = parse_json(R"({
        "schema_version":"kg-consolidation-v1","entities":[],
        "concept_groups":[{"id":"g","label":"Reino","definition":"Duração","members":["u:c","v:c"],"links":[]}],
        "issues":[{"id":"q","label":"Fim","question":"Há fim?","scope":"Reino","argument_ids":["u:a","v:a"]}],
        "positions":[
            {"id":"p","argument_id":"u:a","issue_id":"q","holder_id":null,"presenter_id":null,"presentation":"reported","proposition":"Sem fim","evidence_ids":["u:e"]},
            {"id":"r","argument_id":"v:a","issue_id":"q","holder_id":null,"presenter_id":null,"presentation":"reported","proposition":"Sem fim","evidence_ids":["v:e"]}],
        "relations":[{"id":"l","predicate":"SUPPORTS","scope":"Fim","source":"r","target":"p","issue_id":"q","justification":"BLIND_SENTINEL","basis":"inferred","source_evidence_ids":["v:e"],"target_evidence_ids":["u:e"]}],
        "warnings":[]
    })");
    auto record = consolidation::prepare(config, graph, false, "execute");
    record["result"] = {{"finish_reason", "stop"}, {"consolidation", answer}};
    J blocks = parse_json(R"([
        {"id":"b0","section":"a","text":"vizinho"},
        {"id":"b1","section":"a","text":"ἄπειρον"},
        {"id":"b2","section":"b","text":"ἄπειρον"},
        {"id":"b3","section":"c","text":"EXCLUDED"}])");
    auto plan = [&](int budget) {
        return relation_judge::plan(config, record, record, nullptr, J::array(),
                                    blocks, 500, budget);
    };
    const auto report = plan(16000);
    const auto &batch = report.at("batches").at(0);
    const auto &req = batch.at("request");
    auto user =
        req.at("body").at("messages").at(1).at("content").get<std::string>();
    check(!user.contains("BLIND_SENTINEL") && !user.contains("SUPPORTS") &&
              !user.contains("EXCLUDED") && user.contains("vizinho"),
          "Cegamento ou contexto");
    check(report.at("totals").at("pairs") == 1 &&
              batch.at("references").at("p1").size() == 2,
          "União");
    J response =
        parse_json(R"({"schema_version":"kg-relation-judge-v1","judgments":[{
        "pair_id":"p1","predicate":"SUPPORTS","direction":"right_to_left",
        "left":{"fidelity":"supported","attribution":"supported","voice":"supported","evidence_ids":["u:e"],"context_ids":["b1"]},
        "right":{"fidelity":"supported","attribution":"supported","voice":"supported","evidence_ids":["v:e"],"context_ids":["b2"]},
        "shared_issue":"supported","predicate_support":"supported","direction_support":"supported","sufficiency":"supported","justification":"Teste","missing_context":[]
    }]})");
    auto valid = [&] {
        return relation_judge::validate(req, response).at("valid") == true;
    };
    check(valid() &&
              relation_judge::compare(
                  batch, response)[0]["references"][0]["agreement"] == true,
          "Comparação");
    auto &row = response["judgments"][0];
    row["direction"] = "left_to_right";
    check(valid() &&
              relation_judge::compare(
                  batch, response)[0]["references"][0]["agreement"] == false,
          "Direção inversa");
    row["left"]["context_ids"] = {"b2"};
    check(!valid(), "Contexto de outra seção");
    row["left"]["context_ids"] = {"b1"};
    row["left"]["evidence_ids"] = {"v:e"};
    check(!valid(), "Evidência trocada");
    row["left"]["evidence_ids"] = {"u:e"};
    row["direction"] = "symmetric";
    check(!valid(), "Predicado dirigido");
    response["judgments"].clear();
    check(!valid(), "Par ausente");
    bool failed = false;
    try {
        plan(1);
    } catch (const std::invalid_argument &) {
        failed = true;
    }
    check(failed, "Orçamento");
    auto precise = [&](std::string variant, bool reverse = false) {
        return relation_judge::plan(config, record, record, nullptr, J::array(),
                                    blocks, 500, 16000, variant, reverse)
            .at("batches")
            .at(0);
    };
    auto single = precise("j2.1"), multi = precise("j2.2"),
         reverse = precise("j2.2", true);
    auto content = [](const J &batch) {
        return batch.at("request")
            .at("body")
            .at("messages")
            .at(1)
            .at("content")
            .get<std::string>();
    };
    check(content(single) == content(multi) &&
              !content(single).contains("BLIND_SENTINEL") &&
              !content(single).contains("new:") &&
              !content(single).contains("SUPPORTS") &&
              single.at("request_sha256") != multi.at("request_sha256"),
          "Cegamento por posição");
    J trial = parse_json(R"({
        "schema_version":"kg-relation-judge-v2.1","positions":[
        {"position_id":"v1","holder":"not_applicable","presenter":"not_applicable",
        "presentation":"supported","polarity":"supported","scope":"supported","sufficiency":"supported","fidelity":"supported",
        "justification":"teste","context_ids":["b1"],"evidence_ids":["u:e"]}],
        "judgments":[{"pair_id":"p1","shared_issue":"supported","sufficiency":"supported",
        "predicate":"SUPPORTS","direction":"right_to_left","predicate_support":"supported","direction_support":"supported",
        "justification":"teste","missing_context":[]}]})");
    auto second = trial["positions"][0];
    second["position_id"] = "v2";
    second["context_ids"] = {"b2"};
    second["evidence_ids"] = {"v:e"};
    trial["positions"].push_back(second);
    auto expect = [&](const J &batch, const std::string &status) {
        auto report = relation_judge::validate(batch.at("request"), trial);
        check(report.at("valid") == true, report.dump());
        check(relation_judge::compare(
                  batch, trial)[0]["references"][0]["classification"] == status,
              "Esperava " + status);
    };
    expect(single, "CONFIRMED");
    trial["schema_version"] = "kg-relation-judge-v2.2";
    auto &decision = trial["judgments"][0];
    decision = parse_json(
        R"({"pair_id":"p1","shared_issue":"supported","sufficiency":"supported",
        "relations":[{"dimension":"argumentative","predicate":"SUPPORTS","direction":"right_to_left",
        "predicate_support":"supported","direction_support":"supported","basis":"inferred","scope":"fim",
        "left_evidence_ids":["u:e"],"right_evidence_ids":["v:e"],"justification":"teste"},
        {"dimension":"logical","predicate":"EQUIVALENT","direction":"symmetric",
        "predicate_support":"supported","direction_support":"not_applicable","basis":"inferred","scope":"fim",
        "left_evidence_ids":["u:e"],"right_evidence_ids":["v:e"],"justification":"teste"}],
        "none":["discursive","attribution","terminological"],"insufficient":[],
        "justification":"teste","missing_context":[]})");
    expect(multi, "CONFIRMED_WITH_ADDITIONS");
    auto voice = precise("j2.3");
    auto prior = multi;
    prior["status"] = "valid";
    prior["validation"] = relation_judge::validate(multi.at("request"), trial);
    prior["comparisons"] = relation_judge::compare(multi, trial);
    prior["positions"] = trial.at("positions");
    check(content(multi) == content(voice) &&
              multi.at("request_sha256") != voice.at("request_sha256") &&
              relation_judge::previous_answer(voice, prior, true) == trial &&
              relation_judge::previous_answer(multi, prior, false) == trial,
          "Reprodução J2.2 e J2.3");
    bool incompatible = false;
    try {
        relation_judge::previous_answer(precise("j2.3", true), prior, true);
    } catch (const std::invalid_argument &) {
        incompatible = true;
    }
    check(incompatible, "Histórico de outra orientação");
    auto &first = trial["positions"][0];
    check(relation_judge::cohort(first) == "control", "Controle aceito");
    first["presentation"] = "partially_supported";
    check(relation_judge::cohort(first) == "uncertain", "Posição parcial");
    first["presentation"] = "unsupported";
    check(relation_judge::cohort(first) == "rejected", "Posição recusada");
    auto annotated = relation_judge::compare(multi, trial)[0]["references"][0];
    auto diagnostic = annotated.at("assessment");
    check(annotated.at("agreement") == false &&
              diagnostic.at("predicate_match") == true &&
              diagnostic.at("direction_match") == true &&
              diagnostic.at("endpoint_issues").at("left").at("presentation") ==
                  "unsupported",
          "Separação de modalidade e direção");
    first["presentation"] = "supported";
    trial["positions"][0]["polarity"] = "unsupported";
    expect(multi, "INVALID_ENDPOINT");
    trial["positions"][0]["polarity"] = "supported";
    auto rejected = [&](const J &batch) {
        return relation_judge::validate(batch.at("request"), trial)
                   .at("valid") == false;
    };
    check(rejected(reverse), "Evidência trocada após inversão");
    for (auto &rel : decision["relations"]) {
        std::swap(rel["left_evidence_ids"], rel["right_evidence_ids"]);
    }
    expect(reverse, "DIRECTION_MISMATCH");
    decision["relations"][0]["direction"] = "left_to_right";
    expect(reverse, "CONFIRMED_WITH_ADDITIONS");
    decision["none"].push_back("logical");
    check(rejected(reverse), "Dimensão repetida");
    decision["none"] = {"attribution", "terminological"};
    check(rejected(reverse), "Dimensão omitida");
    decision["none"].push_back("discursive");
    trial["positions"].erase(1);
    check(rejected(reverse), "Posição omitida");
    auto &revised = record["result"]["consolidation"];
    auto other = revised["positions"][0];
    other["id"] = "p2";
    other["proposition"] = "Tese rejeitada";
    revised["positions"].push_back(other);
    auto edge = revised["relations"][0];
    edge["id"] = "l2";
    edge["target"] = "p2";
    revised["relations"].push_back(edge);
    auto distinct = parse_json(content(precise("j2.1")));
    check(distinct.at("positions").size() == 3 &&
              distinct.at("pairs").size() == 2,
          "Posições distintas do mesmo argumento");
    auto ambiguous = relation_judge::plan(config, record, record, nullptr,
                                          parse_json(R"([["u:a","v:a"]])"),
                                          blocks, 500, 16000, "j2.2");
    check(ambiguous.at("unresolved").size() == 1 &&
              ambiguous.at("totals").at("controls") == 0,
          "Controle ambíguo");
    record["result"]["consolidation"] = answer;
    blocks[1]["text"] = "outro";
    failed = false;
    try {
        plan(16000);
    } catch (const std::invalid_argument &) {
        failed = true;
    }
    check(failed, "OCR divergente");
    std::println("kg-relation-judge OK");
} catch (const std::exception &e) {
    std::println(stderr, "{}", e.what());
    return 1;
}
