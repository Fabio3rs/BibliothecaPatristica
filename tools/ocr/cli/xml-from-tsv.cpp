#!/usr/bin/env -S cxx_execute --package=openssl

import std;
import pdfocr.ocr.columns;
import pdfocr.ocr.storage;
import pdfocr.ocr.xml;

namespace {
using namespace pdfocr::ocr;

template <typename T = int>
T integer(std::string_view arg, T min, std::string_view label) {
    T value = 0;
    const auto end = arg.data() + arg.size();
    const auto [ptr, ec] = std::from_chars(arg.data(), end, value);
    if (ec != std::errc{} || ptr != end || value < min) {
        throw std::invalid_argument(std::format("{} inválido", label));
    }
    return value;
}

std::string read_tsv(std::string_view path) {
    std::ifstream file;
    if (path != "-") {
        file.open(std::string(path), std::ios::binary);
        if (!file) {
            throw std::runtime_error("Não foi possível abrir o TSV");
        }
    }
    auto &input = file.is_open() ? static_cast<std::istream &>(file) : std::cin;
    return {std::istreambuf_iterator<char>(input), {}};
}

ColumnLayout report_revision(StoredLayout result) {
    const auto &source = result.source;
    std::println(stderr, "SQLite p={} r={} run={} v={}", source.page, source.raster,
                 source.run, result.revision);
    return std::move(result.geometry);
}

ColumnLayout load_layout(std::span<char *> args) {
    if (args.size() == 5 && std::string_view(args[0]) == "--stored") {
        const StoredTsv source{integer<std::int64_t>(args[2], 1, "p"),
                               integer<std::int64_t>(args[3], 1, "r"),
                               integer<std::int64_t>(args[4], 1, "run"), 0};
        OcrStorage storage(args[1]);
        return report_revision(storage.derive_layout(source));
    }
    if (args.size() == 3 || (args.size() == 10 && std::string_view(args[3]) == "--store")) {
        const int width = integer(args[1], 1, "largura");
        const int height = integer(args[2], 1, "altura");
        const auto bytes = read_tsv(args[0]);
        if (args.size() == 3) {
            return repair_columns(bytes, width, height);
        }
        const int page = integer(args[6], 1, "página física");
        const int psm = integer(args[9], 0, "PSM");
        OcrStorage storage(args[4]);
        const TsvImport input{args[5], page, args[7], width, height, args[8], psm, "{}"};
        return report_revision(storage.import_tsv_with_layout(input, bytes));
    }
    throw std::invalid_argument(
        "Uso: ./tools/ocr/cli/xml-from-tsv.cpp <tsv|-> <largura> <altura>"
        " [--store <banco> <volume> <página> <sha256-do-raster> <perfil> <psm>]\n"
        "     ./tools/ocr/cli/xml-from-tsv.cpp --stored <banco> <p> <r> <run>");
}
}

int main(int argc, char **argv) try {
    const auto layout = load_layout(std::span(argv + 1, static_cast<std::size_t>(argc - 1)));
    const auto xml = write_page_xml(layout);
    if (layout.multiple_gutters) {
        std::println(stderr, "Indícios de três ou mais colunas: ordem do TSV preservada para revisão");
    }
    for (int row : layout.review_lines) {
        std::println(stderr, "TSV row_no {}: geometria ou leitura requer revisão", row);
    }
    std::print("{}", xml);
} catch (const std::exception &error) {
    std::println(stderr, "{}", error.what());
    return 1;
}
