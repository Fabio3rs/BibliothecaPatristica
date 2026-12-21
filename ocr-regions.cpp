#!/usr/bin/env -S cxx_execute --package=openssl

import std;
import argparse;
import openai;
import sqlite3;
import pdfocr.ocr.cache_digest;
import pdfocr.ocr.layout;
import pdfocr.ocr.language_ranges;
import pdfocr.ocr.regions;
import pdfocr.ocr.tesseract;

namespace fs = std::filesystem;
using Json = openai::Json;
using namespace pdfocr::ocr;

struct Options {
    static constexpr argparse::info argparse_info{
        .description = "Run Tesseract on regions of one classified page and print JSON Lines",
    };
    argparse::positional<fs::path> image{.help = "Original classified page image"};
    argparse::positional<fs::path> classifications{.help = "Detector batch JSONL"};
    argparse::option<fs::path> layout{.help = "Original TSV or geometry table for this image"};
    argparse::option<fs::path> db{
        .value = "pdfocr-idiomas.sqlite3",
        .help = "Read-only detector database for the original cached TSV",
    };
    argparse::flag regenerate_layout{
        .help = "Run whole-page eng OCR in memory to regenerate the layout",
    };
    argparse::flag compare_lat_grc{.help = "Compare migne against lat+grc on the same regions"};
};

Json find_ranges(const fs::path &input, const fs::path &image) {
    std::ifstream in(input);
    if (!in) {
        throw std::runtime_error("Não foi possível abrir o JSONL de classificação");
    }
    const auto cwd = fs::current_path();
    const auto target = (cwd / image).lexically_normal();
    std::optional<Json> ranges;
    for (std::string line; std::getline(in, line);) {
        if (line.empty()) {
            continue;
        }
        auto record = Json::parse(line);
        const auto path = record.at("image").get<std::string>();
        if ((cwd / fs::path(path)).lexically_normal() == target) {
            if (ranges) {
                throw std::runtime_error("Imagem duplicada no JSONL de classificação");
            }
            ranges = std::move(record.at("ranges"));
        }
    }
    if (in.bad() || !ranges) {
        throw std::runtime_error("Não foi possível localizar a classificação da imagem");
    }
    return std::move(*ranges);
}

std::string read_png(const fs::path &path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        throw std::runtime_error("Não foi possível abrir a imagem");
    }
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

std::string cached_layout(const fs::path &path, std::string_view png) {
    const auto db = sqlite3_open_v2(path.string(), SQLITE_OPEN_READONLY);
    const auto key = ocr_layout_cache_key(tesseract_version(), sha256_hex(png));
    auto query = sqlite3_prepare_v2(db, "SELECT tsv FROM ocr_cache_v1 WHERE cache_key=?1");
    if (const int rc = sqlite3_bind_text(query, 1, key); rc != SQLITE_OK) {
        throw sqlite3_error(rc, db.get());
    }
    const int rc = sqlite3_step(query);
    if (rc == SQLITE_DONE) {
        throw std::runtime_error("Layout ausente no cache; forneça --layout ou use --regenerate-layout");
    }
    if (rc != SQLITE_ROW) {
        throw sqlite3_error(rc, db.get());
    }
    return std::string(sqlite3_column_string_view(query, 0));
}

Layout load_layout(const Options &opts, const TesseractPage &page,
                   std::string_view png) {
    if (!opts.layout->empty()) {
        std::ifstream in(*opts.layout);
        if (!in) {
            throw std::runtime_error("Não foi possível abrir o layout");
        }
        return read_layout(in, page.width(), page.height());
    }
    std::istringstream in(opts.regenerate_layout ? page.layout_tsv()
                                                 : cached_layout(*opts.db, png));
    return read_layout(in, page.width(), page.height());
}

Json recognize(TesseractPage &page, const Region &region,
               const std::string &profile, std::size_t &failures) {
    try {
        auto text = page.recognize_region(region.box, profile, region.first == region.last);
        const auto status = text.find_first_not_of(" \t\r\n") == std::string::npos
                                ? "empty" : "ok";
        return {{"profile", profile}, {"status", status}, {"text", std::move(text)}};
    } catch (const std::exception &e) {
        ++failures;
        std::println(std::cerr, "L{}–L{}: {}", region.first, region.last, e.what());
        return {{"profile", profile}, {"status", "error"}, {"error", e.what()}};
    }
}

int main(int argc, char **argv) try {
    const auto opts = argparse::parse_or_exit<Options>(argc, argv);
    if (opts.regenerate_layout && !opts.layout->empty()) {
        throw std::runtime_error("--layout e --regenerate-layout são mutuamente exclusivos");
    }
    const auto source = find_ranges(*opts.classifications, *opts.image);
    const auto png = read_png(*opts.image);
    TesseractPage page(png);
    const auto layout = load_layout(opts, page, png);
    const auto ranges = validate_language_ranges(source.dump(), layout.count);
    const auto regions = plan_regions(layout, ranges);

    std::println(std::cerr, "{}: {} linhas, {} regiões, layout={}",
                 opts.image->string(), layout.count, regions.size(),
                 !opts.layout->empty() ? "fornecido"
                 : opts.regenerate_layout ? "OCR eng regenerado"
                                          : "cache somente leitura");

    std::size_t failures = 0, skipped = 0;
    for (const auto &region : regions) {
        const auto [x, y, width, height] = region.box;
        auto labels = Json::array();
        for (const auto &range : ranges) {
            const int first = std::max(region.first, range[0].get<int>());
            const int last = std::min(region.last, range[1].get<int>());
            if (first <= last) {
                labels.push_back(Json::array({first, last, range[2]}));
            }
        }
        Json record = {{"image", opts.image->string()},
                       {"first_line", region.first}, {"last_line", region.last},
                       {"block", region.block}, {"bbox", {x, y, width, height}},
                       {"ranges", std::move(labels)}};

        if (region.profile.empty()) {
            ++skipped;
            record["ocr"] = {{"status", "uncertain"}};
        } else {
            record["psm"] = region.first == region.last ? 7 : 6;
            record["ocr"] = recognize(page, region, region.profile, failures);
            if (opts.compare_lat_grc) {
                auto baseline = "+" + region.profile + "+";
                const auto pos = baseline.find("+migne+");
                if (pos != std::string::npos) {
                    baseline.replace(pos, 7, "+lat+grc+");
                    record["baseline"] = recognize(
                        page, region, baseline.substr(1, baseline.size() - 2), failures);
                }
            }
        }
        std::println("{}", record.dump());
    }
    std::println(std::cerr, "{} regiões incertas, {} falhas de reconhecimento",
                 skipped, failures);
    return failures == 0 ? 0 : 1;
} catch (const std::exception &e) {
    std::println(std::cerr, "Erro: {}", e.what());
    return 1;
}
