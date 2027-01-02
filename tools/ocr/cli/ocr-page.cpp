#!/usr/bin/env -S cxx_execute --package=openssl

import std;
import argparse;
import pdfocr.ocr.page;
import pdfocr.ocr.xml;
import pdfocr.ocr.editorial;
import pdfocr.ocr.editorial_plan;
import pdfocr.ocr.editorial_view;
import openai;

namespace fs = std::filesystem;
using namespace pdfocr::ocr;

struct Options {
    static constexpr argparse::info argparse_info{
        .description = "Reconstrói uma página com Tesseract e classificações "
                       "locais, sem gravação"};
    argparse::positional<fs::path> image{.help = "PNG original"};
    argparse::option<fs::path> db{.value = "pdfocr-idiomas.sqlite3",
                                  .help = "Cache de idiomas"};
    argparse::option<fs::path> editorial{.help = "XML da LLM da mesma página para inferir tipos"};
    argparse::option<fs::path> layout{.help = "TSV original da classificação"};
    argparse::option<std::string> format{.value = "xml",
                                         .help = "xml, text, json, plan ou html"};
    argparse::option<std::string> columns{.value = "auto",
                                          .help = "auto ou off"};
    argparse::flag editorial_greek_fold{.help = "Comparar grego sem diacríticos no alinhamento por linha"};
    argparse::flag editorial_sequence{.help = "Alinhar linhas entre âncoras usando --editorial"};
    argparse::flag editorial_lines{.help = "Alinhar e separar linhas usando --editorial"};
    argparse::flag dry_run{.help = "Executa OCR sem persistir (padrão)"};
    argparse::flag verbose{.help =
                               "Detalhar linhas, recortes e perfis em stderr"};
};

int main(int argc, char **argv) try {
    const auto opts = argparse::parse_or_exit<Options>(argc, argv);
    if (*opts.columns != "auto" && *opts.columns != "off") {
        throw std::invalid_argument("--columns aceita auto ou off");
    }
    const bool planning = *opts.format == "plan" || *opts.format == "html";
    if (*opts.format != "xml" && *opts.format != "text" &&
        *opts.format != "json" && !planning) {
        throw std::invalid_argument("--format aceita xml, text, json, plan ou html");
    }
    if ((planning || opts.editorial_lines || opts.editorial_sequence) && (*opts.editorial).empty()) {
        throw std::invalid_argument("Alinhamento por linha exige --editorial");
    }
    if (opts.editorial_greek_fold && !planning && !opts.editorial_lines && !opts.editorial_sequence) {
        throw std::invalid_argument("--editorial-greek-fold exige alinhamento por linha");
    }
    std::string xml;
    auto page = recognize_page(*opts.image, *opts.db, *opts.layout, *opts.columns == "auto");
    if (!(*opts.editorial).empty()) {
        std::ifstream input(*opts.editorial, std::ios::binary);
        if (!input) {
            throw std::runtime_error("XML editorial não encontrado");
        }
        xml.assign(std::istreambuf_iterator<char>(input), {});
        if (planning || opts.editorial_lines || opts.editorial_sequence) {
            apply_editorial_lines(page, xml, planning || opts.editorial_sequence, opts.editorial_greek_fold);
        } else {
            apply_editorial(page.geometry, xml);
        }
        int index = 0;
        for (const auto &block : page.geometry.blocks) {
            ++index;
            if (opts.verbose || block.editorial_status != "matched") {
                std::println(stderr, "Bloco {} tipo={} editorial={}", index, block.tipo, block.editorial_status);
            }
        }
    }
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
    if (planning) {
        const auto result = editorial_plan(page, xml);
        std::println("{}", *opts.format == "html" ? editorial_html(result) : result.dump());
    } else if (*opts.format == "json") {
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
