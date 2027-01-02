#!/usr/bin/env -S cxx_execute --package=openssl
import std;
import openai;
import pdfocr.ocr.retry_benchmark;
using namespace pdfocr::ocr::bench;
int main() {
    auto a = align(U"abc", U"xxabczz");
    if (a.local != 1 || a.lcs != 1 || std::abs(a.edit - 3. / 7) > 1e-6 || align(U"", U"a").local != 0 ||
        align(U"abc", U"adc").lcs != 2. / 3 || overlap(U"aaa", U"aa", 2) != 0.5 ||
        overlap(U"abc abc", U"abc", 0) != 0.5 || normalize("É  ﬁ ܐܲ") != U"e fi ܐ") {
        return 1;
    }
    auto g = openai::Json::parse(
        R"({"decision":"review","source":"icu","gain":15,"coverage":0.8,"expected_script":"Syriac","original":{"letters":40,"support":0,"script":"Latin"},"candidate":{"letters":30,"script_letters":27,"confidence":65,"support":0.3,"script":"Syriac"}})");
    if (policy(g) != "ABCD") {
        return 2;
    }
    g["candidate"]["confidence"] = 55;
    if (policy(g) != "AB") {
        return 3;
    }
    g["reason"] = "line_assignment";
    return !policy(g).empty();
}
