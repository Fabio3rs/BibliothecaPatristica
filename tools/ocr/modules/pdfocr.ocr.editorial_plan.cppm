export module pdfocr.ocr.editorial_plan;

import std;
import openai;
import pdfocr.ocr.editorial;
import pdfocr.ocr.page;
import pdfocr.ocr.cache_digest;

namespace pdfocr::ocr {
namespace {
using Json = openai::Json;
using Rect = std::array<int, 4>;

bool contains_center(Rect r, Rect line) {
    const int x = line[0] + line[2], y = line[1] + line[3];
    return 2 * r[0] <= x && x <= 2 * r[2] && 2 * r[1] <= y && y <= 2 * r[3];
}

Rect unite(Rect a, Rect b) {
    return {std::min(a[0], b[0]), std::min(a[1], b[1]),
            std::max(a[2], b[2]), std::max(a[3], b[3])};
}

Rect pixels(Rect b, int w, int h) {
    return {int(b[0] * 1LL * w / 1000), int(b[1] * 1LL * h / 1000),
            int((b[2] * 1LL * w + 999) / 1000), int((b[3] * 1LL * h + 999) / 1000)};
}
}

export openai::Json editorial_plan(const ReconstructedPage &page, const std::string &xml) {
    const auto sources = editorial_sources(xml, page.editorial_greek_fold);
    const auto data = Json::parse(page_json(page));
    const auto &g = page.geometry;
    Json lines = Json::array(), blocks = Json::array(), candidates = Json::array();
    std::vector<Rect> boxes;
    std::map<std::pair<int, std::string>, std::vector<int>> groups;
    int anchors = 0;
    for (const auto &part : data.at("blocks")) {
        const auto zone = part.at("zone").get<std::string>();
        for (const auto &line : part.at("lines")) {
            const int id = static_cast<int>(lines.size());
            const auto [x, y, w, h] = line.at("bbox").get<Rect>();
            const Rect box{x, y, x + w, y + h};
            boxes.push_back(box);
            const int source = line.at("aligned").get<bool>() ? line.at("candidate_block").get<int>() : 0;
            if (source) {
                groups[{source, zone}].push_back(id);
                ++anchors;
            }
            const bool noisy = line.at("low_confidence") == true || line.at("status") != "ok";
            lines.push_back({{"id", id}, {"source_row", line.at("source_row")}, {"zone", zone},
                             {"box", box}, {"source", source}, {"text", line.at("text")},
                             {"alignment", line.at("alignment")}, {"noisy", noisy},
                             {"confidence", line.at("mean_confidence")}, {"status", line.at("status")},
                             {"profile", line.at("profile")}, {"span", line.value("reference_span_normalized", Json(nullptr))}});
            if (noisy || !source) {
                candidates.push_back({{"line", id}, {"box", box}, {"profile", line.at("profile")},
                                      {"reason", noisy ? "weak_ocr" : "unaligned"}});
            }
        }
    }

    int outside = 0, missing = 0, areas = 0;
    for (std::size_t i = 0; i < sources.size(); ++i) {
        const int index = static_cast<int>(i + 1);
        const auto &src = sources[i];
        const auto llm = src.box ? Json(pixels(*src.box, g.width, g.height)) : Json(nullptr);
        Json regions = Json::array(), gaps = Json::array(), outliers = Json::array();
        std::vector<std::pair<std::size_t, std::size_t>> spans;
        for (const auto &[key, ids] : groups) {
            if (key.first != index) {
                continue;
            }
            auto box = boxes.at(ids.front());
            for (const int id : ids) {
                box = unite(box, boxes[id]);
                if (!llm.is_null() && !contains_center(llm.get<Rect>(), boxes[id])) {
                    outliers.push_back(id);
                    ++outside;
                }
                if (!lines[id]["span"].is_null()) {
                    spans.push_back(lines[id]["span"].get<std::pair<std::size_t, std::size_t>>());
                }
            }
            Json inside = Json::array(), foreign = Json::array();
            for (std::size_t j = 0; j < boxes.size(); ++j) {
                if (!contains_center(box, boxes[j])) {
                    continue;
                }
                if (lines[j]["source"] == 0) {
                    inside.push_back(j);
                } else if (lines[j]["source"] != index) {
                    foreign.push_back(j);
                }
            }
            regions.push_back({{"zone", key.second}, {"box", box}, {"anchors", ids},
                               {"unresolved", inside}, {"foreign", foreign}});
            ++areas;
        }
        // Uncovered text may reflect an omission, different readings or bad geometry.
        std::ranges::sort(spans);
        std::size_t cursor = 0;
        auto gap = [&](std::size_t end) {
            if (end > cursor) {
                gaps.push_back({cursor, end});
            }
        };
        for (const auto &[begin, end] : spans) {
            gap(begin);
            cursor = std::max(cursor, end);
        }
        gap(src.length);
        if (regions.empty()) {
            ++missing;
        }
        blocks.push_back({{"id", index}, {"tipo", src.type}, {"llm_box", llm},
                          {"regions", regions}, {"outside_llm", outliers},
                          {"length", src.length}, {"uncovered", gaps},
                          {"partial_edges", spans.empty() || spans.front().first > 0 || cursor < src.length}});
    }
    return {{"schema", "ocr-editorial-plan-v1"}, {"image", page.image},
            {"png_sha256", page.png_sha256}, {"xml_sha256", sha256_hex(xml)},
            {"width", g.width}, {"height", g.height}, {"coordinates", "xyxy_px"},
            {"greek_fold", page.editorial_greek_fold}, {"classification_key", page.classification_key},
            {"tesseract_version", page.engine_version}, {"review_only", true},
            {"summary", {{"anchors", anchors}, {"outside_llm", outside},
                         {"regions", areas}, {"unanchored_blocks", missing}}},
            {"lines", lines}, {"blocks", blocks}, {"retry_candidates", candidates}};
}
}
