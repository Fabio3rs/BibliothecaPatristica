#!/usr/bin/env -S cxx_execute --package=openssl --package=tiktokencxx --package=libpcre2-8 --package=gradus

import std;
import argparse;
import nlohmann_json;
import pdfocr.ocr.kg_contract;
import pdfocr.ocr.kg_provider;
import pdfocr.ocr.kg_single;
import pdfocr.ocr.kg_consolidation;
import pdfocr.ocr.kg_volume;
import pdfocr.ocr.kg_stream;

namespace {
using S = std::string;
struct Options {
    static constexpr argparse::info argparse_info{
        .description = "Consolidação de uma obra, offline por padrão"};
    argparse::positional<S> graph{.help = "JSON de kg-consolidate.cpp"};
    argparse::flag document_voice{
        .help = "E2.1, interpretar a voz no documento local"};
    argparse::flag compact{.help = "E1, omitir citações (padrão E2)"};
    argparse::option<S> topics{.help = "E3, JSON da resposta compacta"};
    argparse::option<S> issue{.help = "E3, ID da questão"};
    argparse::option<S> model{.value = "gpt-6.2-sol", .help = "Modelo"};
    argparse::option<S> base_url{.help = "Servidor compatível incluindo /v1"};
    argparse::option<S> key_env{.help = "Variável de credencial"};
    argparse::option<int> max_tokens{
        .value = pdfocr::ocr::kg::planning::output_tokens,
        .help = "Teto de saída"};
    argparse::option<int> timeout{.value = 600, .help = "Tempo em segundos"};
    argparse::option<S> reasoning{.help = "Esforço de raciocínio"};
    argparse::flag stream{.value = true,
                          .help = "Streaming SSE com progresso (padrão)"};
    argparse::option<S> stream_log{
        .help = "Novo arquivo JSONL para deltas durante --execute"};
    argparse::flag dry_run{.help = "Montar pedido e medir tokens"};
    argparse::flag execute{
        .help = "Enviar pedido ao provedor, pode gerar cobrança"};
    argparse::option<S> validate{.help = "Validar JSON de resposta localmente"};
    argparse::option<S> replay{.help = "Reproduzir envelope ou registro salvo"};
    argparse::option<S> db{.help = "Destino do histórico e cache"};
    argparse::flag force{.help = "Ignorar cache"};
    argparse::option<std::int64_t> resume_run{.value = 0,
                                              .help = "ID interrompido"};
};
} // namespace
int main(int argc, char **argv) try {
    using namespace pdfocr::ocr::kg;
    const auto o = argparse::parse_or_exit<Options>(argc, argv);
    const bool replay = !o.replay->empty(), validate = !o.validate->empty();
    if (int(replay) + int(validate) + int(*o.execute) + int(*o.dry_run) > 1 ||
        (!o.stream_log->empty() && (!*o.execute || !*o.stream)) ||
        (!o.db->empty() && !replay && !*o.execute) ||
        ((*o.force || *o.resume_run) && o.db->empty()) || *o.resume_run < 0 ||
        (*o.force && *o.resume_run) || o.topics->empty() != o.issue->empty() ||
        (*o.graph == "-") + (*o.topics == "-") + (*o.validate == "-") +
                (*o.replay == "-") >
            1) {
        throw std::invalid_argument("Confira modos, entradas, questão e banco");
    }
    const ProviderConfig config{.provider = o.base_url->empty() ? "openai"
                                                                : "compatible",
                                .model = *o.model,
                                .base_url = *o.base_url,
                                .key_env = *o.key_env,
                                .reasoning = *o.reasoning,
                                .max_tokens = *o.max_tokens,
                                .timeout = *o.timeout,
                                .stream = *o.stream};
    const auto graph = parse_json(read_kg_input(*o.graph));
    const auto topics = o.topics->empty()
                            ? nlohmann::json(nullptr)
                            : parse_json(read_kg_input(*o.topics));
    auto out = consolidation::prepare(config, graph, *o.compact,
                                      replay       ? "replay"
                                      : *o.execute ? "execute"
                                                   : "dry_run",
                                      topics, *o.issue, *o.document_voice);
    if (validate) {
        const auto report = consolidation::validate(
            out.at("request"), parse_json(read_kg_input(*o.validate)));
        std::println("{}", report.dump());
        return report.at("valid").get<bool>() ? 0 : 1;
    }
    auto send = [&](const ProviderConfig &c, const nlohmann::json &request,
                    const ChatDecoder &decode) {
        if (!c.stream) {
            return send_sdk_chat(c, request, decode);
        }
        return streaming::send(c, request, decode, *o.stream_log);
    };
    return run_single(out, config, *o.db, *o.replay, *o.force, *o.resume_run,
                      consolidation::evaluate, send);
} catch (const std::exception &e) {
    std::println(stderr, "kg-consolidation: {}", e.what());
    return 2;
}
