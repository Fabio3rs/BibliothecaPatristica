#!/usr/bin/env -S cxx_execute --package=openssl --package=tiktokencxx --package=libpcre2-8 --package=gradus

import std;
import argparse;
import nlohmann_json;
import pdfocr.ocr.kg_contract;
import pdfocr.ocr.kg_provider;
import pdfocr.ocr.kg_relation_judge;
import pdfocr.ocr.kg_single;
import pdfocr.ocr.kg_spans;
import pdfocr.ocr.kg_store;
import pdfocr.ocr.kg_stream;

namespace {
using namespace pdfocr::ocr::kg;
using J = nlohmann::json;
using S = std::string;
namespace fs = std::filesystem;
struct Options {
    static constexpr argparse::info argparse_info{
        .description = "Juiz cego por questão, offline por padrão"};
    argparse::positional<S> previous{.help = "Registro completo E2 anterior"};
    argparse::positional<S> current{.help = "Registro completo E2 revisado"};
    argparse::positional<S> boundaries{.help = "Relatório de fronteiras v2"};
    argparse::option<S> corpus{.value = "teste", .help = "Raiz do OCR"};
    argparse::option<S> manual{.help = "Plano com pares de referência"};
    argparse::option<S> controls{.help = "Arquivo JSON de pares de controle"};
    argparse::option<S> variant{.value = "j2",
                                .help = "j2, j2.1, j2.2 ou j2.3"};
    argparse::option<S> voice_pilot{.help =
                                        "J2.3, selecionar lotes com posições "
                                        "recusadas no relatório completo J2.2"};
    argparse::option<S> replay{
        .help = "Reavaliar offline o relatório completo J2.2"};
    argparse::flag reverse{.help = "Inverter esquerda e direita"};
    argparse::option<int> margin{.value = 500,
                                 .help = "Tokens adjacentes por lado"};
    argparse::option<int> budget{.value = 16000,
                                 .help = "Orçamento de entrada por chamada"};
    argparse::option<int> batch{.value = 0,
                                .help = "Número de lote, começando em 1"};
    argparse::flag dry_run{.help = "Somente preparar pedidos"};
    argparse::flag execute{
        .help = "Enviar os pedidos selecionados, pode gerar cobrança"};
    argparse::option<S> validate{
        .help = "Resposta JSON de um lote para validar offline"};
    argparse::option<S> db{.help = "Banco SQLite de destino para execução"};
    argparse::option<int> limit{
        .value = 0, .help = "Número máximo de chamadas novas (0 para todas)"};
    argparse::option<S> model{.value = "gpt-6.2-sol", .help = "Modelo do juiz"};
    argparse::option<S> base_url{.help = "URL compatível com /v1"};
    argparse::option<S> key_env{.help = "Nome da variável de credencial"};
    argparse::option<S> reasoning{.value = "low",
                                  .help = "Esforço de raciocínio"};
    argparse::option<int> max_tokens{.value = 16384,
                                     .help = "Teto de saída por chamada"};
    argparse::option<int> timeout{.value = 900,
                                  .help = "Tempo limite em segundos"};
    argparse::option<S> stream_dir{
        .help = "Diretório para logs JSONL por execução"};
};
J read(const S &path) { return parse_json(read_kg_input(path)); }
} // namespace
int main(int argc, char **argv) try {
    const auto o = argparse::parse_or_exit<Options>(argc, argv);
    const bool validate = !o.validate->empty();
    const bool pilot = !o.voice_pilot->empty(), replay = !o.replay->empty();
    if ((pilot && *o.variant != "j2.3") ||
        (replay &&
         (*o.variant != "j2.2" || *o.execute || *o.dry_run || validate)) ||
        int(*o.execute) + int(*o.dry_run) + int(validate) > 1 ||
        *o.margin < 0 || *o.budget <= 0 || *o.limit < 0 || *o.batch < 0 ||
        (validate && !*o.batch) || (*o.execute && o.db->empty()) ||
        (!*o.execute &&
         (!o.stream_dir->empty() || *o.limit || !o.db->empty()))) {
        throw std::invalid_argument("Confira modo, orçamento, lote e banco");
    }
    const ProviderConfig config{.provider = o.base_url->empty() ? "openai"
                                                                : "compatible",
                                .model = *o.model,
                                .base_url = *o.base_url,
                                .key_env = *o.key_env,
                                .reasoning = *o.reasoning,
                                .max_tokens = *o.max_tokens,
                                .timeout = *o.timeout,
                                .stream = true};
    auto latest = read(*o.current);
    auto ocr = relation_judge::load_blocks(read(*o.boundaries),
                      latest.at("prompt").at("work").get<S>(), *o.corpus);
    auto report = relation_judge::plan(
        config, read(*o.previous), latest,
        o.manual->empty() ? J(nullptr) : read(*o.manual),
        o.controls->empty() ? J::array() : read(*o.controls), ocr, *o.margin,
        *o.budget, *o.variant, *o.reverse);
    auto &batches = report.at("batches");
    std::map<int, J> previous;
    std::map<S, int> cohorts;
    if (pilot || replay) {
        auto history = read(pilot ? *o.voice_pilot : *o.replay);
        if (history.at("variant") != "j2.2" ||
            history.at("work") != report.at("work") ||
            history.at("batches").size() != batches.size()) {
            throw std::invalid_argument(
                "Informe o relatório completo J2.2 da mesma obra");
        }
        report["baseline_variant"] = "j2.2";
        J selection = J::array();
        for (auto &batch : batches) {
            auto n = batch.at("batch").get<int>();
            const auto &prior = history.at("batches").at(n - 1);
            auto answer = relation_judge::previous_answer(batch, prior, pilot);
            if (*o.batch && n != *o.batch) {
                continue;
            }
            const auto &positions = answer.at("positions");
            if (pilot && !std::ranges::any_of(positions, [](const J &p) {
                    return relation_judge::cohort(p) == "rejected";
                })) {
                continue;
            }
            for (const auto &pos : positions) {
                ++cohorts[relation_judge::cohort(pos)];
            }
            previous.emplace(n, std::move(answer));
            batch["baseline_sha256"] = prior.at("request_sha256");
            selection.push_back(std::move(batch));
        }
        if (selection.empty()) {
            throw std::invalid_argument("Nenhum lote elegível para a seleção");
        }
        batches = std::move(selection);
        report["baseline_positions"] = cohorts;
        if (replay) {
            report["mode"] = "replay";
        }
    } else if (*o.batch) {
        auto selected = batches.at(*o.batch - 1);
        batches = J::array({selected});
    }
    std::size_t selected_tokens = 0, selected_pairs = 0;
    for (const auto &row : batches) {
        selected_tokens += row.at("input_tokens").get<std::size_t>();
        selected_pairs += row.at("pairs").get<std::size_t>();
    }
    report["selected"] = {{"requests", batches.size()},
                          {"pairs", selected_pairs},
                          {"input_tokens", selected_tokens}};
    if (!*o.execute && !validate && !replay) {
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
    J changes = J::array();
    std::map<S, int> metrics;
    auto judge_batch = [&](J &row) {
        const auto &req = row.at("request");
        J result;
        if (validate || replay) {
            auto answer = replay ? previous.at(row.at("batch").get<int>())
                                 : read(*o.validate);
            auto validation = relation_judge::validate(req, answer);
            result = {{"audit", answer},
                      {"validation", validation},
                      {"valid", validation.at("valid")}};
        } else {
            row["mode"] = "execute";
            row["prompt"] = {
                {"kind", *o.variant == "j2"
                             ? "kg-relation-judge-v1"
                             : "kg-relation-judge-v" + o.variant->substr(1)},
                {"work", report.at("work")}};
            if (*o.limit && calls >= *o.limit) {
                auto cached = store->lookup_execution(row);
                if (!cached || !cached->contains("result")) {
                    row["status"] = cached ? "running" : "pending";
                    row.erase("request");
                    return;
                }
                row["run_id"] = cached->at("run_id");
                row["cached"] = true;
                result = std::move(cached->at("result"));
            } else if (store->reserve(row, "", false, 0)) {
                ++calls;
                auto run = row.at("run_id").get<std::int64_t>();
                try {
                    std::println(stderr, "{} lote {} · run {} · {} pares",
                                 *o.variant, row.at("batch").dump(), run,
                                 row.at("pairs").dump());
                    S log = o.stream_dir->empty()
                                ? ""
                                : (fs::path(*o.stream_dir) /
                                   std::format("run-{}.jsonl", run))
                                      .string();
                    result = streaming::send(config, req,
                                             relation_judge::evaluate, log);
                    store->finish(run, result);
                } catch (...) {
                    store->fail(run);
                    throw;
                }
            } else {
                result = std::move(row.at("result"));
                row.erase("result");
            }
        }
        if (result.at("valid").get<bool>()) {
            if (result.at("audit").contains("positions")) {
                row["positions"] = result.at("audit").at("positions");
                if (pilot) {
                    const auto &before =
                        previous.at(row.at("batch").get<int>()).at("positions");
                    for (const auto &pos : row.at("positions")) {
                        auto it = std::ranges::find_if(before, [&](const J &v) {
                            return v.at("position_id") == pos.at("position_id");
                        });
                        if (it == before.end()) {
                            throw std::invalid_argument(
                                "Posição sem referência");
                        }
                        auto from = relation_judge::cohort(*it),
                             to = relation_judge::cohort(pos);
                        ++metrics[from + "_to_" + to];
                        J diff = J::object();
                        for (auto field :
                             {"holder", "presenter", "presentation", "scope",
                              "fidelity", "polarity", "sufficiency"}) {
                            if (it->at(field) != pos.at(field)) {
                                diff[field] = {{"before", it->at(field)},
                                               {"after", pos.at(field)}};
                            }
                        }
                        if (!diff.empty()) {
                            changes.push_back(
                                {{"batch", row.at("batch")},
                                 {"position_id", pos.at("position_id")},
                                 {"cohort", from},
                                 {"changes", diff}});
                        }
                    }
                }
            }
            row["comparisons"] =
                relation_judge::compare(row, result.at("audit"));
            for (const auto &pair : row.at("comparisons")) {
                ++counts["judged"];
                const auto &judge = pair.at("judgment");
                if (judge.contains("relations")) {
                    for (const auto &rel : judge.at("relations")) {
                        ++counts[rel.at("predicate").get<S>()];
                    }
                } else {
                    ++counts[judge.at("predicate").get<S>()];
                }
                for (const auto &ref : pair.at("references")) {
                    auto source = ref.at("source").get<S>();
                    ++counts[source + "_total"];
                    if (ref.contains("assessment")) {
                        const auto &m = ref.at("assessment");
                        ++metrics[source + "_total"];
                        if (m.at("predicate_match") == true) {
                            ++metrics[source + "_predicate_match"];
                        }
                        if (m.at("direction_match") == true) {
                            ++metrics[source + "_predicate_direction_match"];
                            if (ref.at("classification") ==
                                "INVALID_ENDPOINT") {
                                ++metrics[source + "_match_invalid_endpoint"];
                            }
                        }
                    }
                    if (ref.contains("classification")) {
                        ++counts[source + "_" +
                                 ref.at("classification").get<S>()];
                    }
                    if (ref.value("agreement", false)) {
                        ++counts[source + "_agreement"];
                    }
                }
            }
        } else {
            code = 1;
        }
        row["status"] = result.value("status", code ? "review" : "valid");
        row["validation"] = result.value("validation", J(nullptr));
        row["usage"] = result.value("usage", J(nullptr));
        row.erase("request");
    };
    for (auto &batch : batches) {
        judge_batch(batch);
    }
    if (!metrics.empty()) {
        report["diagnostics"] = metrics;
    }
    if (pilot) {
        report["position_changes"] = changes;
    }
    report["new_calls"] = calls;
    report["summary"] = counts;
    std::println("{}", report.dump());
    return code;
} catch (const std::exception &e) {
    std::println(stderr, "kg-relation-judge: {}", e.what());
    return 2;
}
