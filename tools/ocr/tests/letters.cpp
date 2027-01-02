#!/usr/bin/env -S cxx_execute --package=opencv4
// Partes puras do extrator de letras. Não usa banco nem Tesseract.
#include <opencv2/imgproc.hpp>
import std;
import pdfocr.ocr.letters;

namespace lt = pdfocr::ocr::letters;

void check(bool ok, std::string_view what) {
    if (!ok) {
        throw std::runtime_error("falhou: " + std::string(what));
    }
}

int main() try {
    const auto greek = lt::letters_of("Ἐν ἀρχῇ, 12");
    check(greek.size() == 6 && greek[0].base == U'Ε' && greek[0].full == "Ἐ",
          "letra com sinais, sem pontuação nem números");
    check(lt::letters_of("ا\u0640ب").size() == 2, "tatweel não é letra");

    const auto counts = lt::script_counts("ܫܠܡܐ pax");
    check(counts.at(lt::script_code("Syriac")) == 4 &&
              counts.at(lt::script_code("Latin")) == 3,
          "contagem por escrita Unicode");

    // A linha é um trecho da página e tem um erro de leitura.
    const auto line = lt::letters_of("omnia uincit");
    const auto a = lt::align(line, lt::letters_of("xx yy omnia vincit amor"));
    check(a.matched == 10 && a.match[5] == -1 && a.match[0] == 4,
          "alinhamento local");

    // Alef e reh não ligam à esquerda.
    const auto groups = lt::joined_groups(lt::letters_of("الارض"));
    check(groups.size() == 4 && groups[1].size() == 2, "ligação árabe");
    check(lt::joined_groups(lt::letters_of("ܫܠܡܐ")).size() == 1,
          "ligação siríaca");

    auto shape = [](int kind) {
        cv::Mat1b ink(30, 24, uchar(0));
        if (kind == 0) {
            cv::circle(ink, {12, 15}, 9, 255, 3);
        } else {
            cv::line(ink, {4, 2}, {4, 27}, 255, 4);
            cv::line(ink, {4, 27}, {22, 27}, 255, 4);
        }
        return ink;
    };
    std::map<std::string, std::vector<lt::Sample>> samples;
    for (int i = 0; i < 10; ++i) {
        samples["o"].push_back({"o", shape(0)});
        samples["L"].push_back({"L", shape(1)});
    }
    samples["o"].push_back({"o", shape(1)});
    samples["raro"].push_back({"raro", shape(0)});
    lt::keep_consistent(samples);
    check(samples.size() == 2 && samples["o"].size() == 10 &&
              samples["L"].size() == 10,
          "forma de outra letra e rótulo raro saem");
    std::println("ok");
    return 0;
} catch (const std::exception &e) {
    std::println(std::cerr, "{}", e.what());
    return 1;
}
