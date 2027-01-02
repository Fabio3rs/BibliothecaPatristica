#!/usr/bin/env -S cxx_execute --package=openssl --package=tiktokencxx --package=libpcre2-8 --package=gradus

import std;
import argparse;
import nlohmann_json;
import pdfocr.ocr.cache_digest;
import pdfocr.ocr.kg_contract;
import pdfocr.ocr.kg_position_review;
import pdfocr.ocr.kg_provider;
import pdfocr.ocr.kg_relation_judge;
import pdfocr.ocr.kg_single;
import pdfocr.ocr.kg_store;
import pdfocr.ocr.kg_stream;

namespace {
using namespace pdfocr::ocr::kg;
using S = std::string;
using J = nlohmann::json;
struct Options {
    static constexpr argparse::info argparse_info{
        .description =
            "E2-R · revisar posições individuais com OCR. Offline por padrão"};
    argparse::positional<S> input{.help = "Registro E2 completo"};
    argparse::option<S> merged{.help = "Diagnósticos do E3-M"};
    argparse::option<S> reference{
        .help = "E2 low usado pelo E3-M ao alinhar com medium"};
    argparse::option<S> alignment{
        .help = "Alinhamento low/medium com posições completas"};
    argparse::option<S> positions{
        .help = "IDs separados por vírgula, inclusive controles"};
    argparse::flag diagnose{.help = "Somente fila e impacto"};
    argparse::option<S> bounds{.help = "Fronteiras v2"};
    argparse::option<S> corpus{.value = "teste", .help = "Raiz do corpus"};
    argparse::option<int> margin{.value = 1000,
                                 .help = "Tokens vizinhos por lado"};
    argparse::option<int> budget{.value = 16000,
                                 .help = "Teto de entrada por posição"};
    argparse::option<S> model{.value = "gpt-6.3-astra", .help = "Modelo"};
    argparse::option<S> reasoning{.value = "medium", .help = "Esforço"};
    argparse::option<int> max_tokens{.value = 8192, .help = "Teto de saída"};
    argparse::option<int> timeout{.value = 1800, .help = "Segundos"};
    argparse::option<S> key_env{.help = "Variável da chave"};
    argparse::flag dry_run{.help = "Preparar pedidos locais"};
    argparse::option<S> validate{.help =
                                     "Resposta JSON local para uma posição"};
    argparse::option<S> replay{.help = "Envelope salvo para uma posição"};
    argparse::option<S> approve{
        .help = "Gerar E2 derivado das propostas indicadas por --positions"};
    argparse::flag execute{.help = "Enviar pedidos, pode gerar cobrança"};
    argparse::option<S> db{.help = "Histórico SQLite"};
    argparse::option<S> stream_dir{.help = "Diretório de logs JSONL"};
    argparse::option<std::int64_t> resume_run{
        .value = 0, .help = "Retomar execução interrompida de uma posição"};
};
J read(const S &p) { return parse_json(read_kg_input(p)); }
J optional_file(const S &p) { return p.empty() ? J(nullptr) : read(p); }
} // namespace

int main(int argc, char **argv) try {
    auto o = argparse::parse_or_exit<Options>(argc, argv);
    bool local = !o.validate->empty(), replay = !o.replay->empty(),
         approve = !o.approve->empty();
    std::set<S> ids;
    if (!o.positions->empty()) {
        for (auto part : *o.positions | std::views::split(',')) {
            S id(part.begin(), part.end());
            if (id.empty() || !ids.insert(id).second) {
                throw std::invalid_argument("ID vazio ou repetido");
            }
        }
    }
    if (int(local) + int(replay) + int(approve) + int(*o.diagnose) +
                int(*o.dry_run) + int(*o.execute) >
            1 ||
        (*o.execute && o.db->empty()) ||
        (!*o.execute &&
         (!o.db->empty() || !o.stream_dir->empty() || *o.resume_run)) ||
        ((local || replay || *o.resume_run) && ids.size() != 1) ||
        (approve && ids.empty()) || (!*o.diagnose && o.bounds->empty()) ||
        *o.resume_run < 0 || *o.margin < 0 || *o.budget < 1 ||
        *o.max_tokens < 1 || *o.timeout < 1) {
        throw std::invalid_argument(
            "Confira modo, --positions, --bounds, limites e banco");
    }
    auto record = read(*o.input);
    auto queue = position_review::diagnose(record, optional_file(*o.merged),
                                           optional_file(*o.reference),
                                           optional_file(*o.alignment), ids);
    if (*o.diagnose) {
        std::println("{}", queue.dump());
        return 0;
    }
    const ProviderConfig cfg{.provider = "openai",
                             .model = *o.model,
                             .key_env = *o.key_env,
                             .reasoning = *o.reasoning,
                             .max_tokens = *o.max_tokens,
                             .timeout = *o.timeout,
                             .stream = true};
    auto blocks = relation_judge::load_blocks(
        read(*o.bounds), queue.at("work").get<S>(), *o.corpus);
    auto report = position_review::plan(cfg, record, std::move(queue), blocks,
                                        *o.margin, *o.budget);
    if (approve) {
        std::println(
            "{}",
            position_review::approve(record, report, read(*o.approve)).dump());
        return 0;
    }
    report["mode"] = local        ? "validate"
                     : replay     ? "replay"
                     : *o.execute ? "execute"
                                  : "dry_run";
    report["model"] = *o.model;
    report["reasoning"] = *o.reasoning;
    if (!*o.execute && !local && !replay) {
        std::println("{}", report.dump());
        return 0;
    }
    std::optional<RunStore> store;
    if (*o.execute) {
        store.emplace(*o.db, true);
        if (!o.stream_dir->empty()) {
            std::filesystem::create_directories(*o.stream_dir);
        }
    }
    std::map<S, int> counts;
    int calls = 0, code = 0;
    for (auto &batch : report.at("batches")) {
        const auto &req = batch.at("request");
        J result;
        if (local) {
            auto answer = read(*o.validate);
            auto validation = position_review::validate(req, answer);
            result = {{"review", answer},
                      {"validation", validation},
                      {"valid", validation.at("valid")},
                      {"status",
                       validation.at("valid") == true ? "valid" : "review"}};
        } else if (replay) {
            result = position_review::evaluate(req, read_kg_input(*o.replay));
        } else {
            batch["mode"] = "execute";
            if (store->reserve(batch, "", false, *o.resume_run)) {
                ++calls;
                auto run = batch.at("run_id").get<std::int64_t>();
                try {
                    std::println(stderr, "E2-R · {} · run {}",
                                 batch.at("position_id").get<S>(), run);
                    auto log = o.stream_dir->empty()
                                   ? ""
                                   : (std::filesystem::path(*o.stream_dir) /
                                      std::format("run-{}.jsonl", run))
                                         .string();
                    result = streaming::send(cfg, req,
                                             position_review::evaluate, log);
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
        batch["status"] = result.at("status");
        batch["usage"] = result.value("usage", J(nullptr));
        batch["validation"] = result.value("validation", J(nullptr));
        if (result.contains("review")) {
            batch["review"] = result.at("review");
            batch["review_sha256"] =
                pdfocr::ocr::sha256_hex(result.at("review").dump());
        }
        if (result.at("valid") == true) {
            ++counts[result.at("review").at("decision").get<S>()];
        } else {
            ++counts["invalid"];
            code = 1;
        }
        batch.erase("request");
    }
    report["new_calls"] = calls;
    report["summary"] = counts;
    std::println("{}", report.dump());
    return code;
} catch (const std::exception &e) {
    std::println(stderr, "kg-position-review: {}", e.what());
    return 2;
}
