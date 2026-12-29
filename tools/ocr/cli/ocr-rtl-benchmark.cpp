#!/usr/bin/env -S cxx_execute --package=openssl --optimization=2
import std;
import openai;
import argparse;
import pdfocr.ocr.cache_digest;
import pdfocr.ocr.rtl_ocr;
import pdfocr.ocr.rtl_analysis;

using namespace pdfocr::ocr;
using J = openai::Json;
namespace fs = std::filesystem;
struct Options {
    static constexpr argparse::info argparse_info{.description = "Diagnóstico RTL por recorte"};
    argparse::positional<fs::path> candidates{.help = "candidates.jsonl"};
    argparse::option<std::string> profile{.value = "syr", .help = "syr, ara ou heb"};
    argparse::option<fs::path> out{.help = "Diretório novo"};
    argparse::option<fs::path> index{.value = "data/patristic_indices.db", .help = "Índice das obras"};
    argparse::option<fs::path> versions{.value = "data/ocr_versions.db", .help = "Referências editoriais"};
    argparse::option<fs::path> replay{.value = "", .help = "Reutilizar samples.jsonl para reconstrução"};
    argparse::flag rerun{.help = "Repetir OCR na amostra"};
    argparse::option<int> sample{.value = 200, .help = "Número de regiões para OCR"};
    argparse::option<fs::path> db{.value = "pdfocr-idiomas.sqlite3", .help = "Cache de layout"};
};

int main(int argc, char **argv) try {
    auto opt = argparse::parse_or_exit<Options>(argc, argv);
    auto dir = *opt.out;
    auto profile = *opt.profile;
    if ((profile != "syr" && profile != "ara" && profile != "heb") || *opt.sample <= 0) {
        throw std::invalid_argument("Perfil ou amostra inválida");
    }
    std::ifstream input(*opt.candidates);
    std::vector<J> rows;
    std::set<std::string> ids;
    int missing = 0;
    for (std::string line; std::getline(input, line);) {
        auto g = J::parse(line);
        if (g.at("tested_profile") != J(profile)) {
            continue;
        }
        if (g.at("source") != "icu" || g.at("versions").empty() ||
            g.at("versions")[0].at("id") != g.at("reference").at("result_id") ||
            g.at("versions")[0].at("block") != g.at("reference_block")) {
            ++missing;
            continue;
        }
        if (!ids.insert(g.at("id").get<std::string>()).second) {
            throw std::runtime_error("ID duplicado");
        }
        rows.push_back(std::move(g));
    }
    if (!input.eof() || rows.empty()) {
        throw std::runtime_error("Sem pares válidos");
    }
    if (!fs::create_directories(dir)) {
        throw std::runtime_error("Use um diretório novo");
    }
    J summary = {{"pairs", rows.size()}, {"missing", missing}, {"profile", profile}};
    if (!opt.replay->empty()) {
        if (opt.rerun) {
            throw std::invalid_argument("Escolha --replay ou --rerun");
        }
        summary["replayed"] = rtl::replay(rows, dir, *opt.db, *opt.replay);
    } else if (opt.rerun) {
        std::map<std::pair<int, std::string>, std::map<std::string, size_t>> bins;
        for (size_t i = 0; i < rows.size(); ++i) {
            auto &g = rows[i];
            auto id = g.at("id").get<std::string>();
            auto stratum = g.at("decision").get<std::string>();
            if (stratum == "review") {
                stratum += g.at("policies").get<std::string>();
            }
            auto key = id == "PO025-35-1" || id == "PO025-35-2" ? "!" + id : sha256_hex(id);
            bins[{g.at("psm").get<int>(), stratum}].emplace(key, i);
        }
        std::vector<J> sample;
        while (sample.size() < std::min(rows.size(), size_t(*opt.sample))) {
            for (auto &[key, bin] : bins) {
                if (bin.empty() || sample.size() >= size_t(*opt.sample)) {
                    continue;
                }
                sample.push_back(rows[bin.begin()->second]);
                bin.erase(bin.begin());
            }
        }
        rtl::run_sample(sample, dir, *opt.db);
        summary["sample"] = sample.size();
    } else {
        summary["analysis"] = rtl::analyze(rows, dir, *opt.index, *opt.versions);
    }
    std::ofstream file(dir / "summary.json");
    file.exceptions(std::ios::badbit | std::ios::failbit);
    file << summary.dump(2) << '\n';
    file.close();
    std::println("{}", summary.dump());
} catch (const std::exception &e) {
    std::println(std::cerr, "ocr-rtl-benchmark: {}", e.what());
    return 1;
}
