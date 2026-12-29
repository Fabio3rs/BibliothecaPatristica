#!/usr/bin/env -S cxx_execute --package=openssl --package=tiktokencxx --package=libpcre2-8

import std;
import nlohmann_json;
import pdfocr.ocr.kg_contract;
import pdfocr.ocr.kg_consolidation;
import pdfocr.ocr.kg_provider;
import pdfocr.ocr.kg_relation_discovery;
import pdfocr.ocr.kg_position_review;
import pdfocr.ocr.cache_digest;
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
    namespace review = pdfocr::ocr::kg::position_review;
    auto extra = answer["positions"][0];
    extra["id"] = "other";
    extra["proposition"] = "Outra";
    record["result"]["consolidation"]["positions"].push_back(extra);
    auto snapshot = record;
    auto queue = review::diagnose(record, nullptr, nullptr, nullptr, {"p"});
    auto plan = review::plan(config, record, queue, blocks, 500, 16000);
    const auto &req = plan.at("batches").at(0).at("request");
    auto text = req.dump();
    check(text.contains("vizinho") && !text.contains("EXCLUDED") &&
              !text.contains("BLIND_SENTINEL") &&
              !text.contains("affected_neighbors"),
          "Contexto e cegamento");
    J decision = parse_json(R"({
     "schema_version":"kg-position-review-v1","position_id":"p","decision":"REVISE",
     "context_ids":["b1"],"justification":"Citação","missing_context":[],
     "changes":[{"field":"presentation","previous":"reported","proposed":"quotation","evidence_ids":["u:e"],"context_ids":["b1"],"justification":"Citação explícita"}]
    })");
    auto accepted = [&](const J &item) {
        return review::validate(req, item).at("valid") == true;
    };
    check(accepted(decision), "Proposta válida");
    for (const auto &mut : {"previous", "proposed", "field"}) {
        auto bad = decision;
        bad["changes"][0][mut] = "unknown";
        check(!accepted(bad), mut);
    }
    auto bad = decision;
    bad["changes"][0]["context_ids"] = {"b2"};
    check(!accepted(bad), "Bloco alheio");
    bad = decision;
    bad["changes"][0]["evidence_ids"] = {"v:e"};
    check(!accepted(bad), "Evidência alheia");
    bad = decision;
    bad["decision"] = "KEEP";
    check(!accepted(bad), "KEEP com alterações");
    bad["changes"] = J::array();
    check(accepted(bad), "KEEP");
    bad["decision"] = "NEEDS_CONTEXT";
    check(!accepted(bad), "Falta motivo");
    bad["missing_context"] = {"Antes do documento"};
    check(accepted(bad), "Pedido de contexto");
    J report = plan;
    report["mode"] = "validate";
    auto &batch = report["batches"][0];
    batch["status"] = "valid";
    batch["review"] = decision;
    batch["review_sha256"] = pdfocr::ocr::sha256_hex(decision.dump());
    auto derived = review::approve(record, plan, report);
    check(record == snapshot &&
              derived["result"]["consolidation"]["relations"].empty() &&
              derived["revision"]["invalidated_relation_ids"] ==
                  J::array({"l"}),
          "Histórico e invalidação");
    auto affected = discovery::plan(config, derived, {.affected = true});
    check(affected["totals"]["pairs"] == 1 &&
              affected["batches"][0]["pair_map"]["b1"]["left"] == "p",
          "Somente o par alterado");
    auto rejects = [&](auto action) {
        try {
            action();
        } catch (const std::exception &) {
            return;
        }
        throw std::runtime_error("Entrada inválida aceita");
    };
    rejects([&] { discovery::plan(config, record, {.affected = true}); });
    auto stale = blocks;
    stale[1]["text"] = "ἄπειρον novo";
    auto updated = review::plan(config, record, queue, stale, 500, 16000);
    rejects([&] { review::approve(record, updated, report); });
    batch["review"]["changes"][0]["proposed"] = "direct";
    rejects([&] { review::approve(record, plan, report); });
    std::println("kg-position-review OK");
} catch (const std::exception &e) {
    std::println(stderr, "kg-position-review: {}", e.what());
    return 1;
}
