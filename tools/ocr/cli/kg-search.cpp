#!/usr/bin/env -S cxx_execute --package=openssl

import std;
import argparse;
import nlohmann_json;
import pdfocr.ocr.kg_search;
import pdfocr.ocr.kg_contract;
import pdfocr.ocr.kg_single;
import pdfocr.ocr.cache_digest;

namespace {
using S = std::string;
struct Options {
    static constexpr argparse::info argparse_info{
        .description =
            "POC de busca por conceitos com vetores locais. Sem rede."};
    argparse::positional<S> input{.help = "JSON de entrada da etapa 02"};
    argparse::positional<S> plan{.help = "Perguntas e consultas"};
    argparse::flag request{.help = "Preparar requisição para /api/embed"};
    argparse::option<S> boundaries{.help =
                                       "Relatório kg-boundaries --cross-check"};
    argparse::option<S> vectors{.help = "Resposta local /api/embed"};
};
} // namespace
int main(int argc, char **argv) try {
    using namespace pdfocr::ocr::kg;
    const auto o = argparse::parse_or_exit<Options>(argc, argv);
    SearchTrial trial(
        parse_json(read_kg_input(*o.input)), parse_json(read_kg_input(*o.plan)),
        o.boundaries->empty() ? nlohmann::json(nullptr)
                              : parse_json(read_kg_input(*o.boundaries)));
    const auto request = trial.request().dump();
    if (*o.request) {
        if (!o.vectors->empty()) {
            throw std::invalid_argument("Modos incompatíveis");
        }
        std::println("{}", request);
        return 0;
    }
    nlohmann::json vectors = nullptr;
    if (!o.vectors->empty()) {
        vectors = parse_json(read_kg_input(*o.vectors));
        if (vectors.at("model") != "qwen3-embedding:0.6b" ||
            vectors.at("request_sha256") != pdfocr::ocr::sha256_hex(request)) {
            throw std::invalid_argument(
                "Modelo ou hash da requisição incompatível");
        }
    }
    auto result = trial.evaluate(vectors);
    result["request_sha256"] = pdfocr::ocr::sha256_hex(request);
    std::println("{}", result.dump());
} catch (const std::exception &e) {
    std::println(stderr, "kg-search: {}", e.what());
    return 2;
}
