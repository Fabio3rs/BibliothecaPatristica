#!/usr/bin/env -S cxx_execute --package=openssl --optimization=2
import std;
import pdfocr.ocr.rtl;
using namespace pdfocr::ocr::rtl;
int main() {
    auto f = fit(U"abcd", U"zzzabxdzzz", true);
    if (f.start != 3 || f.end != 7 || f.score != .75 ||
        f.substitutions != std::vector{std::pair{U'c', U'x'}}) {
        return 1;
    }
    if (reverse_clusters("ܐܲܒ") != "ܒܐܲ" || reverse_clusters("أَب") != "بأَ") {
        return 2;
    }
    auto modes = directions("ab cd\nef gh");
    if (modes["words"] != U"cdabghef" || modes["inside"] != U"badcfehg" || modes["lines"] != U"efghabcd" ||
        modes["all"] != U"hgfedcba") {
        return 3;
    }
    if (normalizations("É ܐܲ")[5] != U"eܐ" || fit(U"abcd", U"abxcd").score != .75) {
        return 4;
    }
    try {
        fit(U"", U"xyz");
        return 5;
    } catch (const std::invalid_argument &) {
    }
}
