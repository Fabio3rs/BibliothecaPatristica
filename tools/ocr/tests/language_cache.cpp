#!/usr/bin/env -S cxx_execute

import std;
import pdfocr.ocr.language_cache;
import pdfocr.ocr.png;

using namespace pdfocr::ocr;
namespace fs = std::filesystem;

int main() {
    const auto path = fs::temp_directory_path() /
                      std::format("pdfocr-language-{}.db", std::random_device{}());
    if (fs::exists(path)) {
        throw std::runtime_error("Arquivo temporário já existe");
    }
    bool missing = false;
    try {
        LanguageCache::read_cached_tsv(path, "key");
    } catch (const std::exception &) {
        missing = true;
    }
    if (!missing || fs::exists(path)) {
        throw std::runtime_error("A consulta deveria ser somente leitura");
    }
    const std::string tsv = "1\t1\t0\t0\t0\t0\t0\t0\t10\t10\t-1\t\n";
    {
        LanguageCache cache(path.string());
        cache.prepare_ocr_cache();
        cache.save_tsv("key", tsv);
        if (cache.lookup_tsv("key") != tsv || cache.lookup_tsv("missing")) {
            throw std::runtime_error("Falha no cache do detector");
        }
    }
    if (LanguageCache::read_cached_tsv(path, "key") != tsv ||
        LanguageCache::read_cached_tsv(path, "missing")) {
        throw std::runtime_error("Falha no acesso regional ao TSV");
    }
    bool invalid = false;
    try {
        read_png(path);
    } catch (const std::runtime_error &) {
        invalid = true;
    }
    fs::remove(path);
    if (!invalid) {
        throw std::runtime_error("Um banco SQLite foi aceito como PNG");
    }
}
