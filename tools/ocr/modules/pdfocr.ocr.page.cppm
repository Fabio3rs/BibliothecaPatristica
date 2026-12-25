export module pdfocr.ocr.page;

import std;
import openai;
import pdfocr.ocr.png;
import pdfocr.ocr.cache_digest;
import pdfocr.ocr.language_cache;
import pdfocr.ocr.region_store;
import pdfocr.ocr.tesseract;
import pdfocr.ocr.layout;
import pdfocr.ocr.columns;
import pdfocr.ocr.page_plan;
export import pdfocr.ocr.reconstruction;

namespace pdfocr::ocr {
namespace fs = std::filesystem;

export ReconstructedPage
recognize_page(const fs::path &image,
               const fs::path &db = "pdfocr-idiomas.sqlite3",
               const fs::path &layout = {}, bool columns = true) {
    const auto png = read_png(image);
    const auto digest = sha256_hex(png.bytes);
    std::string tsv;
    if (layout.empty()) {
        auto cached = LanguageCache::read_cached_tsv(
            db, ocr_layout_cache_key(tesseract_version(), digest));
        if (!cached) {
            throw std::runtime_error("TSV original ausente no cache. Use "
                                     "--layout com o TSV da classificação");
        }
        tsv = std::move(*cached);
    } else {
        std::ifstream in(layout, std::ios::binary);
        if (!in) {
            throw std::runtime_error("TSV não encontrado");
        }
        tsv.assign(std::istreambuf_iterator<char>(in), {});
    }
    std::istringstream stream(tsv);
    const auto original = read_layout(stream, png.width, png.height);
    const auto source =
        cached_classification(db, digest, original, png.width, png.height);
    auto plan = plan_page(tsv, png.width, png.height, source.ranges, columns);
    TesseractPage raster(png.bytes);
    auto result = reconstruct_page(std::move(plan), raster);
    result.engine_version = tesseract_version();
    result.image = image.string();
    result.png_sha256 = digest;
    result.classification_key = source.key;
    return result;
}

export std::string page_json(const ReconstructedPage &page) {
    using Json = openai::Json;
    const auto &g = page.geometry;
    auto box = [](Box b) {
        return Json::array({b.left, b.top, b.width, b.height});
    };
    Json blocks = Json::array();
    for (const auto &b : g.blocks) {
        const auto zone = b.zone == ColumnZone::left     ? "left"
                          : b.zone == ColumnZone::right  ? "right"
                          : b.zone == ColumnZone::gutter ? "gutter"
                                                         : "common";
        blocks.push_back({{"zone", zone},
                          {"script", b.script},
                          {"source_block_row", b.source_block},
                          {"bbox", box(b.box)},
                          {"lines", Json::array()}});
    }
    for (const auto &r : page.readings) {
        const auto &line = page.line(r.target);
        Json words = Json::array();
        for (const auto &w : r.words) {
            words.push_back({{"text", w.text},
                             {"bbox", box(w.box)},
                             {"confidence", w.confidence}});
        }
        const auto confidence = r.mean_confidence();
        blocks[r.target.block]["lines"].push_back(
            {{"ocr_bbox", r.ocr_box ? box(*r.ocr_box) : Json(nullptr)},
             {"mean_confidence",
              confidence ? Json(*confidence) : Json(nullptr)},
             {"low_confidence", confidence && *confidence < 60.0},
             {"source_id", r.target.original_id},
             {"source_row", line.source_line},
             {"source_words", line.source_words},
             {"split", r.target.split},
             {"languages", r.target.languages},
             {"profile", r.profile},
             {"psm", r.psm},
             {"status", r.status},
             {"error", r.error},
             {"bbox", box(line.box)},
             {"text", line.text},
             {"words", std::move(words)}});
    }
    return Json{{"image", page.image},
                {"png_sha256", page.png_sha256},
                {"tesseract_version", page.engine_version},
                {"classification_key", page.classification_key},
                {"width", g.width},
                {"height", g.height},
                {"bbox_format", "xywh_px"},
                {"text", page_text(page)},
                {"needs_review", page.needs_review()},
                {"multiple_gutters", g.multiple_gutters},
                {"review_rows", g.review_lines},
                {"blocks", std::move(blocks)}}
        .dump();
}
} // namespace pdfocr::ocr
