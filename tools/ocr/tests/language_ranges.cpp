#!/usr/bin/env -S cxx_execute

import std;
import pdfocr.ocr.language_ranges;

using pdfocr::ocr::validate_language_ranges;

void expect_error(std::string_view response, std::string_view diagnosis) {
    try {
        validate_language_ranges(response, 3);
    } catch (const std::exception &e) {
        if (std::string_view(e.what()).contains(diagnosis)) {
            return;
        }
        throw;
    }
    throw std::runtime_error("Resposta inválida foi aceita");
}

int main() {
    const auto expected = R"([[1,3,["fra","lat"]]])";
    for (const auto response : {
             "[[1,3,[\"fra\",\"lat\"]]]",
             "```json\n[[1,1,[\"fra\",\"lat\"]],[2,3,[\"fra\",\"lat\"]]]\n```",
             "```json\r\n[[1,3,[\"fra\",\"lat\"]]]\r\n  ```  \r\nComentário.",
             "```json\n[[1,3,[\"fra\",\"lat\"]]]\n```\n"
             "Revisão:\n```json\n[[1,3,[\"grc\"]]]\n```",
             "[[1,3,[\"fra\",\"lat\"]]]\n```",
             "[[1,3,[\"fra\",\"lat\"]]]]",
         }) {
        if (validate_language_ranges(response, 3).dump() != expected) {
            throw std::runtime_error("Intervalos normalizados incorretamente");
        }
    }

    const auto added_codes = validate_language_ranges(
        R"([[1,1,["rus","hun"]],[2,2,["cu"]],[3,3,["chu"]]])", 3);
    if (added_codes.dump() != R"([[1,1,["rus","hun"]],[2,3,["chu"]]])") {
        throw std::runtime_error("Códigos adicionais normalizados incorretamente");
    }
    expect_error("[[1,3,[\"chu\",\"cu\"]]]", "Idioma inválido ou repetido");
    expect_error("```json\n[[1,3,[\"fra\"]]]", "Markdown incompleto");
    expect_error("```json\n[[1,2,[\"fra\"]]]\n```\nComentário.", "até a linha 2 de 3");
    expect_error("```json\n[[1,3,[\"fra\"]]\n```\nComentário.", "parse error");
    expect_error("[[1,3,[\"fra\"]]", "parse error");
    expect_error("[[2,3,[\"fra\"]]]", "esperava início em 1, recebeu 2");
    expect_error("[[1,2,[\"fra\"]],[2,3,[\"lat\"]]]", "esperava início em 3, recebeu 2");
    expect_error("[[1,2,[\"fra\"]]]", "até a linha 2 de 3");
    expect_error("[[1,18446744073709551615,[\"fra\"]]]", "Fim inválido");
    expect_error("[[1,3,[\"zzz\"]]]", "Idioma inválido");
    expect_error("[[1,3,[\"und\",\"fra\"]]]", "und misturado");
}
