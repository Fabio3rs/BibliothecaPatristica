#!/usr/bin/env -S cxx_execute --package=openssl

import std;
import argparse;
import openai;
import pdfocr.ocr.png;
import pdfocr.ocr.language_cache;
import pdfocr.ocr.cache_digest;
import pdfocr.ocr.layout;
import pdfocr.ocr.language_ranges;
import pdfocr.ocr.regions;
import pdfocr.ocr.region_store;
import pdfocr.ocr.tesseract;

namespace fs = std::filesystem;
using Json = openai::Json;
using namespace pdfocr::ocr;

struct Options {
    static constexpr argparse::info argparse_info{
        .description = "Run Tesseract on regions of one classified page and print JSON Lines",
    };
    argparse::positional<fs::path> image{.help = "Original classified page image"};
    argparse::positional<fs::path> classifications{.help = "Detector batch JSONL or @cache"};
    argparse::option<fs::path> layout{.help = "Original TSV or geometry table for this image"};
    argparse::option<fs::path> db{
        .value = "pdfocr-idiomas.sqlite3",
        .help = "Detector database (read-only unless --store)",
    };
    argparse::flag store{.help = "Append this page and its regional OCR to --db"};
    argparse::flag ethiopic_for_gez{.help = "Use the Ethiopic script model for gez"};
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

std::string cached_layout(const fs::path &path, const std::string &digest) {
    const auto key = ocr_layout_cache_key(tesseract_version(), digest);
    auto tsv = LanguageCache::read_cached_tsv(path, key);
    if (!tsv) {
        throw std::runtime_error("Layout ausente no cache; forneça --layout ou use --regenerate-layout");
    }
    return std::move(*tsv);
}

Layout load_layout(const Options &opts, const TesseractPage &page,
                   const std::string &digest) {
    if (!opts.layout->empty()) {
        std::ifstream in(*opts.layout);
        if (!in) {
            throw std::runtime_error("Não foi possível abrir o layout");
        }
        return read_layout(in, page.width(), page.height());
    }
    std::istringstream in(opts.regenerate_layout ? page.layout_tsv()
                                                 : cached_layout(*opts.db, digest));
    return read_layout(in, page.width(), page.height());
}

Json recognize(TesseractPage &page, const Region &region,
               const std::string &profile, std::size_t &failures, bool store) {
    try {
        std::string tsv;
        auto text = page.recognize_region(region.box, profile, region.first == region.last,
                                          store ? &tsv : nullptr);
        const auto status = text.find_first_not_of(" \t\r\n") == std::string::npos
                                ? "empty" : "ok";
        Json result = {{"profile", profile}, {"status", status}, {"text", std::move(text)}};
        if (store) {
            result["tsv"] = std::move(tsv);
        }
        return result;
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
    const auto png = read_png(*opts.image);
    TesseractPage page(png.bytes);
    const auto digest = sha256_hex(png.bytes);
    const auto layout = load_layout(opts, page, digest);
    auto source = *opts.classifications == "@cache"
        ? cached_classification(*opts.db, digest, layout, page.width(), page.height())
        : RegionClassification{find_ranges(*opts.classifications, *opts.image), {}, {}};
    source.ranges = validate_language_ranges(source.ranges.dump(), layout.count);
    const auto &ranges = source.ranges;
    const auto regions = plan_regions(layout, ranges, *opts.ethiopic_for_gez);

    std::println(std::cerr, "{}: {} linhas, {} regiões, layout={}",
                 opts.image->string(), layout.count, regions.size(),
                 !opts.layout->empty() ? "fornecido"
                 : opts.regenerate_layout ? "OCR eng regenerado"
                                          : "cache somente leitura");

    std::size_t failures = 0, skipped = 0;
    auto records = Json::array();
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
            record["ocr"] = recognize(page, region, region.profile, failures, opts.store);
            if (opts.compare_lat_grc) {
                if (const auto baseline = comparison_profile(region)) {
                    record["baseline"] = recognize(page, region, *baseline, failures, opts.store);
                }
            }
        }
        if (opts.store) {
            records.push_back(record);
            record["ocr"].erase("tsv");
            if (record.contains("baseline")) {
                record["baseline"].erase("tsv");
            }
        }
        std::println("{}", record.dump());
    }
    if (opts.store) {
        const auto id = store_regions(*opts.db, digest, layout, source, tesseract_version(), records);
        std::println(std::cerr, "OCR regional gravado em {} (run_id={})", opts.db->string(), id);
    }
    std::println(std::cerr, "{} regiões incertas, {} falhas de reconhecimento",
                 skipped, failures);
    return failures == 0 ? 0 : 1;
} catch (const std::exception &e) {
    std::println(std::cerr, "Erro: {}", e.what());
    return 1;
}
