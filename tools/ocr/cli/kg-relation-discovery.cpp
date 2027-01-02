#!/usr/bin/env -S cxx_execute --package=openssl --package=tiktokencxx --package=libpcre2-8 --package=gradus

import std;
import argparse;
import nlohmann_json;
import pdfocr.ocr.cache_digest;
import pdfocr.ocr.kg_contract;
import pdfocr.ocr.kg_provider;
import pdfocr.ocr.kg_relation_discovery;
import pdfocr.ocr.kg_relation_judge;
import pdfocr.ocr.kg_single;
import pdfocr.ocr.kg_store;
import pdfocr.ocr.kg_stream;

namespace {
using namespace pdfocr::ocr::kg;
using J = nlohmann::json;
using S = std::string;
namespace fs = std::filesystem;
struct Options {
    static constexpr argparse::info argparse_info{
        .description = "E3-C, descobrir relações em posições congeladas. "
                       "Offline por padrão"};
    argparse::positional<S> input{.help = "Registro completo E2 ou E2.1"};
    argparse::option<S> variant{
        .help = "e3-c.1 para descoberta ou j2.4 com --judge"};
    argparse::flag pilot{.help = "Piloto PL010 com 17 pares"};
    argparse::flag affected{.help = "Pares afetados pela revisão E2-R"};
    argparse::option<S> issue{.help = "Restringir a uma questão"};
    argparse::flag reverse{.help = "Trocar os lados dos pares"};
    argparse::option<int> batch{.value = 0,
                                .help = "Selecionar um lote, a partir de 1"};
    argparse::option<int> pairs{.value = 12,
                                .help = "Máximo de pares por lote (1–12)"};
    argparse::option<int> budget{.value = 16000,
                                 .help = "Limite de entrada por lote"};
    argparse::option<S> retry{
        .help = "Relatório E3-C para repetir só os pares inválidos"};
    argparse::option<S> expand{
        .help = "Relatório E3-C para rever INSUFFICIENT_CONTEXT"};
    argparse::option<S> judge{.help =
                                  "Relatório E3-C para julgamento cego J2.3"};
    argparse::option<S> bounds{
        .help = "Relatório de fronteiras v2 para contexto OCR"};
    argparse::option<S> corpus{.value = "teste", .help = "Raiz do OCR"};
    argparse::option<int> margin{.value = 500,
                                 .help = "Tokens vizinhos por lado"};
    argparse::option<S> model{.help = "Modelo de descoberta ou julgamento"};
    argparse::option<S> reasoning{.value = "low",
                                  .help = "Esforço de raciocínio"};
    argparse::option<int> max_tokens{.value = 32384, .help = "Teto de saída"};
    argparse::option<int> timeout{.value = 1800, .help = "Limite em segundos"};
    argparse::option<S> base_url{.help = "Servidor compatível incluindo /v1"};
    argparse::option<S> key_env{.help = "Variável de credencial"};
    argparse::flag dry_run{.help = "Somente planejar e estimar tokens"};
    argparse::option<S> validate{.help = "Resposta JSON local para --batch"};
    argparse::option<S> replay{
        .help = "Envelope chat/completions salvo para --batch"};
    argparse::flag execute{.help = "Enviar pedidos, pode gerar cobrança"};
    argparse::option<S> db{.help = "SQLite obrigatório com --execute"};
    argparse::option<S> stream_dir{.help = "Diretório de logs JSONL"};
    argparse::option<int> limit{
        .value = 0, .help = "Máximo de chamadas novas, zero para todas"};
    argparse::option<std::int64_t> resume_run{
        .value = 0, .help = "Retomar run interrompido com --batch"};
};
J read(const S &path) { return parse_json(read_kg_input(path)); }
} // namespace

