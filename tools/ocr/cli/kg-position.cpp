#!/usr/bin/env -S cxx_execute --package=openssl --package=tiktokencxx --package=libpcre2-8

import std;
import argparse;
import nlohmann_json;
import pdfocr.ocr.kg_contract;
import pdfocr.ocr.kg_single;
import pdfocr.ocr.kg_spans;
import pdfocr.ocr.kg_position;

namespace {
using S = std::string;
struct Options {
    static constexpr argparse::info argparse_info{
        .description = "Teste posicional literal offline, sem inferência"};
    argparse::positional<S> report{.help = "Relatório kg-boundaries-v2"};
    argparse::option<S> probes{
        .value = "tools/knowledge_graph/works/PL010-position.json",
        .help = "Pistas literais"};
    argparse::option<S> corpus{.value = "teste", .help = "Raiz do OCR"};
    argparse::option<S> answers{
        .help = "Objeto JSON por ID do teste, para pontuar"};
};
} // namespace
int main(int argc, char **argv) try {
    using namespace pdfocr::ocr::kg;
    using J = nlohmann::json;
    auto o = argparse::parse_or_exit<Options>(argc, argv);
    auto report = parse_json(read_kg_input(*o.report));
    auto config = parse_json(read_kg_input(*o.probes));
    const auto &rows = report.at("works");
    auto work = std::ranges::find_if(rows, [&](const J &row) {
        return row.at("work_key") == config.at("work_key");
    });
    if (report.at("schema_version") != "kg-boundaries-v2" ||
        work == rows.end() || work->at("status") != "candidate" ||
        !work->at("blockers").empty()) {
        throw std::invalid_argument("Obra sem manifesto candidato");
    }
    const auto &manifest = work->at("manifest");
    const auto volume = report.at("volume").get<S>();
    if (!std::regex_match(volume, std::regex("[A-Za-z]+[0-9]+(\\.[0-9]+)?")) ||
        manifest.at("work_key") != config.at("work_key") ||
        manifest.at("volume") != volume) {
        throw std::invalid_argument("Manifesto incompatível");
    }
    std::map<std::size_t, std::filesystem::path> files;
    const std::regex pattern(R"(^.*-([0-9]+)\.txt$)");
    for (const auto &entry : std::filesystem::directory_iterator(
             std::filesystem::path(*o.corpus) / volume / "text")) {
        auto name = entry.path().filename().string();
        std::smatch match;
        if (std::regex_match(name, match, pattern) &&
            !files.emplace(std::stoull(match[1]), entry.path()).second) {
            throw std::invalid_argument("Página duplicada");
        }
    }
    auto blocks = delimit_work(manifest, [&](std::size_t page) {
        return read_kg_input(files.at(page).string());
    });
    auto result = position_benchmark(
        blocks, config.at("cues"),
        config.value("windows",
                     std::vector<std::size_t>{8000, 16000, 32000, 64000}));
    result["work_key"] = manifest.at("work_key");
    if (!o.answers->empty()) {
        auto answers = parse_json(read_kg_input(*o.answers));
        if (!answers.is_object() || answers.empty()) {
            throw std::invalid_argument("Respostas ausentes");
        }
        J scores = J::array();
        for (auto &trial : result.at("trials")) {
            auto id = trial.at("id").get<S>();
            if (!answers.contains(id)) {
                continue;
            }
            trial.erase("messages");
            trial["score"] = score_position(
                result.at("references")
                    .at(trial.at("probe").get<std::size_t>() - 1),
                answers.at(id));
            scores.push_back(std::move(trial));
        }
        if (scores.size() != answers.size()) {
            throw std::invalid_argument("ID de teste desconhecido");
        }
        result = {{"total", result.at("trials").size()},
                  {"answered", scores.size()},
                  {"scores", std::move(scores)}};
    }
    std::println("{}", result.dump());
} catch (const std::exception &e) {
    std::println(stderr, "kg-position: {}", e.what());
    return 2;
}
