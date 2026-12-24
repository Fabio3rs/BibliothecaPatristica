#!/usr/bin/env -S cxx_execute

import std;
import pdfocr.ocr.tesseract;

int main(int argc, char **argv) {
    if (argc < 2) {
        return 1;
    }

    auto result = pdfocr::ocr::recognize_file(argv[1]);

    std::println("{}", result.tsv);

    std::ofstream("/tmp/po771.tsv") << result.tsv;
    std::ofstream("/tmp/po771.hocr") << *result.hocr;
}