int main(int argc, char **argv) try {
    const auto o = argparse::parse_or_exit<Options>(argc, argv);
    const bool judge = !o.judge->empty(), expand = !o.expand->empty(),
               retry = !o.retry->empty(), local = !o.validate->empty(),
               replay = !o.replay->empty();
    const bool enhanced = !o.variant->empty();
    if ((enhanced && *o.variant != (judge ? "j2.4" : "e3-c.1")) ||
        int(judge) + int(expand) + int(retry) > 1 ||
        int(local) + int(replay) + int(*o.dry_run) + int(*o.execute) > 1 ||
        ((local || replay || *o.resume_run) && !*o.batch) || *o.batch < 0 ||
        *o.limit < 0 || *o.margin < 0 || *o.pairs < 1 || *o.pairs > 12 ||
        *o.budget < 1 || *o.resume_run < 0 || (*o.execute && o.db->empty()) ||
        (!*o.execute && (!o.db->empty() || !o.stream_dir->empty() || *o.limit ||
                         *o.resume_run)) ||
        ((expand || judge || enhanced) != !o.bounds->empty()) ||
        ((retry || expand || judge) && (*o.pilot || !o.issue->empty()))) {
        throw std::invalid_argument(
            "Confira modo, contexto, recorte, orçamento e banco");
    }
    const ProviderConfig cfg{
        .provider = o.base_url->empty() ? "openai" : "compatible",
        .model = o.model->empty() ? (judge ? "gpt-6.2-sol" : "gpt-6.3-astra")
                                  : *o.model,
        .base_url = *o.base_url,
        .key_env = *o.key_env,
        .reasoning = *o.reasoning,
        .max_tokens = *o.max_tokens,
        .timeout = *o.timeout,
        .stream = true};
    auto record = read(*o.input);
    auto history = judge    ? read(*o.judge)
                   : expand ? read(*o.expand)
                   : retry  ? read(*o.retry)
                            : J(nullptr);
    auto blocks = (judge || expand || enhanced)
                      ? relation_judge::load_blocks(
                            read(*o.bounds),
                            record.at("prompt").at("work").get<S>(), *o.corpus)
                      : J(nullptr);
    const discovery::Options opt{.pilot = *o.pilot,
                                 .reverse = *o.reverse,
                                 .judge = judge,
                                 .enhanced = enhanced,
                                 .affected = *o.affected,
                                 .budget = std::size_t(*o.budget),
                                 .max_pairs = std::size_t(*o.pairs),
                                 .margin = std::size_t(*o.margin),
                                 .issue = *o.issue,
                                 .follow = judge    ? "judge"
                                           : expand ? "expand"
                                           : retry  ? "retry"
                                                    : ""};
    auto report = discovery::plan(cfg, record, opt, history, blocks);
    auto &batches = report.at("batches");
    if (*o.batch) {
        auto selected = batches.at(*o.batch - 1);
        batches = J::array({selected});
    }
    std::size_t pairs = 0, tokens = 0;
    for (const auto &batch : batches) {
        pairs += batch.at("pairs").get<std::size_t>();
        tokens += batch.at("input_tokens").get<std::size_t>();
    }
    report["mode"] = local        ? "validate"
                     : replay     ? "replay"
                     : *o.execute ? "execute"
                                  : "dry_run";
    report["selected"] = {{"requests", batches.size()},
                          {"pairs", pairs},
                          {"input_tokens", tokens}};
    if (enhanced) {
        std::size_t same = 0;
        for (const auto &batch : batches) {
            for (const auto &ref : batch.at("references")) {
                if (ref.at("ocr_sections").size() == 1) {
                    ++same;
                }
            }
        }
        report["selected"]["single_ocr_section"] = same;
        report["selected"]["multiple_ocr_sections"] = pairs - same;
    }
    if (!*o.execute && !local && !replay) {
        std::println("{}", report.dump());
        return 0;
    }
    std::optional<RunStore> store;
    if (*o.execute) {
        if (!o.stream_dir->empty()) {
            fs::create_directories(*o.stream_dir);
        }
        store.emplace(*o.db, true);
    }
    int calls = 0, code = 0;
    std::map<S, int> counts;
    auto decoder = judge ? relation_judge::evaluate : discovery::evaluate;
    for (auto &batch : batches) {
        const auto &req = batch.at("request");
        J result;
        if (local) {
            auto raw = read_kg_input(*o.validate);
            auto answer = parse_json(raw);
            auto check = judge ? relation_judge::validate(req, answer)
                               : discovery::validate(req, answer);
            result = {
                {"validation", check},
                {"valid", check.at("valid")},
                {"status", check.at("valid") == true ? "valid" : "review"},
                {judge ? "audit" : "discovery", answer},
                {"raw_response", raw}};
        } else if (replay) {
            result = decoder(req, read_kg_input(*o.replay));
        } else {
            batch["mode"] = "execute";
            batch["prompt"] = report.at("prompt");
            const bool limited = *o.limit && calls >= *o.limit;
            std::optional<J> hit;
            if (judge) {
                // Keep the parent on the report. Blind inference depends on
                // the supplied positions, comparisons are rebuilt below.
                batch["prompt"].erase("parent_sha256");
                hit = store->lookup_execution(batch);
                if (*o.resume_run) {
                    if (!hit || hit->at("run_id") != *o.resume_run) {
                        batch["prompt"] = report.at("prompt");
                    }
                    hit.reset();
                } else if (!hit) {
                    hit = store->lookup_legacy_discovery_judge(batch);
                }
            } else if (limited) {
                hit = store->lookup_execution(batch);
            }
            if (limited || (hit && hit->contains("result"))) {
                if (!hit || !hit->contains("result")) {
                    batch["status"] = hit ? "running" : "pending";
                    batch.erase("request");
                    continue;
                }
                batch["cached"] = true;
                batch["run_id"] = hit->at("run_id");
                result = std::move(hit->at("result"));
            } else if (store->reserve(batch, "", false, *o.resume_run)) {
                ++calls;
                auto run = batch.at("run_id").get<std::int64_t>();
                try {
                    std::println(
                        stderr, "{} lote {} · {} · run {} · {} pares",
                        enhanced ? *o.variant : (judge ? "J2.3" : "E3-C"),
                        batch.at("batch").dump(), batch.at("issue").get<S>(),
                        run, batch.at("pairs").dump());
                    auto log = o.stream_dir->empty()
                                   ? ""
                                   : (fs::path(*o.stream_dir) /
                                      std::format("run-{}.jsonl", run))
                                         .string();
                    result = streaming::send(cfg, req, decoder, log);
                    store->finish(run, result);
                } catch (...) {
                    store->fail(run);
                    throw;
                }
            } else {
                result = std::move(batch.at("result"));
                batch.erase("result");
            }
        }
        bool valid = result.at("valid").get<bool>();
        if (!valid) {
            code = 1;
        }
        batch["status"] = result.at("status");
        batch["usage"] = result.value("usage", J(nullptr));
        batch["response_sha256"] =
            pdfocr::ocr::sha256_hex(result.at("raw_response").get<S>());
        batch["validation"] = result.value("validation", J(nullptr));
        if (judge && valid) {
            batch["positions"] = result.at("audit").at("positions");
            batch["comparisons"] =
                discovery::compare(batch, result.at("audit"));
            for (const auto &row : batch.at("comparisons")) {
                ++counts["judged"];
                auto group =
                    row.at("linked_before") == true ? S("prior_") : S("novel_");
                ++counts[group + "pairs"];
                if (row.at("matches").empty() &&
                    !row.at("judgment").at("relations").empty()) {
                    ++counts["judge_only_pairs"];
                }
                for (const auto &match : row.at("matches")) {
                    ++counts["proposed"];
                    ++counts[group + "proposed"];
                    if (match.at("supported") == true) {
                        ++counts[group + "supported"];
                    }
                    if (enhanced) {
                        for (auto field :
                             {"semantic_support", "required_support"}) {
                            if (match.value(field, false)) {
                                ++counts[field];
                            }
                        }
                    }
                    if (!enhanced &&
                        match.at("multiple_in_dimension") == true) {
                        ++counts["single_choice_limit"];
                    }
                    if (match.at("match") == true) {
                        ++counts["predicate_direction_match"];
                    }
                }
            }
        } else if (!judge) {
            const auto &val = batch.at("validation");
            const auto &accepted = val.at("accepted");
            counts["retry"] += int(val.at("retry").size());
            batch["edges"] = discovery::edges(
                batch, accepted, report.at("consolidation_sha256").get<S>());
            for (const auto &decision : accepted) {
                ++counts["accepted"];
                if (decision.contains("context_requests")) {
                    for (const auto &ask : decision.at("context_requests")) {
                        ++counts[ask.at("reason") == "ocr_corruption"
                                     ? "ocr_review"
                                     : "context_requests"];
                    }
                }
                ++counts[decision.at("outcome").get<S>()];
                if (decision.at("outcome") == "LINKED" &&
                    batch.at("references")
                        .at(decision.at("pair_id").get<S>())
                        .at("e2")
                        .empty()) {
                    ++counts["newly_linked_pairs"];
                }
            }
            for (const auto &edge : batch.at("edges")) {
                ++counts["edges"];
                ++counts[edge.at("predicate").get<S>()];
                if (edge.at("matches_e2") == true) {
                    ++counts["matches_e2"];
                }
            }
        }
        batch.erase("request");
    }
    report["summary"] = counts;
    report["new_calls"] = calls;
    std::println("{}", report.dump());
    return code;
} catch (const std::exception &e) {
    std::println(stderr, "kg-relation-discovery: {}", e.what());
    return 2;
}
