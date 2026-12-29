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
    argparse::option<S> variant{.value = "j2", .help = "j2, j2.1 ou j2.2"};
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
J blocks(const J &report, const S &work, const S &root) {
    const auto volume = report.at("volume").get<S>();
    if (report.at("schema_version") != "kg-boundaries-v2" ||
        !std::regex_match(volume, std::regex("[A-Za-z0-9][A-Za-z0-9._-]*"))) {
        throw std::invalid_argument("Relatório de fronteiras inválido");
    }
    const auto &works = report.at("works");
    const auto row = std::ranges::find_if(
        works, [&](const J &r) { return r.at("work_key").get<S>() == work; });
    if (row == works.end() || row->at("status") != "candidate" ||
        !row->at("blockers").empty() ||
        row->at("manifest").at("work_key").get<S>() != work ||
        row->at("manifest").at("volume").get<S>() != volume) {
        throw std::invalid_argument("Obra ausente ou bloqueada");
    }
    std::map<std::size_t, fs::path> paths;
    const std::regex page(R"(^.*-([0-9]+)\.txt$)");
    for (const auto &entry :
         fs::directory_iterator(fs::path(root) / volume / "text")) {
        auto name = entry.path().filename().string();
        std::smatch m;
        if (std::regex_match(name, m, page) &&
            !paths.emplace(std::stoull(m[1]), entry.path()).second) {
            throw std::invalid_argument("Página duplicada");
        }
    }
    return delimit_work(row->at("manifest"), [&](std::size_t n) {
        return read_kg_input(paths.at(n).string());
    });
}
} // namespace
int main(int argc, char **argv) try {
    const auto o = argparse::parse_or_exit<Options>(argc, argv);
    const bool validate = !o.validate->empty();
    if (int(*o.execute) + int(*o.dry_run) + int(validate) > 1 ||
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
    auto ocr = blocks(read(*o.boundaries),
                      latest.at("prompt").at("work").get<S>(), *o.corpus);
    auto report = relation_judge::plan(
        config, read(*o.previous), latest,
        o.manual->empty() ? J(nullptr) : read(*o.manual),
        o.controls->empty() ? J::array() : read(*o.controls), ocr, *o.margin,
        *o.budget, *o.variant, *o.reverse);
    auto &batches = report.at("batches");
    if (*o.batch) {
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
    if (!*o.execute && !validate) {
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
    auto judge_batch = [&](J &row) {
        const auto &req = row.at("request");
        J result;
        if (validate) {
            auto answer = read(*o.validate);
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
    report["new_calls"] = calls;
    report["summary"] = counts;
    std::println("{}", report.dump());
    return code;
} catch (const std::exception &e) {
    std::println(stderr, "kg-relation-judge: {}", e.what());
    return 2;
}
