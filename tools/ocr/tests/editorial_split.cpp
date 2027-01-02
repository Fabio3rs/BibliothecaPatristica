#!/usr/bin/env -S cxx_execute --package=openssl --optimization=2
import std;
import pdfocr.ocr.editorial_split;
import pdfocr.ocr.layout;
import pdfocr.ocr.editorial;
using namespace pdfocr::ocr;
int main() {
    const std::array<int, 4> ref{50, 30, 900, 60};
    if (!split::near({98, 137, 1189, 38}, ref, 1492, 2305, 25) ||
        split::near({97, 205, 1189, 56}, ref, 1492, 2305, 25) ||
        split::near({1390, 137, 90, 38}, ref, 1492, 2305, 25)) {
        return 1;
    }
    if (split::evidence("ܐ [ilegivel] ܒ [ilegível]") != U"ܐܒ") {
        return 3;
    }
    auto refs = split::merge_headers(editorial_sources(
        R"(<pagina><bloco tipo="cabecalho" bbox="80,60,140,80">481</bloco>)"
        R"(<bloco tipo="cabecalho" bbox="400,60,560,80">HOMÉLIE XCI.</bloco>)"
        R"(<bloco tipo="cabecalho" bbox="860,60,890,80">37</bloco>)"
        R"(<bloco tipo="cabecalho" bbox="900,110,980,140">Outra linha</bloco></pagina>)", true));
    if (refs.size() != 2 || refs[0].text != "481 HOMÉLIE XCI. 37" || refs[0].box->at(2) != 890) {
        return 4;
    }
    auto exact = split::score("[469] HOMÉLIE XCI. 25", "469 homelie xci 25");
    auto wrong = split::score("[469] HOMÉLIE XCL. 25", "[469] HOMÉLIE XCI. 25");
    if (exact != 1 || wrong >= 1 || !split::improved(.25, wrong) || split::improved(.95, exact) ||
        split::improved(0, .5) || split::latin("ܩܘܪܝܠܘܣ") || !split::latin("HOMÉLIE XCI.")) {
        return 2;
    }
}
