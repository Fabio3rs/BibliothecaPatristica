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

export struct LayoutMissing : std::runtime_error {
    using std::runtime_error::runtime_error;
};

export struct PreparedPage {
    PagePlan plan;
    std::string image, bytes, png_sha256, classification_key, layout_sha256, ranges_sha256;
};

export PreparedPage
prepare_page(const fs::path &image,
             const fs::path &db = "pdfocr-idiomas.sqlite3",
             const fs::path &layout = {}, bool columns = true,
             bool allow_unclassified = false) {
    auto png = read_png(image);
    const auto digest = sha256_hex(png.bytes);
    std::string tsv;
    if (layout.empty()) {
        auto cached = LanguageCache::read_cached_tsv(
            db, ocr_layout_cache_key(tesseract_version(), digest));
        if (!cached) {
            throw LayoutMissing("TSV original ausente no cache. Use "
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
    RegionClassification source;
    try {
        source = cached_classification(db, digest, original, png.width, png.height);
    } catch (const ClassificationMissing &) {
        if (!allow_unclassified) {
            throw;
        }
        source.ranges = openai::Json::array({openai::Json::array(
            {1, original.count, openai::Json::array({"und"})})});
    }
    auto plan = plan_page(tsv, png.width, png.height, source.ranges, columns);
    return {std::move(plan), image.string(), std::move(png.bytes), digest,
            source.key, sha256_hex(tsv), sha256_hex(source.ranges.dump())};
}

export ReconstructedPage recognize_prepared(PreparedPage input) {
    TesseractPage raster(input.bytes);
    auto result = reconstruct_page(std::move(input.plan), raster);
    result.engine_version = tesseract_version();
    result.image = std::move(input.image);
    result.png_sha256 = std::move(input.png_sha256);
    result.classification_key = std::move(input.classification_key);
    return result;
}

export ReconstructedPage
recognize_page(const fs::path &image,
               const fs::path &db = "pdfocr-idiomas.sqlite3",
               const fs::path &layout = {}, bool columns = true) {
    return recognize_prepared(prepare_page(image, db, layout, columns));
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
        if (b.editorial_status != "disabled") {
            if (b.line_alignment) {
                blocks.back()["editorial_continuation"] = b.editorial_continuation;
            }
            blocks.back()["tipo"] = b.tipo;
            blocks.back()["editorial"] = {
                {"status", b.editorial_status},
                {"source_block", b.editorial_source ? Json(b.editorial_source) : Json(nullptr)},
                {"text_support", b.text_support},
                {"proximity", b.proximity ? Json(*b.proximity) : Json(nullptr)}};
        }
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
        if (line.alignment) {
            blocks[r.target.block]["lines"].back()["alignment"] = *line.alignment;
            auto &entry = blocks[r.target.block]["lines"].back();
            entry["candidate_block"] = line.candidate_block ? Json(line.candidate_block) : Json(nullptr);
            entry["aligned"] = line.aligned;
            if (line.reference_span) {
                entry["reference_span_normalized"] = *line.reference_span;
                entry["contextual"] = line.contextual;
            }
            entry["candidate_tipo"] = line.candidate_block ? Json(line.candidate_type) : Json(nullptr);
            entry["candidate_proximity"] = line.candidate_proximity ? Json(*line.candidate_proximity) : Json(nullptr);
        }
    }
    Json result{{"image", page.image},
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
                {"blocks", std::move(blocks)}};
    if (page.editorial_greek_fold) {
        result["editorial_greek_fold"] = true;
    }
    return result.dump();
}
} // namespace pdfocr::ocr
