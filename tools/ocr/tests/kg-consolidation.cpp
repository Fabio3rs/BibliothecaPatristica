#!/usr/bin/env -S cxx_execute --package=openssl --package=tiktokencxx --package=libpcre2-8 --package=gradus

import std;
import nlohmann_json;
import pdfocr.ocr.kg_contract;
import pdfocr.ocr.kg_consolidation;
import pdfocr.ocr.kg_provider;
import pdfocr.ocr.kg_stream;

namespace {
using namespace pdfocr::ocr::kg;
using J = nlohmann::json;
void check(bool ok, std::string message) {
    if (!ok) {
        throw std::runtime_error(message);
    }
}
void check_stream(ProviderConfig config, const J &graph, const J &answer) {
    config.stream = true;
    const auto out = consolidation::prepare(config, graph, false, "execute");
    const auto &req = out.at("request");
    check(req.at("body").at("stream") == true &&
              req.at("body").at("stream_options").at("include_usage") == true,
          "Pedido SSE");
    auto receive = [](const ProviderConfig &, const J &fixture,
                      const std::function<void(const J &)> &emit) {
        for (const auto &event : fixture.at("chunks")) {
            emit(event);
        }
    };
    const auto raw = answer.dump();
    auto fixture = req;
    auto &chunks = fixture["chunks"] = J::array();
    for (const auto &delta : {raw.substr(0, 8), raw.substr(8)}) {
        chunks.push_back(
            {{"choices", J::array({{{"delta", {{"content", delta}}},
                                    {"finish_reason", nullptr}}})}});
    }
    bool rejected = false;
    try {
        streaming::send(config, fixture, consolidation::evaluate, "", receive);
    } catch (const std::runtime_error &e) {
        rejected = std::string_view(e.what()).contains("sem motivo");
    }
    check(rejected, "Stream incompleto");
    chunks.push_back(
        parse_json(R"({"choices":[{"delta":{},"finish_reason":"stop"}]})"));
    chunks.push_back(
        parse_json(R"({"choices":[],"usage":{"completion_tokens":42}})"));
    const auto result =
        streaming::send(config, fixture, consolidation::evaluate, "", receive);
    check(result.at("valid") == true && result.at("consolidation") == answer &&
              result.at("usage").at("completion_tokens") == 42 &&
              result.at("stream").at("events") == 4,
          "Reconstrução SSE");
}
} // namespace
int main() try {
    const ProviderConfig config{.provider = "openai", .model = "offline"};
    const auto unit = parse_json(R"({
        "run":1,"sha256":"test","warnings":[],
        "concepts":{"c":{"id":"c","label":"Reino","meaning":"Duração","salience":"primary","evidence_ids":["e"]}},
        "arguments":{"a":{"id":"a","text":"Sem fim","speaker":"M","stance":"reported","concept_ids":["c"],"evidence_ids":["e"]}},
        "evidence":{"e":{"id":"e","locator":"p1:b1","source":"ocr_block","quote":"ἄπειρον"}}
    })");
    J graph = {{"work", "demo"},
               {"units", {{"u", unit}, {"v", unit}, {"w", unit}}},
               {"links", "BLIND_CONTROL"}};
    graph["units"]["v"]["arguments"]["a"]["text"] = "Com fim";
    graph["units"]["v"]["evidence"]["e"]["quote"] = "finem";
    auto answer = parse_json(R"({
        "schema_version":"kg-consolidation-v1",
        "entities":[{"id":"m","label":"M","type":"person","source_mentions":["u:a","v:a"],"resolution":"probable","reason":"Nome comum"}],
        "concept_groups":[{"id":"g","label":"Reino","definition":"Duração","members":["u:c","v:c","w:c"],"links":[]}],
        "issues":[{"id":"q","label":"Fim","question":"Há fim?","scope":"Reino","argument_ids":["u:a","v:a"]}],
        "positions":[
            {"id":"p","argument_id":"u:a","issue_id":"q","holder_id":"m","presenter_id":null,"presentation":"reported","proposition":"Sem fim","evidence_ids":["u:e"]},
            {"id":"r","argument_id":"v:a","issue_id":"q","holder_id":"m","presenter_id":null,"presentation":"reported","proposition":"Com fim","evidence_ids":["v:e"]}],
        "relations":[{"id":"l","predicate":"CONFLICTING_ATTRIBUTION","scope":"Fim","source":"p","target":"r","issue_id":"q","justification":"Atribuições opostas","basis":"inferred","source_evidence_ids":["u:e"],"target_evidence_ids":["v:e"]}],
        "warnings":[{"code":"INSUFFICIENT_CONTEXT","source_ids":["w:a"],"message":"Revisar"}]
    })");
    auto make = [&](bool compact, const J &topics = nullptr,
                    std::string issue = "") {
        return consolidation::prepare(config, graph, compact, "dry_run", topics,
                                      issue);
    };
    graph["units"]["u"]["evidence"]["loose"] = {
        {"id", "loose"}, {"locator", "p1:b2"}, {"quote", "regnum"}};
    const auto full = make(false), compact = make(true),
               focused = make(false, answer, "q");
    const auto &request = full.at("request");
    check(!request.dump().contains("BLIND_CONTROL"), "Vazou referência");
    check(request.dump().contains("ἄπειρον") &&
              !compact.dump().contains("ἄπειρον"),
          "Citações E1/E2");
    check(focused.at("counts").at("arguments") == 2 &&
              !focused.dump().contains("w:e"),
          "Filtro E3");
    const auto &t = full.at("tokens");
    check(t.at("input") == t.at("system").get<int>() + t.at("user").get<int>() +
                               t.at("response_format").get<int>(),
          "Tokens");
    auto valid = [&](const J &value) {
        return consolidation::validate(request, value).at("valid").get<bool>();
    };
    check(valid(answer), "Resposta válida");
    auto warning = answer;
    warning["warnings"][0]["source_ids"].push_back("u:loose");
    check(valid(warning), "Aviso com evidência avulsa visível");
    check(consolidation::validate(compact.at("request"), warning).at("valid") ==
              false,
          "Evidência avulsa ausente no modo compacto");
    warning["positions"][0]["evidence_ids"] = {"u:loose"};
    check(!valid(warning), "Evidência avulsa como suporte de posição");
    auto original = consolidation::prepare(config, graph, false, "dry_run");
    auto voice = consolidation::prepare(config, graph, false, "dry_run",
                                        nullptr, "", true);
    check(voice.at("prompt").at("variant") == "E2.1" &&
              voice.at("prompt").at("user_sha256") ==
                  original.at("prompt").at("user_sha256") &&
              voice.at("prompt").at("schema_sha256") ==
                  original.at("prompt").at("schema_sha256") &&
              voice.at("request_sha256") != original.at("request_sha256"),
          "Voz documental E2.1");
    bool incompatible = false;
    try {
        consolidation::prepare(config, graph, true, "dry_run", nullptr, "",
                               true);
    } catch (const std::invalid_argument &) {
        incompatible = true;
    }
    check(incompatible, "Voz documental em modo compacto");
    check_stream(config, graph, answer);
    auto mixed = answer;
    auto local = answer.at("relations").at(0);
    local["id"] = "local";
    local["target"] = "p";
    local["target_evidence_ids"] = {"u:e"};
    auto wrong = answer.at("relations").at(0);
    wrong["id"] = "wrong";
    wrong["issue_id"] = "other";
    mixed["relations"] = J::array({local, answer.at("relations").at(0), wrong});
    const auto audit = consolidation::validate(request, mixed);
    check(
        !audit.at("valid").get<bool>() &&
            audit.at("eligible_relation_ids") == J::array({"l"}) &&
            audit.at("rejected_relations").size() == 2 &&
            audit.at("errors")[0].get<std::string>().contains(
                "local: Mesma seção") &&
            audit.at("errors")[1].get<std::string>().contains("wrong: Questão"),
        "Auditoria de relações independentes");
    J envelope =
        parse_json(R"({"choices":[{"finish_reason":"stop","message":{}}]})");
    envelope["choices"][0]["message"]["content"] = answer.dump();
    check(consolidation::evaluate(request, envelope.dump()).at("valid") == true,
          "Replay");
    envelope["choices"][0]["finish_reason"] = "length";
    check(consolidation::evaluate(request, envelope.dump()).at("status") ==
              "truncated",
          "Truncamento");
    auto reject = [&](void (*change)(J &)) {
        J copy = answer;
        change(copy);
        check(!valid(copy), "Aceitou resposta inválida");
    };
    reject([](J &v) { v["relations"][0]["target_evidence_ids"] = {"u:e"}; });
    reject([](J &v) { v["relations"][0]["predicate"] = "SAME"; });
    reject([](J &v) { v["positions"][0]["holder_id"] = nullptr; });
    reject([](J &v) { v["positions"][0]["id"] = "q"; });
    reject([](J &v) { v["warnings"].clear(); });
    reject([](J &v) { v["extra"] = true; });
    reject([](J &v) { v["concept_groups"].clear(); });
    answer["relations"][0]["basis"] = "explicit";
    check(consolidation::validate(compact.at("request"), answer).at("valid") ==
              false,
          "E1 sem citações");
    std::println("kg-consolidation OK");
} catch (const std::exception &e) {
    std::println(stderr, "{}", e.what());
    return 1;
}
