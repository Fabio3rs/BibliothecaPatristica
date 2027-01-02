#!/usr/bin/env -S cxx_execute --package=openssl

import std;
import pdfocr.ocr.kg_prompts;

int main(int argc, char **argv) {
    if (argc < 2 || argc > 3 ||
        (argc == 3 && std::string_view(argv[2]) != "--full")) {
        std::println(stderr, "Uso: {} <chunk-page.json|-> [--full]", argv[0]);
        return 2;
    }
    try {
        std::ifstream file;
        if (std::string_view(argv[1]) != "-") {
            file.open(argv[1], std::ios::binary);
            if (!file) {
                throw std::runtime_error("Não foi possível abrir a página");
            }
        }
        auto &input =
            file.is_open() ? static_cast<std::istream &>(file) : std::cin;
        const std::string raw(std::istreambuf_iterator<char>{input}, {});
        for (const auto &line : pdfocr::ocr::kg::prompts(raw, argc == 3)) {
            std::println("{}", line);
        }
        return std::cout.good() ? 0 : 1;
    } catch (const std::exception &error) {
        std::println(stderr, "kg-prompts: {}", error.what());
        return 1;
    }
}
