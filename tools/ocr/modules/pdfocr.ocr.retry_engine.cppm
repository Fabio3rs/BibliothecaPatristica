export module pdfocr.ocr.retry_engine;

import std;
import sqlite3;
import openai;
import pdfocr.ocr.cache_digest;
import pdfocr.ocr.editorial;
import pdfocr.ocr.layout;
import pdfocr.ocr.osd;
import pdfocr.ocr.reclassify;
import pdfocr.ocr.tesseract;
import pdfocr.ocr.tsv;
import pdfocr.ocr.volume;

namespace pdfocr::ocr::retry {
namespace fs = std::filesystem;
using Json = openai::Json;

export struct Reference {
    std::vector<EditorialSource> blocks;
    Json source = nullptr;
};

export Reference lookup(const fs::path &path, const fs::path &image, const Json &data) {
    const auto name = image.stem().string();
    const auto start = name.find_last_not_of("0123456789") + 1;
    const auto number = std::stoi(name.substr(start));
    const auto volume_id = image.parent_path().parent_path().filename().string();
    auto db = sqlite3_open_v2(path.string(), SQLITE_OPEN_READONLY);
    if (const int rc = sqlite3_busy_timeout(db, 5000); rc != SQLITE_OK) {
        throw sqlite3_error(rc, db.get());
    }
    auto q = sqlite3_prepare_v2(db, R"(
        SELECT r.id, e.engine, r.text_content, r.text_hash
        FROM ocr_results r JOIN ocr_engine_versions e ON e.id=r.engine_version_id
        WHERE r.volume_id=?1 AND r.page_num=?2 AND r.image_hash=?3
        AND (e.engine IN ('openai','ollama') OR
             (e.engine IN ('unknown','filesystem_reconciliation') AND r.text_hash=?4))
        ORDER BY (r.text_hash=?4) DESC, r.is_current DESC, r.id DESC)");
    const auto png = data.at("png_sha256").get<std::string>();
    const auto ref = data.at("inputs").at("reference").get<std::string>();
    for (int rc : {sqlite3_bind_text(q, 1, volume_id), sqlite3_bind_int(q, 2, number),
                   sqlite3_bind_text(q, 3, png), sqlite3_bind_text(q, 4, ref)}) {
        if (rc != SQLITE_OK) {
            throw sqlite3_error(rc, db.get());
        }
    }
    for (;;) {
        const int rc = sqlite3_step(q);
        if (rc == SQLITE_DONE) {
            return {};
        }
        if (rc != SQLITE_ROW) {
            throw sqlite3_error(rc, db.get());
        }
        const std::string xml(sqlite3_column_string_view(q, 2));
        const auto hash = sha256_hex(xml);
        if (hash != sqlite3_column_string_view(q, 3)) {
            continue;
        }
        try {
            return {editorial_sources(xml, true),
                    {{"result_id", sqlite3_column_int64(q, 0)},
                     {"engine", std::string(sqlite3_column_string_view(q, 1))},
                     {"text_sha256", hash}}};
        } catch (const std::invalid_argument &) {
            continue;
        }
    }
}

struct Group {
    double sum = 0;
    int words = 0;
    std::vector<int> lines;
    std::vector<std::size_t> positions;
    std::string text;
    void add(double confidence) {
        if (confidence >= 0) {
            sum += confidence;
            ++words;
        }
    }
    double mean() const {
        return words ? sum / words : 0;
    }
    Json stats(const std::string &profile, const retry::Evidence &ev) const {
        return {{"profile", profile}, {"text", text}, {"words", words},
                {"confidence", words ? Json(mean()) : Json(nullptr)},
                {"script", ev.script}, {"script_letters", ev.count}, {"letters", ev.total}};
    }
};

export struct Counts {
    std::size_t groups;
    int trials, suggestions, errors;
};

export bool covered(std::string_view profile, std::string_view model, std::string_view script) {
    for (auto part : std::views::split(profile, '+')) {
        const std::string_view name(part);
        if (name == model || (script == "Latin" &&
            (name == "fra" || name == "lat" || name == "eng" || name == "deu" || name == "ita")) ||
            (script == "Greek" && (name == "grc" || name == "ell"))) {
            return true;
        }
    }
    return false;
}

export Counts evaluate(const Json &data, const fs::path &image, std::string_view bytes,
                       const Reference &ref, int threshold,
                       const std::function<void(Json &, std::span<const std::size_t>,
                                                const std::string &)> &emit, osd::Engine *detector = nullptr) {
    using Key = std::tuple<int, retry::Bounds, std::string, int>;
    std::map<Key, Group> groups;
    std::size_t index = 0;
    for (const auto &block : data.at("blocks")) {
        for (const auto &line : block.at("lines")) {
            ++index;
            if (line.at("ocr_bbox").is_null()) {
                continue;
            }
            auto &g = groups[{block.at("source_block_row").get<int>(),
                              line.at("ocr_bbox").get<retry::Bounds>(),
                              line.at("profile").get<std::string>(), line.at("psm").get<int>()}];
            g.positions.push_back(index - 1);
            g.lines.push_back(line.at("source_id").get<int>());
            g.text += line.at("text").get<std::string>() + "\n";
            for (const auto &w : line.at("words")) {
                g.add(w.at("confidence").get<double>());
            }
        }
    }
    TesseractPage page(bytes);
    std::optional<ScriptDetector> fallback;
    auto raster = detector ? osd::decode(bytes) : osd::Image{};
    if (detector && !raster) {
        throw std::runtime_error("PNG inválido para OSD");
    }
    int trials = 0, suggestions = 0, errors = 0;
    for (const auto &[key, g] : groups) {
        const auto &[block, box, profile, psm] = key;
        const auto [x, y, w, h] = box;
        if (!g.words || g.mean() >= threshold || (psm != 6 && psm != 7) ||
            w < 3 || h < 3 || x < 0 || y < 0 || x > page.width() - w || y > page.height() - h) {
            continue;
        }
        const auto original = retry::letters(g.text);
        const auto before = retry::inspect(original);
        const auto norm = [](int v, int size) { return int(1000LL * v / size); };
        const auto hit = retry::match(ref.blocks, {norm(x, page.width()), norm(y, page.height()),
                                      norm(x + w, page.width()), norm(y + h, page.height())}, original);
        Json row{{"image", image.string()}, {"png_sha256", data.at("png_sha256")},
                 {"source_block_row", block}, {"lines", g.lines}, {"bbox_xywh", box}, {"psm", psm}, {"reference", ref.source},
                 {"original", g.stats(profile, before)}, {"decision", "keep"}};
        std::string tsv;
        try {
            ScriptDetection target;
            std::u32string_view reference;
            if (detector) {
                auto crop = osd::crop(raster.get(), x, y, w, h);
                const auto found = detector->detect(crop.get());
                target = {osd::canonical_script(found.script), found.script_confidence, found.orientation};
                row["source"] = "osd_rescan";
                row["osd_confidence"] = target.confidence;
                row["orientation"] = target.orientation;
            } else if (hit.index) {
                target = {hit.evidence.script, 0, 0};
                reference = ref.blocks.at(hit.index - 1).letters;
                row["source"] = "icu";
                row["reference_block"] = hit.index;
                row["coverage"] = hit.coverage;
                row["original"]["support"] = hit.similarity;
            } else {
                if (!fallback) {
                    fallback.emplace(bytes);
                }
                target = fallback->detect({x, y, w, h});
                row["source"] = "osd";
                row["osd_confidence"] = target.confidence;
            }
            row["expected_script"] = target.script;
            const auto model = hit.index ? volume::script_profile(target.script)
                                         : volume::osd_profile(target, volume::Fallback::osd, g.lines.size());
            auto parts = std::views::split(profile, '+');
            if (!detector && before.total < 8 && g.words < 3) {
                row["reason"] = "short_crop";
            } else if (model.empty()) {
                row["reason"] = "insufficient_script_evidence";
            } else if (detector && covered(profile, model, target.script)) {
                row["reason"] = "already_in_profile";
            } else if (std::ranges::any_of(parts, [&](auto p) { return std::string_view(p) == model; })) {
                row["reason"] = "already_in_profile";
            } else {
                row["tested_profile"] = model;
                ++trials;
                Group candidate;
                candidate.text = page.recognize_region({x, y, w, h}, model, psm == 7, &tsv);
                if (!tsv.empty()) {
                    for (const auto &word : read_tsv_lossless(tsv, page.width(), page.height(), box)) {
                        if (word.level == 5 && !word.text.empty()) {
                            candidate.add(word.confidence);
                        }
                    }
                }
                const auto text = retry::letters(candidate.text);
                const auto after = retry::inspect(text);
                const double similarity = retry::support(text, reference);
                row["candidate"] = candidate.stats(model, after);
                if (hit.index) {
                    row["candidate"]["support"] = similarity;
                }
                if (candidate.words) {
                    row["gain"] = candidate.mean() - g.mean();
                }
                if ((!hit.index || similarity > 0) &&
                    retry::suggest(g.mean(), candidate.mean(), before.total, after,
                                   target.script, hit.similarity, similarity)) {
                    row["decision"] = "suggest";
                    ++suggestions;
                } else {
                    row["reason"] = "insufficient_gain_or_support";
                }
            }
        } catch (const std::exception &e) {
            row["error"] = e.what();
            ++errors;
        }
        emit(row, g.positions, tsv);
    }
    return {groups.size(), trials, suggestions, errors};
}
}
