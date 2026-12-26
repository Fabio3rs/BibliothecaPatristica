#!/usr/bin/env -S cxx_execute --package=openssl

import std;
import nlohmann_json;
import pdfocr.ocr.cache_digest;
import pdfocr.ocr.kg_contract;
import pdfocr.ocr.kg_prompts;
import pdfocr.ocr.kg_provider;

namespace {
using namespace pdfocr::ocr;
using namespace pdfocr::ocr::kg;
using Json = nlohmann::json;
void check(bool ok, std::string_view label) {
    if (!ok) {
        throw std::runtime_error(std::string(label));
    }
}
void invalid(const ProviderConfig &config, const Json &row) {
    try {
        provider_request(config, row);
    } catch (const std::invalid_argument &) {
        return;
    }
    throw std::runtime_error("Configuração inválida aceita");
}

void verify() {
    const std::string text = "Verbum (λόγος) erat.";
    Json page = parse_json(R"({
        "schema_version":"chunk-page-v1","offset_basis":"input_block_utf8_bytes",
        "algorithm_version":"test","options":{"mode":"structural"},
        "volume":"DEMO","page":1,
        "blocks":[{"id":"b1","type":"texto_principal","script_declared":"misto",
                   "script_observed":["Grek","Latn"]}],
        "units":[{"id":"u1","block_id":"b1","section":"57","kind":"numbered_paragraph"}]
    })");
    page["source_sha256"] = sha256_hex(text);
    auto &block = page["blocks"][0];
    block["text"] = text;
    block["text_sha256"] = sha256_hex(text);
    page["units"][0]["spans"] =
        Json::array({{{"start_byte", 0}, {"end_byte", text.size()}}});
    auto prompt = page_prompt(page, "direct", true);
    for (const auto &line : prompts(page.dump(), true)) {
        const auto row = parse_json(line);
        check(page_prompt(page, row.at("arm").get<std::string>(),
                          row.at("structured").get<bool>()) == row,
              "prompt individual diverge da matriz");
    }
    ProviderConfig config{.provider = "openai",
                          .model = "test",
                          .key_env = "KG_NONEXISTENT_KEY",
                          .reasoning = "medium",
                          .tier = "flex",
                          .max_tokens = 4096};
    const auto open = provider_request(config, prompt);
    const auto &body = open.at("body");
    check(body.at("stream") == false && body.at("model") == "test" &&
              body.at("service_tier") == "flex" &&
              body.at("reasoning_effort") == "medium" &&
              body.at("max_completion_tokens") == 4096,
          "OpenAI");
    check(!open.dump().contains("KG_NONEXISTENT_KEY"), "Chave na requisição");
    check(body.at("messages")[1].at("content") == prompt.at("user_prompt"),
          "OCR alterado");
    const auto &projected =
        body.at("response_format").at("json_schema").at("schema");
    check(!projected.contains("$schema") &&
              !projected.dump().contains("uniqueItems") &&
              !projected.dump().contains("minLength") &&
              projected.at("properties").at("schema_version").at("enum")[0] ==
                  "kg-navigation-v1",
          "projeção");
    auto changed = prompt;
    changed["user_prompt"] = prompt.at("user_prompt").get<std::string>() + " ";
    invalid(config, changed);
    config.base_url = "https://example.invalid";
    invalid(config, prompt);
    config.provider = "compatible";
    invalid(config, prompt);
    config.tier.clear();
    config.base_url = "http://example.invalid/v1";
    invalid(config, prompt);
    config.base_url = "http://user:token@localhost:8080/v1";
    invalid(config, prompt);
    config.base_url = "http://127.0.0.1:8080/v1/";
    config.format = "json";
    auto compatible = provider_request(config, prompt);
    check(compatible.at("url") == "http://127.0.0.1:8080/v1/chat/completions" &&
              compatible.at("body").at("response_format").at("type") ==
                  "json_object" &&
              compatible.at("body").at("max_tokens") == 4096,
          "compatível");
    config = {.model = "local", .reasoning = "false"};
    auto native = provider_request(config, prompt);
    const auto &local = native.at("body");
    check(native.at("url") == "http://127.0.0.1:11434/api/chat" &&
              local.at("think") == false &&
              local.at("options").at("num_predict") == 8192 &&
              local.at("format").dump().contains("uniqueItems"),
          "Ollama");
    config.format = "none";
    check(!provider_request(config, prompt).at("body").contains("format"),
          "sem schema");
    config.retries = -1;
    invalid(config, prompt);

    auto answer = parse_json(R"({"schema_version":"kg-navigation-v1",
        "concepts":[{"id":"c","label":"Verbo","meaning":"Palavra","salience":"primary","evidence_ids":["e"]}],
        "arguments":[],"evidence":[{"id":"e","source":"ocr_block","locator":"b1","quote":"λόγος"}],
        "warnings":[]})");
    Json env = {
        {"choices", Json::array({{{"message", {{"content", answer.dump()}}},
                                  {"finish_reason", "stop"}}})},
        {"usage", {{"prompt_tokens", 20}, {"completion_tokens", 15}}}};
    auto result = evaluate_provider(open, env.dump());
    check(result.at("valid") == true && result.at("usage") == env.at("usage") &&
              result.at("extraction") == answer &&
              result.at("raw_response") == env.dump(),
          "resposta OpenAI");
    auto &choice = env["choices"][0];
    choice["finish_reason"] = "length";
    check(evaluate_provider(open, env.dump()).at("status") == "truncated",
          "limite");
    choice["message"]["content"] = "{";
    check(evaluate_provider(open, env.dump()).at("status") == "truncated",
          "corte no JSON");
    choice["finish_reason"] = "stop";
    check(evaluate_provider(open, env.dump()).at("status") == "invalid_json",
          "JSON inválido");
    choice["message"]["refusal"] = "no";
    check(evaluate_provider(open, env.dump()).at("status") == "refused",
          "recusa");
    check(evaluate_provider(native, "{}").at("valid") == false,
          "envelope incompleto");
    Json reply = {{"message", {{"content", answer.dump()}}},
                  {"done", true},
                  {"done_reason", "stop"},
                  {"prompt_eval_count", 51},
                  {"eval_count", 16}};
    result = evaluate_provider(native, reply.dump());
    check(result.at("valid") == true &&
              result.at("usage").at("completion_tokens") == 16,
          "resposta Ollama");
    answer["concepts"][0]["evidence_ids"].push_back("e");
    reply["message"]["content"] = answer.dump();
    check(evaluate_provider(native, reply.dump())
                  .at("validation")
                  .at("schema_valid") == false,
          "regra única local");
    reply["done"] = false;
    check(evaluate_provider(native, reply.dump()).at("status") == "incomplete",
          "stream incompleto");
}
} // namespace

int main() {
    try {
        verify();
        std::println("kg-provider OK");
    } catch (const std::exception &error) {
        std::println(stderr, "{}", error.what());
        return 1;
    }
}
