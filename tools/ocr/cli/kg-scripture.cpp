#!/usr/bin/env -S cxx_execute --package=openssl

import std;
import argparse;
import nlohmann_json;
import pdfocr.ocr.kg_contract;
import pdfocr.ocr.kg_scripture;
import pdfocr.ocr.kg_single;
import pdfocr.ocr.kg_spans;

namespace {
using S = std::string;
struct Options {
    static constexpr argparse::info argparse_info{
        .description =
            "Auditar referências bíblicas no OCR de uma obra sem LLM"};
    argparse::positional<S> manifest{.help = "Manifesto kg-work-manifest-v1"};
    argparse::option<S> corpus{.value = "teste", .help = "Raiz do OCR"};
    argparse::option<S> scripture_dir{
        .value = "data", .help = "Diretório dos três bancos bíblicos"};
    argparse::option<S> version{.value = "VulgClementine",
                                .help = "Versão de canonical_bibles.db"};
};
} // namespace
int main(int argc, char **argv) try {
    namespace fs = std::filesystem;
    using namespace pdfocr::ocr::kg;
    const auto o = argparse::parse_or_exit<Options>(argc, argv);
    const auto manifest = parse_json(read_kg_input(*o.manifest));
    const auto volume = manifest.at("volume").get<S>();
    std::map<std::size_t, fs::path> paths;
    const auto blocks = delimit_work(manifest, [&](std::size_t n) {
        if (paths.empty()) {
            const std::regex page(R"(^.*-([0-9]+)\.txt$)");
            for (const auto &file : fs::directory_iterator(fs::path(*o.corpus) /
                                                           volume / "text")) {
                auto name = file.path().filename().string();
                std::smatch m;
                if (std::regex_match(name, m, page) &&
                    !paths.emplace(std::stoull(m[1]), file.path()).second) {
                    throw std::invalid_argument("Página duplicada em " +
                                                volume);
                }
            }
        }
        if (!paths.contains(n)) {
            throw std::invalid_argument("Página ausente: " + std::to_string(n));
        }
        return read_kg_input(paths.at(n).string());
    });
    auto report = scripture::scan(blocks, *o.scripture_dir, *o.version);
    report["work_key"] = manifest.at("work_key");
    report["volume"] = volume;
    report["schema_version"] = "kg-scripture-v1";
    std::println("{}", report.dump());
    return 0;
} catch (const std::exception &e) {
    std::println(stderr, "kg-scripture: {}", e.what());
    return 2;
}
