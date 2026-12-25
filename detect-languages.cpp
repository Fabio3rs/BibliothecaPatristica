#!/usr/bin/env -S cxx_execute --package=openssl

#if 0
echo "This is a C++ program. Check the shebang." >&2
exit 126
#endif

import std;
import dotenv;
import openai;
import pdfocr.ocr.png;
import pdfocr.ocr.language_cache;
import pdfocr.ocr.language_detector;
import pdfocr.ocr.cache_digest;
import argparse;
import pdfocr.ocr.layout;
import pdfocr.ocr.language_prompt;
import pdfocr.ocr.tesseract;

// Uso: ./detect-languages.cpp pagina.png [pagina.tsv] [--dry-run]
// Lote: ./detect-languages.cpp ./teste [--dry-run] (saída JSON Lines).
// Use --volume-prefix PO para selecionar os volumes da Patrologia Orientalis.
// Cache padrão: ./pdfocr-idiomas.sqlite3. Use --db caminho, --refresh ou
// --no-cache.
// --refresh recalcula o OCR e só substitui a resposta após validá-la.
// Aceita também o layout "line block left top width height occupancy max_gap".
// .env opcional: OLLAMA_BASE_URL=http://127.0.0.1:11434/v1/
//                OLLAMA_MODEL=gemma4:cloud
// O modelo :cloud envia a imagem à nuvem pelo Ollama local.
// stdout: intervalos inclusivos de IDs TSV, sem implicar união espacial.
// stderr: métricas ou diagnóstico. --dry-run imprime só o prompt, sem rede.

using pdfocr::ocr::Layout;
using pdfocr::ocr::LanguageCache;
using pdfocr::ocr::PngPage;
using pdfocr::ocr::read_png;
using pdfocr::ocr::make_prompt;
using pdfocr::ocr::read_layout;
using pdfocr::ocr::sha256_hex;

using Json = openai::Json;
using namespace std::literals;

struct Options {
    static constexpr argparse::info argparse_info{
        .description = "Detect document languages using a vision model",
        .version = "0.1.0",
    };

    argparse::positional<std::filesystem::path> image{
        .help = "Input PNG image or corpus directory containing P*/images",
    };

    argparse::positional<std::filesystem::path> layout{
        .help = "Tesseract TSV, layout file or - for stdin (default: run OCR)",
        .required = false,
    };

    argparse::option<std::filesystem::path> db{
        .value = "pdfocr-idiomas.sqlite3",
        .help = "SQLite cache database",
    };

    argparse::option<std::string> volume_prefix{
        .value = "P",
        .help = "Volume directory prefix for batch mode",
    };

    argparse::option<std::string> model{
        .value = "gemma4:cloud",
        .help = "Model name",
        .env = "OLLAMA_MODEL",
    };

    argparse::option<std::optional<int>> max_tokens{
        .help = "Output token limit (2048 unless --defaults is used)",
    };

    bool image_first = false;
    bool text_first = false;
    bool native = false;
    bool generate = false;
    bool defaults = false;
    argparse::flag think{.help = "Enable model thinking"};
    argparse::flag index_pages{.help = "Index corpus pages in SQLite without OCR or model calls"};
    bool cache = true;
    bool refresh = false;
    bool dry_run = false;

    argparse::flag verbose{.short_name = 'v',
                           .help = "Print raw model response"};
};

void require(bool ok, std::string_view what) {
    if (!ok) {
        throw std::runtime_error(std::string(what));
    }
}

Layout load_layout(const Options &opts, const PngPage &page, const LanguageCache *cache,
                   const std::string &png_sha256) {
    if (!opts.layout->empty()) {
        if (*opts.layout == "-") {
            return read_layout(std::cin, page.width, page.height);
        }
        std::ifstream file(*opts.layout);
        require(file.is_open(), "Não foi possível abrir a geometria");
        return read_layout(file, page.width, page.height);
    }

    std::string key;
    if (cache) {
        cache->prepare_ocr_cache();
        key = pdfocr::ocr::ocr_layout_cache_key(pdfocr::ocr::tesseract_version(),
                                               png_sha256);
        if (!opts.refresh) {
            if (const auto hit = cache->lookup_tsv(key)) {
                std::istringstream in(*hit);
                return read_layout(in, page.width, page.height);
            }
        }
    }

    const auto tsv =
        "level\tpage_num\tblock_num\tpar_num\tline_num\tword_num\t"
        "left\ttop\twidth\theight\tconf\ttext\n"s +
        pdfocr::ocr::recognize_png(page.bytes).tsv;
    std::istringstream in(tsv);
    auto layout = read_layout(in, page.width, page.height);
    if (cache) {
        cache->save_tsv(key, tsv);
    }
    return layout;
}

