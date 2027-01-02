#!/usr/bin/env -S cxx_execute --package=openssl

import std;
import argparse;
import nlohmann_json;
import pdfocr.ocr.kg_provider;
import pdfocr.ocr.kg_judge;
import pdfocr.ocr.kg_single;
import pdfocr.ocr.kg_store;

namespace {
using String = std::string;
struct Options {
    static constexpr argparse::info argparse_info{
        .description =
            "Avalia uma extração salva. O padrão é prévia sem rede."};
    argparse::positional<String> database{.help = "Banco SQLite de kg-extract"};
    argparse::option<std::int64_t> run{.value = 0,
                                       .help = "ID da extração a avaliar"};
    argparse::flag history{.help = "Listar pareceres da extração sem enviar"};
    argparse::option<String> model{.help = "Identificador do modelo"};
    argparse::option<String> provider{.value = "ollama",
                                      .help = "ollama, openai ou compatible"};
    argparse::option<String> base_url{
        .help = "URL raiz Ollama ou base compatível incluindo /v1"};
    argparse::option<String> key_env{
        .help =
            "Nome da variável da chave (OpenAI usa OPENAI_API_KEY por padrão)"};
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
    argparse::flag force{.help = "Nova execução mesmo com resultado salvo"};
    argparse::option<std::int64_t> resume_run{
        .value = 0, .help = "Substituir execução interrompida pelo ID"};
};

} // namespace
int main(int argc, char **argv) try {
    using namespace pdfocr::ocr::kg;
    const auto o = argparse::parse_or_exit<Options>(argc, argv);
    const bool replay = !o.replay->empty();
    if (*o.run <= 0 || *o.resume_run < 0 || (*o.force && *o.resume_run) ||
        ((!*o.execute && !replay) && (*o.force || *o.resume_run)) ||
        int(*o.execute) + int(replay) + int(*o.dry_run) + int(*o.history) > 1) {
        throw std::invalid_argument(
            "Informe --run ID positivo e um único modo");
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
    RunStore db(*o.database, false);
    if (*o.history) {
        db.judgments(std::cout, *o.run);
        return 0;
    }
    auto out = prepare_judgment(config, db.record(*o.run),
                                replay       ? "replay"
                                : *o.execute ? "execute"
                                             : "dry_run");
    return run_single(out, config, *o.database, *o.replay, *o.force,
                      *o.resume_run, evaluate_judgment);
} catch (const std::exception &e) {
    std::println(stderr, "kg-judge: {}", e.what());
    return 2;
}
