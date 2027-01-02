#!/usr/bin/env -S cxx_execute --package=openssl --optimization=2
import std;
import argparse;
import openai;
import pdfocr.ocr.cache_digest;
import pdfocr.ocr.editorial_pass;
import pdfocr.ocr.png;
import pdfocr.ocr.reclassify;
import pdfocr.ocr.reconstruction;
import pdfocr.ocr.xml;

using namespace pdfocr::ocr;
using J = openai::Json;
namespace fs = std::filesystem;
struct Options {
    static constexpr argparse::info argparse_info{
        .description = "Piloto PO de cabeçalho latino combinado com corpo siríaco"};
    argparse::positional<fs::path> manifest{.help = "JSONL de ocr-volume --reclassify --execute"};
    argparse::option<fs::path> out{.help = "Novo diretório para os rascunhos experimentais"};
};
std::string read(const fs::path &path) {
    std::ifstream f(path, std::ios::binary);
    if (!f) {
        throw std::runtime_error("Arquivo ausente: " + path.string());
    }
    return {std::istreambuf_iterator<char>(f), {}};
}
Box pixels(const J &v) {
    auto [x, y, w, h] = v.get<retry::Bounds>();
    return {x, y, w, h};
}
ColumnLayout restore(const J &d) {
    ColumnLayout layout{d.at("width").get<int>(), d.at("height").get<int>()};
    for (auto &b : d.at("blocks")) {
        auto &part = layout.blocks.emplace_back(ColumnZone::common, b.at("source_block_row").get<int>(),
                                                pixels(b.at("bbox")));
        part.tipo = b.value("tipo", "outro");
        part.script = b.at("script").get<std::string>();
        for (auto &line : b.at("lines")) {
            part.lines.push_back({pixels(line.at("bbox")), line.at("source_row").get<int>(),
                                  line.at("source_words").get<std::vector<int>>(),
                                  line.at("text").get<std::string>()});
        }
    }
    if (J(sha256_hex(write_page_xml(layout))) != d.at("draft_sha256")) {
        throw std::runtime_error("XML base divergente");
    }
    return layout;
}
J process(const J &row, const fs::path &out) {
    J result = {{"volume", row.at("volume")}, {"page", row.at("page")}, {"status", "no_match"}};
    if (!row.contains("xml") || !row.contains("reference") || !row.contains("reclassification")) {
        result["status"] = "missing_input";
        return result;
    }
    auto data = J::parse(read(row.at("json").get<std::string>()));
    auto xml = read(row.at("reference").get<std::string>());
    const auto &inputs = data.at("inputs");
    if (J(sha256_hex(xml)) != inputs.at("reference") || row.at("png_sha256") != data.at("png_sha256") ||
        data.at("image") != row.at("image")) {
        throw std::runtime_error("Referência ou PNG divergente");
    }
    result["reference_sha256"] = inputs.at("reference");
    result["base_json"] = row.at("json");
    ReconstructedPage page{restore(data)};
    std::string bytes;
    result.update(split::apply(page, data, xml, [&]() -> std::string_view {
        bytes = read_png(row.at("image").get<std::string>()).bytes;
        if (J(sha256_hex(bytes)) != data.at("png_sha256")) {
            throw std::runtime_error("Raster divergente");
        }
        return bytes;
    }));
    if (result.at("status") == "split") {
        auto path = out / (fs::path(row.at("image").get<std::string>()).stem().string() + ".xml");
        std::ofstream file;
        file.exceptions(std::ios::failbit | std::ios::badbit);
        file.open(path, std::ios::noreplace);
        file << write_page_xml(page.geometry);
        file.close();
        result["xml"] = path.string();
    }
    return result;
}
int main(int argc, char **argv) try {
    auto opt = argparse::parse_or_exit<Options>(argc, argv);
    std::ifstream f(*opt.manifest);
    if (!f || f.peek() == std::char_traits<char>::eof() || !fs::create_directories(*opt.out)) {
        throw std::invalid_argument("Use manifesto válido e diretório novo");
    }
    for (std::string s; std::getline(f, s);) {
        std::println("{}", process(J::parse(s), *opt.out).dump());
    }
    if (!f.eof()) {
        throw std::runtime_error("Leitura incompleta");
    }
} catch (const std::exception &e) {
    std::println(std::cerr, "ocr-editorial-split: {}", e.what());
    return 1;
}
