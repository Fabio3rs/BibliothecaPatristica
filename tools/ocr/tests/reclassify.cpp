#!/usr/bin/env -S cxx_execute

import std;
import pdfocr.ocr.editorial;
import pdfocr.ocr.reclassify;

using namespace pdfocr::ocr;

int main() {
    auto refs = editorial_sources(R"(<pagina><bloco script="latino" bbox="50,100,900,400">
        ܕܦܚܝܡܗ ܐܝܟ ܕܐܝܬ ܗܘܐ ܒܗ ܒܫܪܪܐ ܬܠܡܝܕܗ</bloco></pagina>)", true);
    const retry::Bounds crop{60, 80, 920, 210};
    auto hit = retry::match(refs, crop, U"Bad OCR");
    if (hit.index != 1 || hit.evidence.script != "Syriac" ||
        retry::inspect(retry::letters("ܐܒ abc")).dominant() ||
        retry::support(U"aaaaaa", U"aaa") != 0.25 ||
        !retry::suggest(20, 60, 30, hit.evidence, "Syriac", 0, 0.2) ||
        retry::suggest(20, 60, 30, hit.evidence, "Latin", 0, 0.2) ||
        retry::suggest(20, 28, 30, hit.evidence, "Syriac", 0, 0.2) ||
        retry::suggest(20, 80, 200, hit.evidence, "Syriac", 0, 0.2)) {
        return 1;
    }
    refs.push_back(refs.front());
    if (retry::match(refs, crop, U"Bad OCR").index != 0) {
        return 1;
    }
    std::println("reclassify OK");
}
