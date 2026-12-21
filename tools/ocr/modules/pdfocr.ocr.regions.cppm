export module pdfocr.ocr.regions;

import std;
import openai;
import pdfocr.ocr.layout;

namespace pdfocr::ocr {

export struct Region {
    int first, last, block;
    Box box;
    std::string profile;
};

namespace {

std::string profile_for(const openai::Json &languages) {
    std::vector<std::string> models;
    for (const auto &language : languages) {
        auto model = language.get<std::string>();
        if (model == "und") {
            return {};
        }
        if (model == "lat" || model == "grc") {
            model = "migne";
        }
        if (std::ranges::find(models, model) == models.end()) {
            models.push_back(std::move(model));
        }
    }
    std::string profile;
    for (const auto &model : models) {
        if (!profile.empty()) {
            profile += '+';
        }
        profile += model;
    }
    return profile;
}

int right(Box b) { return b.left + b.width; }
int bottom(Box b) { return b.top + b.height; }

int horizontal_overlap(Box a, Box b) {
    return std::min(right(a), right(b)) - std::max(a.left, b.left);
}

Box enclosing_box(Box a, Box b) {
    const int left = std::min(a.left, b.left);
    const int top = std::min(a.top, b.top);
    return {left, top, std::max(right(a), right(b)) - left,
            std::max(bottom(a), bottom(b)) - top};
}

bool contains_foreign_line(const Layout &layout, Box box, int first, int last) {
    for (int id = 1; id <= layout.count; ++id) {
        if (id >= first && id <= last) {
            continue;
        }
        const auto other = layout.lines[id - 1].box;
        if (horizontal_overlap(box, other) > 0 &&
            std::min(bottom(box), bottom(other)) > std::max(box.top, other.top)) {
            return true;
        }
    }
    return false;
}

}

// Ranges must have passed validate_language_ranges for this layout.
export std::vector<Region> plan_regions(const Layout &layout,
                                        const openai::Json &ranges) {
    std::vector<Region> regions;
    for (const auto &range : ranges) {
        const int first = range[0].get<int>();
        const int last = range[1].get<int>();
        const auto profile = profile_for(range[2]);
        for (int id = first; id <= last; ++id) {
            const auto &[block, box] = layout.lines[id - 1];
            if (!regions.empty() && !profile.empty()) {
                auto &prev = regions.back();
                const auto prev_line = layout.lines[prev.last - 1].box;
                const auto merged = enclosing_box(prev.box, box);
                // Require substantial horizontal overlap and nearby baselines.
                if (prev.profile == profile && prev.block == block &&
                    box.top > prev_line.top &&
                    box.top - bottom(prev_line) <= std::max(box.height, prev_line.height) &&
                    horizontal_overlap(prev_line, box) >=
                        (std::min(box.width, prev_line.width) + 1LL) / 2 &&
                    !contains_foreign_line(layout, merged, prev.first, id)) {
                    prev.last = id;
                    prev.box = merged;
                    continue;
                }
            }
            regions.push_back({id, id, block, box, profile});
        }
    }
    return regions;
}

}
