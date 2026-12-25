#!/usr/bin/env -S cxx_execute
// ./dewarp.cpp pagina.png [diretorio-novo] [--slices 10] [--threshold 140 | --adaptive]
import std;
import pdfocr.ocr.dewarp;

using namespace std::literals;
using pdfocr::ocr::dewarp::Settings;

int number(std::string_view value, int lo, int hi) {
    int n{};
    auto [end, ec] = std::from_chars(value.data(), value.data() + value.size(), n);
    if (ec != std::errc{} || end != value.data() + value.size() || n < lo || n > hi) {
        throw std::runtime_error("Valor inválido: " + std::string(value));
    }
    return n;
}

Settings parse(int argc, char **argv) {
    Settings s;
    bool fixed = false;
    for (int i = 1; i < argc; ++i) {
        std::string_view arg = argv[i];
        if (arg == "--adaptive") {
            s.adaptive = true;
        } else if (arg == "--slices" && i + 1 < argc) {
            s.slices = number(argv[++i], 2, 20);
        } else if (arg == "--threshold" && i + 1 < argc) {
            fixed = true;
            s.threshold = number(argv[++i], 1, 255);
        } else if (arg.starts_with("-") || !s.out.empty()) {
            throw std::runtime_error("Argumento inválido ou incompleto: " + std::string(arg));
        } else if (s.input.empty()) {
            s.input = arg;
        } else {
            s.out = arg;
        }
    }
    if (s.input.empty() || (s.adaptive && fixed)) {
        throw std::runtime_error("Informe a imagem e escolha apenas um modo de binarização");
    }
    if (s.out.empty()) {
        s.out = s.input.stem().string() + "-dewarp";
    }
    return s;
}

int main(int argc, char **argv) try {
    if (argc == 1 || argv[1] == "--help"sv || argv[1] == "-h"sv) {
        std::cout << "Uso: ./dewarp.cpp imagem [diretorio-novo] [--slices 2..20] "
                     "[--threshold 1..255 | --adaptive]\n"
                     "Padrão: 10 faixas, limiar 140. A saída deve ser uma pasta "
                     "nova.\n";
        return argc == 1 ? 1 : 0;
    }
    const auto s = parse(argc, argv);
    return pdfocr::ocr::dewarp::run(s);
} catch (const std::exception &e) {
    std::cerr << "Erro: " << e.what() << '\n';
    return 1;
}
