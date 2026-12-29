#!/usr/bin/env -S cxx_execute --package=openssl

import std;
import argparse;
import openai;
import pdfocr.ocr.cache_digest;
import pdfocr.ocr.png;
import pdfocr.ocr.retry_engine;

using namespace pdfocr::ocr;
namespace fs = std::filesystem;
using Json = openai::Json;

struct Options {
    static constexpr argparse::info argparse_info{
        .description = "Compara perfis OCR em recortes de baixa confiança. JSONL, sem gravações."};
    argparse::positional<fs::path> page{.help = "page.json do ocr-volume"};
    argparse::option<fs::path> versions{.value = "data/ocr_versions.db", .help = "Histórico SQLite"};
    argparse::flag osd_only{.help = "Ignorar histórico e testar OSD"};
    argparse::option<int> threshold{.value = 50, .help = "Testar médias abaixo deste valor"};
};

int main(int argc, char **argv) try {
    const auto opts = argparse::parse_or_exit<Options>(argc, argv);
    if (*opts.threshold < 1 || *opts.threshold > 100) {
        throw std::invalid_argument("Use --threshold entre 1 e 100");
    }
    std::ifstream input(*opts.page);
    if (!input) {
        throw std::runtime_error("page.json indisponível");
    }
    const auto data = Json::parse(input);
    const fs::path image = data.at("image").get<std::string>();
    const auto png = read_png(image);
    if (sha256_hex(png.bytes) != data.at("png_sha256").get<std::string>() || png.width != data.at("width") ||
        png.height != data.at("height") || data.at("inputs").at("schema") != "ocr-volume-v1") {
        throw std::runtime_error("PNG ou esquema incompatível com page.json");
    }
    retry::Reference ref;
    if (!*opts.osd_only && fs::exists(*opts.versions)) {
        ref = retry::lookup(*opts.versions, image, data);
    }
    const auto [groups, trials, suggestions, errors] = retry::evaluate(
        data, image, png.bytes, ref, *opts.threshold,
        [](const Json &row, auto, const auto &) { std::println("{}", row.dump()); });
    std::println(stderr, "{} grupos, {} testes, {} sugestões, {} erros",
                 groups, trials, suggestions, errors);
    return errors ? 1 : 0;
} catch (const std::exception &e) {
    std::println(stderr, "ocr-reclassify: {}", e.what());
    return 1;
}
