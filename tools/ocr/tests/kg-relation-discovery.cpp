#!/usr/bin/env -S cxx_execute --package=openssl --package=tiktokencxx --package=libpcre2-8

import std;
import nlohmann_json;
import pdfocr.ocr.kg_contract;
import pdfocr.ocr.kg_consolidation;
import pdfocr.ocr.kg_provider;
import pdfocr.ocr.kg_relation_discovery;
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
    auto other = answer["positions"][0];
    other["id"] = "p2";
    other["proposition"] = "Outra posição";
    record["result"]["consolidation"]["positions"].push_back(other);
    auto report = discovery::plan(config, record);
    auto &batch = report["batches"][0];
    const auto &request = batch.at("request");
    auto user = request.at("body")
                    .at("messages")
                    .at(1)
                    .at("content")
                    .get<std::string>();
    check(!user.contains("SUPPORTS") && !user.contains("BLIND_SENTINEL") &&
              user.contains("ἄπειρον"),
          "Cegamento");
    check(report["totals"]["pairs"] == 2 &&
              report["totals"]["linked_before"] == 1 &&
              batch["pair_map"]["b2"]["left"] == "r" &&
              batch["pair_map"]["b2"]["right"] == "p2",
          "Seções e ordem");
    auto trial = parse_json(R"({
        "schema_version":"kg-relation-discovery-v1",
        "decisions":[{"pair_id":"b1","outcome":"LINKED","relations":[
            {"predicate":"SUPPORTS","from_position_id":"r","basis":"inferred",
             "scope":"fim","left_evidence_ids":["u:e"],"right_evidence_ids":["v:e"],"justification":"primeiro"},
            {"predicate":"EQUIVALENT","from_position_id":null,"basis":"inferred",
             "scope":"fim","left_evidence_ids":["u:e"],"right_evidence_ids":["v:e"],"justification":"segundo"}
        ],"note":null},{"pair_id":"b2","outcome":"INSUFFICIENT_CONTEXT","relations":[],"note":"Início ausente"}]})");
    auto valid = discovery::validate(request, trial);
    check(valid.at("valid") == true, valid.dump());
    auto edges = discovery::edges(batch, valid.at("accepted"), "test");
    check(edges.size() == 2 && edges[0]["matches_e2"] == true &&
              edges[0]["source"] == "r" &&
              edges[0]["source_evidence_ids"][0] == "v:e" &&
              edges[1]["dimension"] == "logical",
          "Direção e evidências");
    auto reversed =
        discovery::plan(config, record, {.reverse = true})["batches"][0];
    auto flipped = trial;
    for (auto &link : flipped["decisions"][0]["relations"]) {
        std::swap(link["left_evidence_ids"], link["right_evidence_ids"]);
    }
    auto rev = discovery::validate(reversed.at("request"), flipped);
    check(rev.at("valid") == true &&
              discovery::edges(reversed, rev.at("accepted"), "test") == edges,
          "Inversão");
    auto partial = [&](const J &bad) {
        auto v = discovery::validate(request, bad);
        check(v.at("valid") == false && v.at("accepted").size() == 1 &&
                  v.at("retry") == J::array({"b1"}),
              v.dump());
        return v;
    };
    auto bad = trial;
    bad["decisions"][0]["relations"][0]["from_position_id"] = nullptr;
    partial(bad);
    bad = trial;
    bad["decisions"][0]["relations"][1]["from_position_id"] = "p";
    partial(bad);
    bad = trial;
    bad["decisions"][0]["relations"][0]["left_evidence_ids"] = {"v:e"};
    partial(bad);
    bad = trial;
    auto duplicate = bad["decisions"][0]["relations"][0];
    duplicate["scope"] = "outro";
    bad["decisions"][0]["relations"].push_back(duplicate);
    partial(bad);
    bad = trial;
    bad["decisions"].push_back(trial["decisions"][0]);
    partial(bad);
    bad = trial;
    bad["decisions"][0]["outcome"] = "NO_RELATION";
    partial(bad);
    bad = trial;
    bad["decisions"][1]["note"] = nullptr;
    check(discovery::validate(request, bad)["retry"] == J::array({"b2"}),
          "Nota obrigatória");
    bad = trial;
    bad["decisions"].erase(0);
    batch["validation"] = partial(bad);
    auto retry = discovery::plan(config, record, {.follow = "retry"}, report);
    check(retry["totals"]["pairs"] == 1 &&
              retry["totals"]["linked_before"] == 1,
          "Isolar par ausente");
    auto expanded =
        discovery::plan(config, record, {.follow = "expand"}, report, blocks);
    check(expanded["totals"]["pairs"] == 1 &&
              expanded.dump().contains("vizinho") &&
              !expanded.dump().contains("EXCLUDED"),
          "Expansão por seção");
    batch["validation"] = valid;
    auto judge = discovery::plan(
        config, record, {.judge = true, .follow = "judge"}, report, blocks);
    const auto &judge_batch = judge.at("batches").at(0);
    auto prompt =
        judge_batch.at("request").at("body").at("messages").at(1).dump();
    check(!prompt.contains("SUPPORTS") && !prompt.contains("primeiro") &&
              judge["totals"]["pairs"] == 2,
          "Juiz cego com par sem relação");
    auto judgment = parse_json(
        R"({"judgments":[{"pair_id":"b1","relations":[{"predicate":"SUPPORTS",
      "direction":"right_to_left","predicate_support":"supported","direction_support":"supported"}]}]})");
    judgment["positions"] = J::array();
    for (auto id : {"p", "r", "p2"}) {
        judgment["positions"].push_back({{"position_id", id},
                                         {"holder", "not_applicable"},
                                         {"presenter", "not_applicable"},
                                         {"presentation", "supported"},
                                         {"fidelity", "supported"},
                                         {"scope", "supported"},
                                         {"polarity", "supported"},
                                         {"sufficiency", "supported"}});
    }
    judgment["judgments"][0]["sufficiency"] = "supported";
    auto matches = discovery::compare(judge_batch, judgment)[0]["matches"];
    check(matches[0]["match"] == true && matches[0]["supported"] == true &&
              matches[1]["match"] == false,
          "Comparador por predicado");
    check(discovery::validate(request, trial, true)["retry"].size() == 2 &&
              discovery::evaluate(request, "{")["validation"]["retry"].size() ==
                  2,
          "Envelope inválido ou truncado");
    check(discovery::plan(config, record, {.max_pairs = 1})["batches"].size() ==
              2,
          "Limite por lote");
    auto must_fail = [&](const std::function<void()> &run) {
        bool failed = false;
        try {
            run();
        } catch (const std::invalid_argument &) {
            failed = true;
        }
        check(failed, "Entrada deveria ser rejeitada");
    };
    must_fail([&] { discovery::plan(config, record, {.budget = 1}); });
    must_fail([&] { discovery::plan(config, record, {.pilot = true}); });
    auto revised =
        discovery::plan(config, record, {.enhanced = true}, nullptr, blocks);
    auto &fresh = revised["batches"][0];
    auto next = trial;
    next["schema_version"] = "kg-relation-discovery-v1.1";
    J ask = {{"dimension", "discursive"},
             {"side", "left"},
             {"reason", "missing_preceding_text"},
             {"evidence_id", "u:e"}};
    next["decisions"][0]["context_requests"] = J::array({ask});
    ask["reason"] = "ocr_corruption";
    ask["evidence_id"] = "v:e";
    next["decisions"][1]["context_requests"] = J::array({ask});
    auto validated = discovery::validate(fresh.at("request"), next);
    check(validated.at("valid") == true, validated.dump());
    fresh["validation"] = validated;
    fresh["response_sha256"] = "test";
    fresh["status"] = "valid";
    next["decisions"][0]["context_requests"][0]["evidence_id"] = "v:e";
    check(discovery::validate(fresh.at("request"), next)["retry"] ==
              J::array({"b1"}),
          "Âncora do lado errado");
    auto window =
        discovery::plan(config, record, {.enhanced = true, .follow = "expand"},
                        revised, blocks);
    check(window["totals"]["pairs"] == 1 &&
              window["totals"]["linked_before"] == 1,
          "Expandir LINKED e separar OCR");
    auto combined = discovery::merge(record, J::array({revised, revised}));
    check(combined["summary"]["edges"] == 2 &&
              combined["summary"]["ocr_review"] == 1 &&
              combined["pairs"][0]["history"].size() == 1,
          "Mescla idempotente");
    auto changed = revised;
    changed["consolidation_sha256"] = "other";
    must_fail([&] { discovery::merge(record, J::array({changed})); });
    auto multi = discovery::plan(
        config, record,
        {.judge = true, .enhanced = true, .max_pairs = 1, .follow = "judge"},
        revised, blocks);
    auto &mb = multi["batches"][0];
    auto audit = judgment;
    audit["schema_version"] = "kg-relation-judge-v2.4";
    audit["positions"].erase(2);
    for (auto &pos : audit["positions"]) {
        bool first = pos.at("position_id") == "p";
        pos["document_identity"] = "supported";
        pos["context_ids"] = J::array({first ? "b1" : "b2"});
        pos["evidence_ids"] = J::array({first ? "u:e" : "v:e"});
        pos["justification"] = "texto";
        pos["evidence_roles"] = {{"claim", pos.at("context_ids")},
                                 {"document", J::array()},
                                 {"voice", J::array()},
                                 {"attribution", J::array()}};
    }
    auto &row = audit["judgments"][0];
    row["shared_issue"] = "supported";
    row["none"] = {"logical", "attribution", "terminological", "argumentative"};
    row["insufficient"] = J::array();
    row["missing_context"] = J::array();
    row["justification"] = "cita e explica";
    row["relations"] = J::array();
    for (auto pred : {"QUOTES", "INTERPRETS"}) {
        row["relations"].push_back({{"dimension", "discursive"},
                                    {"predicate", pred},
                                    {"direction", "right_to_left"},
                                    {"basis", "explicit"},
                                    {"scope", "reino"},
                                    {"justification", "texto"},
                                    {"left_evidence_ids", {"u:e"}},
                                    {"right_evidence_ids", {"v:e"}},
                                    {"predicate_support", "supported"},
                                    {"direction_support", "supported"},
                                    {"depends_on", {"presentation"}}});
    }
    auto verdict = relation_judge::validate(mb.at("request"), audit);
    check(verdict["valid"] == true, verdict.dump());
    audit["positions"][0]["evidence_roles"]["document"] = {"b3"};
    check(relation_judge::validate(mb.at("request"), audit)["valid"] == false,
          "Bloco documental alheio");
    audit["positions"][0]["evidence_roles"]["document"] = J::array();
    row["relations"][1]["predicate"] = "QUOTES";
    check(relation_judge::validate(mb.at("request"), audit)["valid"] == false,
          "Duplicata no J2.4");
    row["relations"][1]["predicate"] = "INTERPRETS";
    row["none"].push_back("discursive");
    check(relation_judge::validate(mb.at("request"), audit)["valid"] == false,
          "Eixo afirmado e ausente");
    record["request_sha256"] = "bad";
    must_fail([&] { discovery::plan(config, record); });
    std::println("kg-relation-discovery OK");
} catch (const std::exception &e) {
    std::println(stderr, "{}", e.what());
    return 1;
}
