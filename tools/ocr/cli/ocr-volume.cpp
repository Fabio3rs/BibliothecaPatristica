#!/usr/bin/env -S cxx_execute --package=openssl

import std;
import argparse;
import openai;
import pdfocr.ocr.volume;
import pdfocr.ocr.page;
import pdfocr.ocr.region_store;

namespace fs = std::filesystem;
using namespace pdfocr::ocr;
using Json = openai::Json;

struct Options {
    static constexpr argparse::info argparse_info{
        .description = "Valida o cache regional de um volume. --execute gera rascunhos XML e JSON locais."};
    argparse::positional<fs::path> directory{.help = "Diretório do volume, por exemplo teste/PO023"};
    argparse::option<fs::path> db{.value = "pdfocr-idiomas.sqlite3", .help = "Cache de idiomas"};
    argparse::option<fs::path> out{.value = ".work/ocr-blocos", .help = "Raiz dos resultados"};
    argparse::option<int> first{.value = 0, .help = "Primeira página inclusiva"};
    argparse::option<int> last{.value = std::numeric_limits<int>::max(), .help = "Última página inclusiva"};
    argparse::flag execute{.help = "Executar Tesseract regional, sem rede"};
    argparse::option<std::string> fallback{.value = "off", .help = "off, script, osd ou osd-migne"};
};

int main(int argc, char **argv) try {
    const auto opts = argparse::parse_or_exit<Options>(argc, argv);
    const auto policy = volume::fallback_policy(*opts.fallback);
    const auto root = fs::canonical(*opts.directory);
    const auto name = root.filename().string();
    if (*opts.first < 0 || *opts.last < *opts.first || !fs::is_regular_file(*opts.db)) {
        throw std::invalid_argument("Intervalo inválido ou banco ausente");
    }
    auto images = volume::discover(root / "images", ".png");
    auto texts = fs::is_directory(root / "text") ? volume::discover(root / "text", ".txt") : volume::Files{};
    volume::Models models;
    int count = 0, errors = 0;
    for (const auto &[number, paths] : images) {
        if (number < *opts.first || number > *opts.last) {
            continue;
        }
        ++count;
        Json row{{"volume", name}, {"page", number}};
        try {
            const auto image = volume::select_file(paths, name, number);
            if (image.empty()) {
                throw std::runtime_error("Mais de um PNG sem nome canônico");
            }
            row["image"] = image.string();
            const auto source = volume::select_file(texts[number], name, number);
            const auto output = *opts.execute ? *opts.out / name / image.stem() : fs::path{};
            auto input = prepare_page(image, *opts.db, {}, true, volume::uses_osd(policy));
            row.update(volume::process(std::move(input), source,
                                       source.empty() && !texts[number].empty(), models, output, policy));
        } catch (const LayoutMissing &) {
            row["status"] = "missing_layout";
        } catch (const ClassificationMissing &) {
            row["status"] = "missing_classification";
        } catch (const std::exception &e) {
            ++errors;
            row["status"] = "error";
            row["error"] = e.what();
            std::println(stderr, "{}-{} {}", name, number, e.what());
        }
        std::println("{}", row.dump());
        std::fflush(stdout);
    }
    if (!count) {
        throw std::invalid_argument("Nenhuma página no intervalo");
    }
    std::println(stderr, "{}: {} páginas, {} erros", name, count, errors);
    return errors ? 1 : 0;
} catch (const std::exception &e) {
    std::println(stderr, "ocr-volume: {}", e.what());
    return 1;
}
