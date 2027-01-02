#!/usr/bin/env -S cxx_execute --package=openssl

import std;
import argparse;
import pdfocr.ocr.kg_contract;
import pdfocr.ocr.kg_provider;
import pdfocr.ocr.kg_single;
import pdfocr.ocr.kg_spans;
import pdfocr.ocr.kg_work;

namespace {
using S = std::string;
namespace fs = std::filesystem;
struct Options {
    static constexpr argparse::info argparse_info{
        .description = "Playground de KG por obra. Sem --execute, nenhuma "
                       "chamada de rede."};
    argparse::positional<S> input{.help = "Manifesto ou XML com --inspect"};
    argparse::flag inspect{.help =
                               "Listar blocos preparados de uma página XML"};
    argparse::option<S> corpus{.value = "teste",
                               .help = "Raiz dos volumes OCR"};
    argparse::option<S> section{.value = "all",
                                .help = "Alvo da extração, por exemplo s2"};
    argparse::flag isolated{.help = "Restringir também a leitura à seção alvo"};
    argparse::option<S> model{.help = "Identificador do modelo"};
    argparse::option<S> base_url{
        .help = "Base de servidor compatível incluindo /v1"};
    argparse::option<S> key_env{
        .help = "Variável de credencial (OpenAI usa OPENAI_API_KEY)"};
    argparse::option<S> format{.value = "schema",
                               .help = "schema, json ou none (Ollama Cloud)"};
    argparse::option<int> max_tokens{.value = 8192, .help = "Limite de saída"};
    argparse::option<int> timeout{.value = 300,
                                  .help = "Segundos para a chamada"};
    argparse::option<S> reasoning{.help = "reasoning_effort"};
    argparse::flag dry_run{.help = "Preparar a requisição (padrão)"};
    argparse::flag execute{.help = "Enviar ao SDK OpenAI, possivelmente pago"};
    argparse::option<S> replay{
        .help = "Validar envelope ou registro salvo sem rede"};
    argparse::option<S> db{.help = "Banco SQLite para histórico e cache"};
    argparse::flag force{.help = "Executar novamente mesmo com cache"};
    argparse::option<std::int64_t> resume_run{
        .value = 0, .help = "Retomar execução interrompida"};
};
} // namespace

int main(int argc, char **argv) try {
    using namespace pdfocr::ocr::kg;
    const auto o = argparse::parse_or_exit<Options>(argc, argv);
    const bool replay = !o.replay->empty();
    if (int(replay) + int(*o.execute) + int(*o.dry_run) + int(*o.inspect) > 1 ||
        (*o.input == "-" && *o.replay == "-") ||
        (!o.db->empty() && !replay && !*o.execute) ||
        ((*o.force || *o.resume_run) && o.db->empty()) || *o.resume_run < 0 ||
        (*o.force && *o.resume_run)) {
        throw std::invalid_argument(
            "Modos incompatíveis ou configuração inválida do histórico");
    }
    const auto raw = read_kg_input(*o.input);
    if (*o.inspect) {
        for (const auto &block : work_blocks(raw)) {
            std::println("{}", block.dump());
        }
        return 0;
    }
    const auto manifest = parse_json(raw);
    std::map<std::size_t, fs::path> paths;
    const auto read_page = [&](std::size_t n) {
        if (paths.empty()) {
            const auto dir =
                fs::path(*o.corpus) / manifest.at("volume").get<S>() / "text";
            const std::regex page(R"(^.*-([0-9]+)\.txt$)");
            for (const auto &entry : fs::directory_iterator(dir)) {
                const auto file = entry.path().filename().string();
                std::smatch m;
                if (std::regex_match(file, m, page) &&
                    !paths.emplace(std::stoull(m[1]), entry.path()).second) {
                    throw std::invalid_argument(
                        "Número de página duplicado em " + dir.string());
                }
            }
        }
        if (!paths.contains(n)) {
            throw std::invalid_argument(std::format("Página {} ausente", n));
        }
        return read_kg_input(paths.at(n).string());
    };
    const ProviderConfig config{.provider = o.base_url->empty() ? "openai"
                                                                : "compatible",
                                .model = *o.model,
                                .base_url = *o.base_url,
                                .key_env = *o.key_env,
                                .format = *o.format,
                                .reasoning = *o.reasoning,
                                .max_tokens = *o.max_tokens,
                                .timeout = *o.timeout};
    auto out =
        prepare_work(config, manifest, read_page, *o.section, *o.isolated,
                     replay       ? "replay"
                     : *o.execute ? "execute"
                                  : "dry_run");
    return run_single(out, config, *o.db, *o.replay, *o.force, *o.resume_run,
                      evaluate_work, send_sdk_chat);
} catch (const std::exception &e) {
    std::println(stderr, "kg-work: {}", e.what());
    return 2;
}
