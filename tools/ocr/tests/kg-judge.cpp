#!/usr/bin/env -S cxx_execute --package=openssl

import std;
import nlohmann_json;
import pdfocr.ocr.cache_digest;
import pdfocr.ocr.kg_provider;
import pdfocr.ocr.kg_judge;

namespace {
using Json = nlohmann::json;
using namespace pdfocr::ocr;
using namespace pdfocr::ocr::kg;

void check(bool ok, std::string_view label) {
    if (!ok) {
        throw std::runtime_error(std::string(label));
    }
}

Json envelope(const Json &content) {
    return {{"done", true}, {"message", {{"content", content.dump()}}}};
}

void verify() {
    const auto candidate = Json::parse(R"({
        "schema_version":"kg-navigation-v1",
        "concepts":[{"id":"c","label":"Verbo","meaning":"Palavra","salience":"primary","evidence_ids":["e"]}],
        "arguments":[{"id":"a","text":"O autor menciona o Verbo","concept_ids":["c"],"evidence_ids":["e"]}],
        "evidence":[{"id":"e","source":"ocr_block","locator":"b1","quote":"λόγος"}],
        "warnings":[]})");
    Json messages = Json::array(
        {{{"content", "secret-instructions"}},
         {{"content",
           R"({"ocr":{"blocks":[{"id":"b1","text":"Verbum (λόγος) erat."}]}})"}}});
    Json req = {{"provider", "ollama"},
                {"body", {{"model", "secret-model"}, {"messages", messages}}}};
    Json source = {
        {"run_id", 4},
        {"request", req},
        {"request_sha256", sha256_hex(req.dump())},
        {"prompt", {{"source_sha256", "digest"}}},
        {"result", evaluate_provider(req, envelope(candidate).dump())}};
    ProviderConfig config{.model = "test"};
    const auto prepared = prepare_judgment(config, source, "dry_run");
    const auto &request = prepared.at("request");
    check(!request.dump().contains("secret-") &&
              request.dump().contains("λόγος"),
          "Identidade do extrator");
    const auto good = Json::parse(R"({
        "schema_version":"kg-judge-v1",
        "items":[
            {"id":"c","support":"supported","relevance":"central","evidence_ids":["e"],"reason":"Verbum."},
            {"id":"a","support":"supported","relevance":"secondary","evidence_ids":["e"],"reason":"Consta no bloco."}],
        "links":[{"argument_id":"a","concept_id":"c","support":"supported","reason":"Menciona o Verbo."}]})");
    auto evaluate = [&](const Json &answer) {
        return evaluate_judgment(request, envelope(answer).dump());
    };
    check(evaluate(good).at("valid") == true, "Parecer completo");
    auto bad = good;
    bad["items"][1]["id"] = "c";
    check(!evaluate(bad).at("validation").at("schema_valid").get<bool>(),
          "ID duplicado");
    bad = good;
    bad["links"].clear();
    check(evaluate(bad).at("validation").at("error") == "incomplete_judgment",
          "Vínculo ausente");
    bad = good;
    bad["links"][0]["support"] = "contradicted";
    check(evaluate(bad).at("status") == "review" &&
              evaluate(bad).at("validation").at("schema_valid") == true,
          "Contradição");
    bad = good;
    bad["items"][0]["evidence_ids"] = {"fake"};
    check(evaluate(bad).at("validation").at("error") == "invalid_evidence",
          "Citação inventada");
    bad = good;
    bad["items"][0]["support"] = "unsupported";
    bad["items"][0]["evidence_ids"] = Json::array();
    check(evaluate(bad).at("validation").at("items").at("unsupported") == 1,
          "Possível invenção");
    bad = good;
    bad["items"][1]["relevance"] = "irrelevant";
    check(evaluate(bad).at("status") == "review", "Relevância");
    config.provider = "openai";
    const auto open = prepare_judgment(config, source, "execute").at("request");
    check(open.at("body").at("response_format").at("json_schema").at("name") ==
              "kg_judge_v1",
          "Projeção");
    Json env = {
        {"choices", Json::array({{{"finish_reason", "length"},
                                  {"message", {{"content", good.dump()}}}}})}};
    check(evaluate_judgment(open, env.dump()).at("status") == "truncated",
          "Truncamento");
    env["choices"][0]["finish_reason"] = "stop";
    check(evaluate_judgment(open, env.dump()).at("valid") == true,
          "Chat Completions");
    source["result"]["extraction"]["concepts"][0]["label"] = "Alterado";
    try {
        prepare_judgment(config, source, "dry_run");
    } catch (const std::invalid_argument &) {
        return;
    }
    throw std::runtime_error("Extração alterada aceita");
}
} // namespace
int main() try {
    verify();
    std::println("kg-judge OK");
    return 0;
} catch (const std::exception &e) {
    std::println(stderr, "kg-judge: {}", e.what());
    return 1;
}
