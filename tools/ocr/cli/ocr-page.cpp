#!/usr/bin/env -S cxx_execute --package=openssl

import std;
import argparse;
import pdfocr.ocr.page;
import pdfocr.ocr.xml;

namespace fs = std::filesystem;
using namespace pdfocr::ocr;

struct Options {
    static constexpr argparse::info argparse_info{
        .description = "Reconstrói uma página com Tesseract e classificações "
                       "locais, sem gravação"};
    argparse::positional<fs::path> image{.help = "PNG original"};
    argparse::option<fs::path> db{.value = "pdfocr-idiomas.sqlite3",
                                  .help = "Cache de idiomas"};
    argparse::option<fs::path> layout{.help = "TSV original da classificação"};
    argparse::option<std::string> format{.value = "xml",
                                         .help = "xml, text ou json"};
    argparse::option<std::string> columns{.value = "auto",
                                          .help = "auto ou off"};
    argparse::flag dry_run{.help = "Executa OCR sem persistir (padrão)"};
    argparse::flag verbose{.help =
                               "Detalhar linhas, recortes e perfis em stderr"};
};

int main(int argc, char **argv) try {
    const auto opts = argparse::parse_or_exit<Options>(argc, argv);
    if (*opts.columns != "auto" && *opts.columns != "off") {
        throw std::invalid_argument("--columns aceita auto ou off");
    }
    if (*opts.format != "xml" && *opts.format != "text" &&
        *opts.format != "json") {
        throw std::invalid_argument("--format aceita xml, text ou json");
    }
    const auto page = recognize_page(*opts.image, *opts.db, *opts.layout,
                                     *opts.columns == "auto");
    if (page.geometry.multiple_gutters) {
        std::println(
            stderr,
            "Três ou mais colunas. Ordem original preservada para revisão");
    }
    for (int row : page.geometry.review_lines) {
        std::println(stderr, "Revisar geometria do registro TSV {}", row);
    }
    bool has_text = false;
    for (const auto &r : page.readings) {
        has_text |= r.status == "ok";
        if (opts.verbose || r.status != "ok" || r.target.split) {
            const auto b = page.line(r.target).box;
            std::string codes;
            for (const auto &lang : r.target.languages) {
                if (!codes.empty()) {
                    codes += "+";
                }
                codes += lang;
            }
            std::println(
                stderr, "L{} bloco={} [{},{},{},{}] {} {} PSM {} {}{} {}",
                r.target.original_id, r.target.block + 1, b.left, b.top,
                b.width, b.height, codes, r.profile, r.psm, r.status,
                r.target.split ? " (perfil herdado da linha dividida)" : "",
                r.error);
        }
    }
    if (*opts.format == "json") {
        std::println("{}", page_json(page));
    } else if (has_text) {
        std::print("{}", *opts.format == "text"
                             ? page_text(page)
                             : write_page_xml(page.geometry));
    }
    if (!has_text) {
        std::println(stderr, "Nenhum trecho reconhecido");
    }
    return !has_text || page.needs_review() ? 2 : 0;
} catch (const std::exception &error) {
    std::println(stderr, "Erro: {}", error.what());
    return 1;
}
