#!/usr/bin/env -S cxx_execute --package=openssl

import std;
import openai;
import pdfocr.ocr.page;
import pdfocr.ocr.xml;

using namespace pdfocr::ocr;
using Json = openai::Json;

int main() {
    const std::string tsv = "1\t1\t0\t0\t0\t0\t0\t0\t100\t100\t-1\t\n"
                            "2\t1\t1\t0\t0\t0\t10\t10\t60\t40\t-1\t\n"
                            "3\t1\t1\t1\t0\t0\t10\t10\t60\t40\t-1\t\n"
                            "4\t1\t1\t1\t1\t0\t10\t10\t60\t15\t-1\t\n"
                            "5\t1\t1\t1\t1\t1\t10\t10\t60\t15\t90\told\n"
                            "4\t1\t1\t1\t2\t0\t10\t30\t60\t15\t-1\t\n"
                            "5\t1\t1\t1\t2\t1\t10\t30\t60\t15\t90\told\n";
    auto plan = plan_page(tsv, 100, 100,
                          Json::parse(R"([[1,1,["lat"]],[2,2,["grc"]]])"));
    int calls = 0;
    std::string first = "A&B", second = "λόγος";
    int confidence = 50;
    auto read = [&](Box box, const std::string &profile, bool single,
                    std::string *out) {
        ++calls;
        if (profile != "migne" || (single && box.top != 30)) {
            throw std::runtime_error("Perfil ou recorte incorreto");
        }
        const auto &text = single ? second : first;
        *out = std::format("1\t1\t0\t0\t0\t0\t10\t{0}\t60\t{1}\t-1\t\n"
                           "2\t1\t1\t0\t0\t0\t10\t{0}\t60\t15\t-1\t\n"
                           "3\t1\t1\t1\t0\t0\t10\t{0}\t60\t15\t-1\t\n"
                           "4\t1\t1\t1\t1\t0\t10\t{0}\t60\t15\t-1\t\n"
                           "5\t1\t1\t1\t1\t1\t10\t{0}\t60\t15\t{3}\t{2}\n",
                           box.top, box.height, text, confidence);
        return text;
    };
    auto page = reconstruct_page(plan, read);
    const auto json = Json::parse(page_json(page));
    if (calls != 2 || page.needs_review() ||
        page.geometry.blocks[0].script != "desconhecido" ||
        page_text(page) != "A&B\nλόγος\n" || page.readings[1].psm != 7 ||
        page.readings[1].words.at(0).box.top != 30 ||
        !json["blocks"][0]["lines"][0]["low_confidence"].get<bool>() ||
        !write_page_xml(page.geometry).contains("A&amp;B\nλόγος")) {
        throw std::runtime_error("Falha no alinhamento ou na serialização");
    }
    auto check_script = [&](std::string a, std::string b,
                            std::string expected) {
        first = std::move(a);
        second = std::move(b);
        const auto sample = reconstruct_page(plan, read);
        if (sample.needs_review() ||
            sample.geometry.blocks[0].script != expected ||
            Json::parse(page_json(sample))["blocks"][0]["script"] != expected ||
            !write_page_xml(sample.geometry)
                 .contains("script=\"" + expected + "\"")) {
            throw std::runtime_error("Escrita incorreta, esperada " + expected);
        }
    };
    confidence = 60;
    check_script("LIVRE", "761", "latino");
    check_script("ἀρχή", "λόγος", "grego");
    check_script("λόγος", "verbum", "misto");
    check_script("école", "Α", "latino");
    check_script("123", "?!", "desconhecido");
    check_script("ለዓለም", "።", "ethiopico");
    check_script("ⲗⲟⲅⲟⲥ", ".", "copta");
    check_script("ܫܠܡܐ", ".", "siriaco");
    check_script("слово", ".", "cirilico");
    check_script("Հայ", ".", "armenio");
    check_script("كتاب", ".", "arabe");
    check_script("שלום", ".", "hebraico");
    check_script("ქართული", ".", "desconhecido");
    auto missing = plan_page(tsv, 100, 100,
                             Json::parse(R"([[1,1,["und"]],[2,2,["hye"]]])"));
    auto incomplete = reconstruct_page(
        std::move(missing),
        [](Box, const std::string &, bool, std::string *) -> std::string {
            throw std::runtime_error("modelo ausente");
        });
    if (!incomplete.needs_review() ||
        incomplete.readings[0].status != "uncertain" ||
        incomplete.readings[1].profile != "hye-calfa-n" ||
        incomplete.readings[1].status != "error" ||
        page_text(incomplete).contains("old")) {
        throw std::runtime_error("Falha no tratamento de lacunas");
    }
}
