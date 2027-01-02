#!/usr/bin/env -S cxx_execute --package=openssl

import std;
import argparse;
import nlohmann_json;
import pdfocr.ocr.kg_contract;
import pdfocr.ocr.kg_index_v2;
import pdfocr.ocr.kg_latin;
import pdfocr.ocr.kg_scripture;
import pdfocr.ocr.kg_provider;
import pdfocr.ocr.kg_single;
import pdfocr.ocr.kg_store;

namespace {
using S = std::string;
struct Options {
    static constexpr argparse::info argparse_info{
        .description = "Índice com âncoras de uma obra. Sem rede por padrão."};
    argparse::positional<S> database{.help = "Banco de kg-work (leitura)"};
    argparse::option<std::int64_t> run{.value = 0,
                                       .help = "ID da extração de obra"};
    argparse::option<S> focus{
        .help = "IDs de argumentos separados por vírgula (padrão todos)"};
    argparse::option<S> boundaries{
        .help = "Relatório de kg-boundaries --cross-check"};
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
    argparse::option<S> scripture_dir{.value = "data",
                                      .help =
                                          "Diretório dos bancos de citações, "
                                          "menções e versículos (--reconcile)"};
    argparse::flag reconcile{.help = "Avaliar recuperação de âncoras e flexões "
                                     "latinas, mantendo o relatório estrito"};
    argparse::flag wordswasm{
        .help =
            "Sugerir flexões latinas com wordswasm local (somente revisão)"};
    argparse::option<S> validate{
        .help = "Conferir resposta JSON kg-work-index-v2 sem rede"};
    argparse::option<S> replay{
        .help = "Reproduzir envelope ou registro salvo sem rede"};
    argparse::option<S> db{.help = "Banco de destino para histórico e cache"};
    argparse::flag force{.help = "Ignorar cache"};
    argparse::option<std::int64_t> resume_run{
        .value = 0, .help = "ID interrompido no banco de destino"};
};
} // namespace
int main(int argc, char **argv) try {
    using namespace pdfocr::ocr::kg;
    const auto o = argparse::parse_or_exit<Options>(argc, argv);
    const bool replay = !o.replay->empty(), validate = !o.validate->empty();
    if (*o.run <= 0 ||
        int(replay) + int(validate) + int(*o.execute) + int(*o.dry_run) > 1 ||
        (!o.db->empty() && !replay && !*o.execute) ||
        ((*o.force || *o.resume_run) && o.db->empty()) || *o.resume_run < 0 ||
        (*o.force && *o.resume_run) ||
        (*o.boundaries == "-" && (*o.replay == "-" || *o.validate == "-"))) {
        throw std::invalid_argument(
            "Confira --run, os modos de execução e o banco de destino");
    }
    const ProviderConfig config{.provider = o.base_url->empty() ? "openai"
                                                                : "compatible",
                                .model = validate ? "offline" : *o.model,
                                .base_url = *o.base_url,
                                .key_env = *o.key_env,
                                .format = *o.format,
                                .reasoning = *o.reasoning,
                                .max_tokens = *o.max_tokens,
                                .timeout = *o.timeout};
    std::vector<S> focus;
    for (const auto part : std::views::split(*o.focus, ',')) {
        focus.emplace_back(part.begin(), part.end());
    }
    const auto bounds = o.boundaries->empty()
                            ? nlohmann::json(nullptr)
                            : parse_json(read_kg_input(*o.boundaries));
    const auto record = RunStore(*o.database, false).record(*o.run);
    auto out = index_v2::prepare(config, record, bounds, focus,
                                 replay       ? "replay"
                                 : *o.execute ? "execute"
                                              : "dry_run");
    auto annotate = [&](nlohmann::json &report, const nlohmann::json &answer) {
        if ((!*o.wordswasm && !*o.reconcile) || !report.contains("anchors")) {
            return;
        }
        const bool truncated = report.value("truncated", false);
        try {
            // Older cache entries predate verified missing-term ranges.
            if (report.at("anchors").contains("missing_terms")) {
                report["latin"] =
                    latin::analyze(report.at("anchors").at("missing_terms"));
            } else {
                auto fresh =
                    index_v2::validate(out.at("request"), answer, truncated);
                report["latin"] =
                    latin::analyze(fresh.at("anchors").at("missing_terms"));
            }
        } catch (const std::exception &e) {
            std::println(stderr, "kg-index-v2: wordswasm: {}", e.what());
            report["latin"] = {{"error", e.what()}, {"review_required", true}};
        }
        if (*o.reconcile) {
            report["reconciliation"] = index_v2::validate(
                out.at("request"), answer, truncated, &report.at("latin"));
            auto &checked = report.at("reconciliation");
            if (checked.contains("scripture")) {
                auto &scripture_report = checked.at("scripture");
                try {
                    scripture::enrich(scripture_report, bounds,
                                      *o.scripture_dir);
                } catch (const std::exception &e) {
                    scripture_report["database_error"] = e.what();
                    std::println(stderr, "kg-index-v2: scripture: {}",
                                 e.what());
                }
            }
        }
    };
    if (validate) {
        const auto answer = parse_json(read_kg_input(*o.validate));
        auto result = index_v2::validate(out.at("request"), answer);
        annotate(result, answer);
        std::println("{}", result.dump());
        return result.at("valid").get<bool>() ? 0 : 1;
    }
    auto annotate_result = [&](nlohmann::json &result) {
        if (result.contains("index") && result.contains("validation")) {
            annotate(result.at("validation"), result.at("index"));
        }
    };
    return run_single(out, config, *o.db, *o.replay, *o.force, *o.resume_run,
                      index_v2::evaluate, send_sdk_chat, annotate_result);
} catch (const std::exception &e) {
    std::println(stderr, "kg-index-v2: {}", e.what());
    return 2;
}
