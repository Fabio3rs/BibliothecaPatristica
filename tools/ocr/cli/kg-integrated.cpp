#!/usr/bin/env -S cxx_execute --package=openssl --package=tiktokencxx --package=libpcre2-8 --package=gradus

import std;
import argparse;
import nlohmann_json;
import pdfocr.ocr.kg_contract;
import pdfocr.ocr.kg_provider;
import pdfocr.ocr.kg_single;
import pdfocr.ocr.kg_integrated;
import pdfocr.ocr.kg_boundaries;
import pdfocr.ocr.kg_spans;
import pdfocr.ocr.kg_summaries;
import pdfocr.ocr.kg_stream;

namespace {
using namespace pdfocr::ocr::kg;
using S = std::string;
using J = nlohmann::json;
struct Options {
    static constexpr argparse::info argparse_info{
        .description = "E4 por recorte, offline por padrão"};
    argparse::positional<S> bounds{.help = "Relatório kg-boundaries-v2"};
    argparse::option<S> variant{
        .help = "e4-a (OCR), e4-b (OCR + v2), e4-c (temas v2)"};
    argparse::flag cross_issue{
        .help = "Permitir relações entre questões com conceito comum (A/B)"};
    argparse::option<S> work{.value = "PL010_fragmenta_historica",
                             .help = "Chave da obra"};
    argparse::option<int> start_span{
        .value = 0, .help = "Primeiro trecho, a partir de zero"};
    argparse::option<int> spans{.value = 113,
                                .help = "Quantidade de trechos do manifesto"};
    argparse::option<S> corpus{.value = "teste", .help = "Raiz do OCR"};
    argparse::option<std::int64_t> run{.value = 22,
                                       .help = "Run v2 fixo para B e C"};
    argparse::option<S> index{.value = "data/patristic_indices.db",
                              .help = "Índice bibliográfico"};
    argparse::option<S> summaries{.value = "data/patristica_resumos.db",
                                  .help = "Banco v2"};
    argparse::option<S> history{.value = "data/ocr_versions.db",
                                .help = "Histórico OCR"};
    argparse::option<S> model{.value = "gpt-6.3-astra", .help = "Modelo"};
    argparse::option<S> reasoning{.value = "medium",
                                  .help = "Esforço de raciocínio"};
    argparse::option<int> max_tokens{.value = 128000, .help = "Teto de saída"};
    argparse::option<int> timeout{.value = 1800, .help = "Segundos por pedido"};
    argparse::option<S> base_url{.help = "Servidor compatível incluindo /v1"};
    argparse::option<S> key_env{.help = "Variável de credencial"};
    argparse::flag stream{.value = true, .help = "Streaming SSE com progresso"};
    argparse::option<S> stream_log{.help = "Novo arquivo JSONL de deltas"};
    argparse::flag dry_run{.help = "Planejar e contar tokens"};
    argparse::flag execute{.help = "Enviar ao provedor, pode gerar cobrança"};
    argparse::option<S> validate{.help = "Validar grafo JSON local"};
    argparse::option<S> replay{.help = "Reproduzir envelope ou registro local"};
    argparse::option<S> db{.help =
                               "Histórico SQLite obrigatório com --execute"};
    argparse::flag force{.help = "Ignorar cache"};
    argparse::option<std::int64_t> resume_run{
        .value = 0, .help = "Retomar execução interrompida"};
};

J plan(const Options &o, const ProviderConfig &cfg, const S &mode) {
    const auto bounds = parse_json(read_kg_input(*o.bounds));
    const auto &works = bounds.at("works");
    const auto it = std::ranges::find_if(
        works, [&](const J &w) { return w.at("work_key") == *o.work; });
    if (bounds.at("schema_version") != "kg-boundaries-v2" ||
        it == works.end() || it->at("status") != "candidate" ||
        !it->at("blockers").empty()) {
        throw std::invalid_argument(
            "Obra ausente ou bloqueada no relatório v2");
    }
    auto manifest = it->at("manifest");
    auto &spans = manifest.at("spans");
    const auto volume = bounds.at("volume").get<S>();
    if (manifest.at("work_key") != *o.work || manifest.at("volume") != volume ||
        *o.start_span < 0 || *o.spans < 1 ||
        std::size_t(*o.start_span) + *o.spans > spans.size()) {
        throw std::invalid_argument(
            "Recorte incompatível com o manifesto da obra");
    }
    spans.erase(spans.begin() + *o.start_span + *o.spans, spans.end());
    spans.erase(spans.begin(), spans.begin() + *o.start_span);
    BoundaryVolume input(volume, *o.corpus);
    std::optional<SummarySources> sources;
    if (*o.variant != "e4-a") {
        sources.emplace(*o.index, *o.summaries, *o.history);
    }
    J pages = J::object();
    auto blocks = delimit_work(manifest, [&](std::size_t page) {
        if (!std::in_range<int>(page)) {
            throw std::invalid_argument("Número de página inválido");
        }
        auto xml = input.read(static_cast<int>(page));
        if (sources) {
            pages[std::to_string(page)] =
                sources->page(volume, static_cast<int>(page), *o.run, xml);
        }
        return xml;
    });
    return integrated::prepare(cfg, mode, *o.variant, manifest,
                               std::move(blocks), pages, *o.cross_issue);
}
} // namespace
int main(int argc, char **argv) try {
    using namespace pdfocr::ocr::kg;
    const auto o = argparse::parse_or_exit<Options>(argc, argv);
    const bool replay = !o.replay->empty(), validate = !o.validate->empty();
    if ((*o.variant != "e4-a" && *o.variant != "e4-b" &&
         *o.variant != "e4-c") ||
        (*o.variant != "e4-a" && *o.run <= 0) ||
        int(replay) + int(validate) + int(*o.execute) + int(*o.dry_run) > 1 ||
        (!o.stream_log->empty() && (!*o.execute || !*o.stream)) ||
        (*o.execute && o.db->empty()) ||
        (!o.db->empty() && !replay && !*o.execute) ||
        ((*o.force || *o.resume_run) && o.db->empty()) || *o.resume_run < 0 ||
        (*o.force && *o.resume_run) ||
        (*o.bounds == "-" && (*o.validate == "-" || *o.replay == "-"))) {
        throw std::invalid_argument("Confira --variant, --run, modos e --db");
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
    auto out = plan(o, config,
                    replay       ? "replay"
                    : *o.execute ? "execute"
                                 : "dry_run");
    if (validate) {
        const auto report =
            integrated::validate(out, parse_json(read_kg_input(*o.validate)));
        std::println("{}", report.dump());
        return report.at("valid").get<bool>() ? 0 : 1;
    }
    auto decoder = [&](const J &req, const S &raw) {
        return decode_chat(
            req, raw, "graph", [&](const J &graph, bool truncated) {
                return integrated::validate(out, graph, truncated);
            });
    };
    auto send = [&](const ProviderConfig &cfg, const J &request,
                    const ChatDecoder &decode) {
        if (!cfg.stream) {
            return send_sdk_chat(cfg, request, decode);
        }
        return streaming::send(cfg, request, decode, *o.stream_log);
    };
    auto refresh = [&](J &result) {
        if (out.value("cached", false) && result.contains("graph") &&
            result.value("finish_reason", S{}) == "stop") {
            result["validation"] =
                integrated::validate(out, result.at("graph"));
            result["valid"] = result.at("validation").at("valid");
            result["status"] = result.at("valid") == true ? "valid" : "review";
        }
    };
    return run_single(out, config, *o.db, *o.replay, *o.force, *o.resume_run,
                      decoder, send, refresh);
} catch (const std::exception &e) {
    std::println(stderr, "kg-integrated: {}", e.what());
    return 2;
}