Options load_options(int argc, char **argv) {
    dotenv::load_dotenv();
    auto opts = argparse::parse_or_exit<Options>(argc, argv);
    require(opts.native + opts.generate + opts.image_first + opts.text_first <=
                1,
            "Conflicting API modes");
    require(opts.cache || !opts.refresh, "--refresh conflicts with --no-cache");
    require(!*opts.max_tokens || **opts.max_tokens > 0,
            "--max-tokens deve ser maior que zero");
    if (!*opts.max_tokens && !opts.defaults) {
        opts.max_tokens.value = 2048;
    }
    return opts;
}

std::optional<LanguageCache> open_cache(const Options &opts) {
    if (!opts.cache || (opts.dry_run && !opts.layout->empty())) {
        return std::nullopt;
    }
    return std::optional<LanguageCache>{std::in_place, opts.db->string()};
}

void process_image(const Options &opts, const std::filesystem::path &image,
                   const LanguageCache *cache, bool batch) {
    const auto page = read_png(image);
    const auto png_sha256 = cache ? sha256_hex(page.bytes) : std::string{};
    if (cache && !opts.dry_run) {
        const bool indexed = cache->index_page(image, png_sha256);
        require(!opts.index_pages || indexed,
                "Esperado caminho VOLUME/images/VOLUME-NNN.png");
    }
    if (opts.index_pages) {
        return;
    }
    const auto layout = load_layout(opts, page, cache, png_sha256);
    const auto prompt = make_prompt(page.width, page.height, layout);
    if (opts.dry_run && !batch) {
        std::println("{}", prompt);
        return;
    }
    Json result = prompt;
    if (!opts.dry_run) {
        const pdfocr::ocr::DetectorOptions detector{
            .endpoint = dotenv::value_or("OLLAMA_BASE_URL", "http://127.0.0.1:11434/v1/"),
            .model = *opts.model,
            .max_tokens = *opts.max_tokens,
            .native = opts.native,
            .generate = opts.generate,
            .image_first = opts.image_first,
            .defaults = opts.defaults,
            .think = *opts.think,
            .refresh = opts.refresh,
            .verbose = *opts.verbose,
        };
        result = detect_languages(detector, page, layout, cache, png_sha256, prompt);
    }
    if (batch) {
        Json record = {{"image", image.string()},
                       {opts.dry_run ? "prompt" : "ranges", std::move(result)}};
        std::println("{}", record.dump());
    } else {
        std::println("{}", result.dump());
    }
}

int process_corpus(const Options &opts, const LanguageCache *cache) {
    namespace fs = std::filesystem;
    bool found = false;
    std::size_t failures = 0;
    for (const auto &volume : fs::directory_iterator(*opts.image)) {
        if (!volume.path().filename().string().starts_with(
                *opts.volume_prefix) ||
            !volume.is_directory()) {
            continue;
        }
        const auto images = volume.path() / "images";
        if (!fs::is_directory(images)) {
            continue;
        }
        for (const auto &image : fs::directory_iterator(images)) {
            if (image.path().extension() != ".png" ||
                !image.is_regular_file()) {
                continue;
            }
            found = true;
            try {
                process_image(opts, image.path(), cache, true);
            } catch (const std::exception &e) {
                ++failures;
                std::println(std::cerr, "Erro: {}: {}", image.path().string(),
                             e.what());
            }
        }
    }
    require(found, std::format("Nenhuma imagem encontrada em {}*/images/*.png",
                               *opts.volume_prefix));
    if (failures > 0) {
        std::println(std::cerr, "Lote concluído com {} imagem(ns) com erro.",
                     failures);
        return 1;
    }
    return 0;
}

int main(int argc, char **argv) try {
    const auto opts = load_options(argc, argv);
    const bool batch = std::filesystem::is_directory(*opts.image);
    require(!opts.index_pages || (opts.cache && !opts.refresh && !opts.dry_run &&
                                  opts.layout->empty()),
            "--index-pages exige cache e não aceita TSV, --refresh ou --dry-run");
    require(
        !batch || opts.layout->empty(),
        "O modo lote gera o layout de cada imagem e não aceita TSV externo");
    const auto cache = open_cache(opts);
    const auto *cache_db = cache ? &*cache : nullptr;
    if (batch) {
        return process_corpus(opts, cache_db);
    }
    process_image(opts, *opts.image, cache_db, false);
    return 0;
} catch (const std::exception &e) {
    std::println(std::cerr, "Erro: {}", e.what());
    return 1;
}
