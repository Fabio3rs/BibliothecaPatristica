#!/usr/bin/env -S cxx_execute

import std;
import pdfocr.ocr.layout;
import pdfocr.ocr.language_ranges;
import pdfocr.ocr.regions;

using namespace pdfocr::ocr;

int main() {
    std::istringstream in(
        "line block left top width height occupancy max_gap\n"
        "L1 B1 10 10 40 10 80 0\n"
        "L2 B1 11 25 40 10 80 0\n"
        "L3 B1 80 26 40 10 80 0\n"
        "L4 B1 81 41 40 10 80 0\n"
        "L5 B2 81 56 40 10 80 0\n"
        "L6 B2 81 71 40 10 80 0\n"
        "L7 B3 100 64 15 8 80 0\n");
    const auto layout = read_layout(in, 140, 100);
    const auto ranges = validate_language_ranges(
        R"([[1,1,["lat"]],[2,4,["grc"]],[5,6,["fra","lat"]],[7,7,["und"]]])",
        layout.count);
    const auto regions = plan_regions(layout, ranges);
    if (regions.size() != 5 || regions[0].first != 1 || regions[0].last != 2 ||
        regions[0].profile != "migne" || regions[0].box.width != 41 ||
        regions[1].first != 3 || regions[1].last != 4 ||
        regions[2].first != 5 || regions[2].last != 5 ||
        regions[2].profile != "fra+migne" || regions[3].first != 6 ||
        regions[4].first != 7 || !regions[4].profile.empty()) {
        throw std::runtime_error("Agrupamento incorreto de linhas OCR");
    }
    const auto mixed = validate_language_ranges(
        R"([[1,2,["gez","lat","grc"]],[3,7,["fra"]]])", layout.count);
    const auto profiles = plan_regions(layout, mixed, true);
    if (plan_regions(layout, mixed).front().profile != "gez+migne" ||
        profiles.front().profile != "Ethiopic+migne" ||
        comparison_profile(profiles.front()) != "Ethiopic+lat+grc" ||
        comparison_profile(profiles.back())) {
        throw std::runtime_error("Perfis de OCR misto incorretos");
    }
}
