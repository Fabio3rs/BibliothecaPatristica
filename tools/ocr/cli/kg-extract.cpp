#!/usr/bin/env -S cxx_execute --package=openssl

import std;
import argparse;
import nlohmann_json;
import pdfocr.ocr.kg_contract;
import pdfocr.ocr.kg_prompts;
import pdfocr.ocr.kg_provider;
import pdfocr.ocr.kg_single;

namespace {
using Json = nlohmann::json;
using String = std::string;
using namespace pdfocr::ocr;
using namespace pdfocr::ocr::kg;
struct Options {
    static constexpr argparse::info argparse_info{
        .description = "Extrai conceitos de uma página. Sem --execute, não "
                       "realiza chamadas de rede."};
    argparse::positional<String> input{
        .help = "Página chunk-page-v1 ou uma linha de kg-prompts --full (- "
                "para stdin)"};
    argparse::option<String> model{.help = "Identificador do modelo"};
    argparse::option<String> provider{.value = "ollama",
                                      .help = "ollama, openai ou compatible"};
    argparse::option<String> base_url{
        .help = "URL raiz Ollama ou base compatível incluindo /v1"};
    argparse::option<String> key_env{
        .help =
            "Nome da variável da chave (OpenAI usa OPENAI_API_KEY por padrão)"};
    argparse::option<String> arm{
        .help =
            "direct, support, ordered, english ou portuguese (padrão direct)"};
    argparse::flag structure{.help = "Incluir divisões do chunker no prompt"};
    argparse::option<String> format{.value = "schema",
                                    .help = "schema, json ou none"};
    argparse::option<int> max_tokens{.value = 8192, .help = "Limite de saída"};
    argparse::option<int> timeout{.value = 180,
                                  .help = "Segundos por tentativa"};
    argparse::option<int> retries{
        .value = 0,
        .help = "Novas tentativas para HTTP 429/502/503/504 (0 a 5)"};
    argparse::option<String> reasoning{
        .help = "reasoning_effort ou think no Ollama"};
    argparse::option<String> tier{.help = "OpenAI: auto, default ou flex"};
    argparse::flag dry_run{.help = "Somente preparar a requisição (padrão)"};
    argparse::flag execute{
        .help = "Enviar uma requisição ao provedor, possivelmente paga"};
    argparse::option<String> replay{
        .help = "Validar envelope de resposta salvo sem rede"};
    argparse::option<String> db{.help =
                                    "Banco SQLite para histórico e retomada"};
    argparse::flag force{.help = "Nova execução mesmo com resultado salvo"};
    argparse::option<std::int64_t> resume_run{
        .value = 0, .help = "Substituir execução interrompida pelo ID"};
};

Json select_prompt(const Options &o) {
    const auto raw = read_kg_input(*o.input);
    auto input = parse_json(raw);
    if (input.contains("system_prompt")) {
        if (!o.arm->empty() || *o.structure) {
            throw std::invalid_argument(
                "A linha de kg-prompts já fixa a variante e a estrutura");
        }
        return input;
    }
    const auto arm = o.arm->empty() ? "direct" : *o.arm;
    return page_prompt(input, arm, *o.structure);
}
} // namespace

int main(int argc, char **argv) try {
    const auto o = argparse::parse_or_exit<Options>(argc, argv);
    const bool replay = !o.replay->empty();
    if ((!o.db->empty() && !replay && !*o.execute) ||
        ((*o.force || *o.resume_run) && o.db->empty()) || *o.resume_run < 0 ||
        (*o.force && *o.resume_run)) {
        throw std::invalid_argument(
            "Use --db com --execute ou --replay e, opcionalmente, "
            "--force ou --resume-run ID positivo");
    }
    if (int(*o.execute) + int(*o.dry_run) + int(replay) > 1 ||
        (*o.input == "-" && *o.replay == "-")) {
        throw std::invalid_argument(
            "Modos incompatíveis ou stdin usado duas vezes");
    }
    const ProviderConfig config{.provider = *o.provider,
                                .model = *o.model,
                                .base_url = *o.base_url,
                                .key_env = *o.key_env,
                                .format = *o.format,
                                .reasoning = *o.reasoning,
                                .tier = *o.tier,
                                .max_tokens = *o.max_tokens,
                                .timeout = *o.timeout,
                                .retries = *o.retries};
    auto prompt = select_prompt(o);
    auto out = prepare_run(config, prompt,
                           replay       ? "replay"
                           : *o.execute ? "execute"
                                        : "dry_run");
    return run_single(out, config, *o.db, *o.replay, *o.force, *o.resume_run,
                      evaluate_provider);
} catch (const std::exception &e) {
    std::println(stderr, "kg-extract: {}", e.what());
    return 2;
}
