#!/usr/bin/env -S cxx_execute --package=openssl --package=tiktokencxx --package=libpcre2-8 --package=gradus

import std;
import nlohmann_json;
import pdfocr.ocr.kg_contract;
import pdfocr.ocr.kg_provider;
import pdfocr.ocr.kg_integrated;

namespace {
using namespace pdfocr::ocr::kg;
using J = nlohmann::json;
void check(bool ok, const std::string &why) {
    if (!ok) {
        throw std::runtime_error(why);
    }
}
J payload(const J &plan) {
    return parse_json(plan.at("request")
                          .at("body")
                          .at("messages")
                          .at(1)
                          .at("content")
                          .get<std::string>());
}
} // namespace
int main() try {
    using namespace pdfocr::ocr::kg;
    const ProviderConfig config{.provider = "openai", .model = "offline"};
    const auto manifest =
        parse_json(R"({"volume":"PL010","work_key":"demo","spans":[
        {"page":332,"block_id":"b2","section":"s1","start_byte":7}]})");
    const auto blocks = parse_json(
        R"([{"id":"PL010:p332:b2@7","section":"s1","text":"et α β γ δ medium ε ζ η θ et finis"}])");
    auto pages = parse_json(
        R"({"332":{"ocr_match":"verified","run":22,"id":10,"status":"metadata_pending",
        "output_hash":"x","source_hash":"y","segments":[{"kind":"body","summary":"PISTA"}]}})");
    const auto a = integrated::prepare(config, "dry_run", "e4-a", manifest,
                                       blocks, nullptr);
    const auto b =
        integrated::prepare(config, "dry_run", "e4-b", manifest, blocks, pages);
    const auto c =
        integrated::prepare(config, "dry_run", "e4-c", manifest, blocks, pages);
    auto extra = payload(b);
    check(extra.at("hints") == payload(c).at("segments") &&
              payload(c).size() == 1,
          "C só recebe resumos");
    extra.erase("hints");
    check(extra == payload(a) && !payload(a).dump().contains("PISTA") &&
              a.at("prompt").at("system_sha256") ==
                  b.at("prompt").at("system_sha256") &&
              a.at("request_sha256") != b.at("request_sha256"),
          "Controle A/B");
    auto graph = parse_json(R"({
        "schema_version":"kg-integrated-v1",
        "entities":[{"id":"n1","label":"Paulo","type":"person","resolution":"probable"}],
        "concepts":[],
        "issues":[{"id":"q1","label":"Fim","question":"Há fim?","scope":"tempo"}],
        "positions":[
          {"id":"p1","issue_id":"q1","holder_id":"n1","presenter_id":null,"presentation":"reported","stance":"reported","proposition":"Sem fim","concepts":[],"evidence":[1]},
          {"id":"p2","issue_id":"q1","holder_id":null,"presenter_id":"n1","presentation":"uncertain","stance":"uncertain","proposition":"Com fim","concepts":[],"evidence":[2]}],
        "evidence":[{"id":1,"block":1,"passage":{"start":"α β γ δ","end":"ε ζ η θ"}},{"id":2,"block":1,"passage":{"quote":"finis"}}],
        "relations":[{"source":"p1","target":"p2","source_refs":[1],"target_refs":[2],"predicate":"CONTRADICTS","basis":"inferred","scope":"tempo","justification":"Teses opostas."}],
        "warnings":[{"code":"OCR","message":"Verificar","source_ids":["e1","s1"]}]
    })");
    const auto report = integrated::validate(a, graph);
    check(report.at("valid") == true, report.dump());
    const auto &first = report.at("resolved").front();
    const std::string text = "α β γ δ medium ε ζ η θ";
    check(first.at("start_byte") == 10 &&
              first.at("end_byte") == 10 + text.size() &&
              first.at("quote") == text &&
              first.at("locator") == "PL010:p332:b2@7",
          "Âncoras UTF-8");
    check(integrated::validate(b, graph, true).at("valid") == false,
          "Truncamento");
    auto reject = [&](void (*change)(J &)) {
        auto bad = graph;
        change(bad);
        check(integrated::validate(b, bad).at("valid") == false,
              "Inválido aceito: " + bad.dump());
    };
    reject([](J &v) { v["evidence"][0]["passage"] = nullptr; });
    reject([](J &v) { v["evidence"][0]["block"] = 2; });
    reject([](J &v) { v["evidence"][0]["passage"]["start"] = "ε ζ η θ"; });
    reject([](J &v) { v["evidence"][0]["passage"]["start"] = "et"; });
    reject([](J &v) { v["evidence"][0]["passage"]["start"] = "α δ"; });
    auto compact = graph;
    compact["evidence"][0]["passage"]["start"] = "α β";
    const auto short_result = integrated::validate(b, compact);
    check(short_result.at("valid") == true &&
              short_result.at("short_anchor_ids") == J::array({1}) &&
              short_result.at("resolved").front().at("quote") == text,
          "Âncora curta única");
    reject([](J &v) { v["evidence"][1]["passage"]["quote"] = "et"; });
    reject([](J &v) { v["evidence"][1]["passage"]["quote"] = "PISTA"; });
    reject([](J &v) { v["positions"][0]["holder_id"] = "n3"; });
    reject([](J &v) { v["positions"][0]["id"] = "p2"; });
    reject([](J &v) { v["relations"][0]["source_refs"][0] = 2; });
    reject([](J &v) {
        auto r = v["relations"][0];
        std::swap(r["source"], r["target"]);
        std::swap(r["source_refs"], r["target_refs"]);
        v["relations"].push_back(r);
    });
    const auto cross = integrated::prepare(config, "dry_run", "e4-a", manifest,
                                           blocks, nullptr, true);
    check(cross.at("request_sha256") != a.at("request_sha256"),
          "Pedido distinto para cruzamento");
    auto pair = graph;
    auto question = pair["issues"][0];
    question["id"] = "q2";
    pair["issues"].push_back(question);
    pair["positions"][1]["issue_id"] = "q2";
    check(integrated::validate(cross, pair).at("valid") == false,
          "Cruzamento sem conceito");
    pair["concepts"] = parse_json(
        R"([{"id":"g1","label":"Tempo","definition":"Duração","links":[]}])");
    for (auto &position : pair["positions"]) {
        position["concepts"].push_back("g1");
    }
    const auto linked = integrated::validate(cross, pair);
    check(integrated::validate(a, pair).at("valid") == false &&
              linked.at("valid") == true &&
              linked.at("counts").at("cross_issue_relations") == 1 &&
              linked.at("cross_issue_candidates").empty(),
          "Escopo de cruzamento");
    pair["relations"] = J::array();
    check(integrated::validate(a, pair).at("cross_issue_candidates").size() ==
              1,
          "Par candidato em resultado anterior");
    pair["evidence"][0]["passage"]["start"] = "et";
    check(integrated::validate(a, pair).at("cross_issue_candidates").empty(),
          "Excluir par com evidência pendente");
    auto themes = parse_json(R"({"schema_version":"kg-thematic-v1","nodes":[
       {"id":"n1","type":"person","label":"Paulo","description":"Autor","refs":["p332:s1"]},
       {"id":"n2","type":"topic","label":"Tempo","description":"Tema","refs":["p332:s1"]}],
       "relations":[{"source":"n1","target":"n2","predicate":"ABOUT","refs":["p332:s1"]}],"warnings":[]})");
    check(integrated::validate(c, themes).at("valid") == true &&
              integrated::validate(c, graph).at("valid") == false,
          "Contrato temático");
    themes["relations"][0]["refs"][0] = "p332:s2";
    check(integrated::validate(c, themes).at("valid") == false,
          "Origem temática falsa");
    pages["332"]["ocr_match"] = "mismatch";
    bool failed = false;
    try {
        integrated::prepare(config, "dry_run", "e4-c", manifest, blocks, pages);
    } catch (const std::invalid_argument &) {
        failed = true;
    }
    check(failed, "Histórico divergente");
    std::println("kg-integrated OK");
} catch (const std::exception &e) {
    std::println(stderr, "{}", e.what());
    return 1;
}
