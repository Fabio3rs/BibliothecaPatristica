#!/usr/bin/env -S cxx_execute --package=openssl

import std;
import argparse;
import nlohmann_json;
import pdfocr.ocr.kg_contract;
import pdfocr.ocr.kg_anchors;
import pdfocr.ocr.kg_provider;
import pdfocr.ocr.kg_single;

namespace {
using S = std::string;
struct Options {
    static constexpr argparse::info argparse_info{
        .description = "POC de âncoras literais kg-anchors-v1"};
    argparse::positional<S> source{
        .help = "Registro JSON de kg-index (somente leitura)"};
    argparse::flag benchmark{.help = "Medir unicidade no OCR sem rede"};
    argparse::flag simulate{.help = "Gerar controle com citações existentes"};
    argparse::option<S> model{.help = "Modelo do indexador"};
    argparse::option<S> base_url{.help = "Servidor compatível incluindo /v1"};
    argparse::option<S> key_env{.help = "Variável de credencial"};
    argparse::option<S> format{.value = "schema",
                               .help = "schema, json ou none"};
    argparse::option<int> max_tokens{.value = 16384, .help = "Limite de saída"};
    argparse::option<int> timeout{.value = 300, .help = "Tempo em segundos"};
    argparse::option<S> reasoning{.help = "reasoning_effort"};
    argparse::flag dry_run{.help = "Preparar o pedido (padrão)"};
    argparse::flag execute{.help = "Enviar ao provedor, possivelmente pago"};
    argparse::option<S> validate{
        .help = "Conferir resposta JSON kg-anchors-v1 sem rede"};
    argparse::option<S> replay{
        .help = "Reproduzir envelope ou registro salvo sem rede"};
};
} // namespace
int main(int argc, char **argv) try {
    using namespace pdfocr::ocr::kg;
    const auto o = argparse::parse_or_exit<Options>(argc, argv);
    const bool replay = !o.replay->empty(), validate = !o.validate->empty();
    if (int(replay) + int(validate) + int(*o.benchmark) + int(*o.simulate) +
                int(*o.execute) + int(*o.dry_run) >
            1 ||
        (*o.source == "-" && (*o.validate == "-" || *o.replay == "-"))) {
        throw std::invalid_argument("Use apenas um modo e uma entrada stdin");
    }
    const anchors::Experiment experiment(parse_json(read_kg_input(*o.source)));
    if (*o.simulate) {
        std::println("{}", experiment.simulate().dump());
        return 0;
    }
    if (*o.benchmark) {
        std::println("{}", experiment.benchmark().dump());
        return 0;
    }
    if (validate) {
        auto report =
            experiment.validate(parse_json(read_kg_input(*o.validate)));
        std::println("{}", report.dump());
        return report.at("valid").get<bool>() ? 0 : 1;
    }
    const ProviderConfig config{.provider = o.base_url->empty() ? "openai"
                                                                : "compatible",
                                .model = *o.model,
                                .base_url = *o.base_url,
                                .key_env = *o.key_env,
                                .format = *o.format,
                                .reasoning = *o.reasoning,
                                .max_tokens = *o.max_tokens,
                                .timeout = *o.timeout};
    auto out = experiment.prepare(config, replay       ? "replay"
                                          : *o.execute ? "execute"
                                                       : "dry_run");
    auto decode = [&](const anchors::J &request, const S &raw) {
        return decode_chat(request, raw, "anchors",
                           [&](const anchors::J &answer, bool truncated) {
                               return experiment.validate(answer, truncated);
                           });
    };
    return run_single(out, config, "", *o.replay, false, 0, decode,
                      send_sdk_chat);
} catch (const std::exception &e) {
    std::println(stderr, "kg-anchors: {}", e.what());
    return 2;
}
