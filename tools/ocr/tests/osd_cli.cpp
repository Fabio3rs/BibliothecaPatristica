#!/usr/bin/env -S cxx_execute --package=openssl --optimization=2
// Confere o motor do benchmark contra `tesseract --psm 0` nos mesmos recortes.
// osd_cli.cpp DIRETORIO_DE_PNG TESSDATA MIN_CHARS [LIMITE]
#include <cstdio>
import std;
import leptonica;
import pdfocr.ocr.osd;

namespace fs = std::filesystem;
namespace osd = pdfocr::ocr::osd;

std::string quote(const std::string &text) {
    std::string out = "'";
    for (const char c : text) {
        out += c == '\'' ? "'\\''" : std::string(1, c);
    }
    return out + "'";
}

std::string output(const std::string &command) {
    std::unique_ptr<FILE, int (*)(FILE *)> pipe(popen(command.c_str(), "r"),
                                                pclose);
    if (!pipe) {
        throw std::runtime_error("popen falhou");
    }
    std::string text;
    std::array<char, 4096> buffer;
    while (const std::size_t n =
               fread(buffer.data(), 1, buffer.size(), pipe.get())) {
        text.append(buffer.data(), n);
    }
    return text;
}

std::string field(const std::string &text, std::string_view name) {
    const auto at = text.find(name);
    if (at == std::string::npos) {
        return "";
    }
    const auto begin = at + name.size() + 2;
    return text.substr(begin, text.find('\n', begin) - begin);
}

int main(int argc, char **argv) try {
    if (argc < 4) {
        std::println(std::cerr,
                     "uso: osd_cli.cpp PNGS TESSDATA MIN_CHARS [LIMITE]");
        return 2;
    }
    const int minimum = std::stoi(argv[3]);
    const std::size_t limit = argc > 4 ? std::stoul(argv[4]) : 60;
    std::vector<fs::path> files;
    for (const auto &entry : fs::directory_iterator(argv[1])) {
        if (entry.path().extension() == ".png") {
            files.push_back(entry.path());
        }
    }
    std::ranges::sort(files);
    if (files.size() > limit) {
        files.resize(limit);
    }
    std::atomic<std::size_t> next = 0;
    std::atomic<int> answered = 0, different = 0;
    std::mutex lock;
    {
        std::vector<std::jthread> pool;
        for (int k = 0; k < 8; ++k) {
            pool.emplace_back([&] {
                osd::Engine engine(argv[2], minimum);
                for (std::size_t i; (i = next++) < files.size();) {
                    const auto image = osd::decode(osd::read_bytes(files[i]));
                    const auto d = engine.detect(image.get());
                    const std::string text = output(std::format(
                        "OMP_THREAD_LIMIT=1 tesseract {} - --tessdata-dir {} "
                        "-l osd --psm 0 -c min_characters_to_try={} "
                        "2>/dev/null",
                        quote(files[i].string()), quote(argv[2]), minimum));
                    const std::string script = field(text, "Script"),
                                      turn =
                                          field(text, "Orientation in degrees");
                    const std::string confidence =
                        field(text, "Script confidence");
                    const bool same =
                        script.empty()
                            ? !d.ok
                            : d.ok && script == d.script &&
                                  std::stoi(turn) == d.orientation &&
                                  confidence ==
                                      std::format("{:.2f}",
                                                  d.script_confidence);
                    answered += d.ok;
                    if (!same) {
                        ++different;
                        std::scoped_lock guard(lock);
                        std::println("{}: api {} {} {:.2f} {} | cli {} {} {}",
                                     files[i].filename().string(), d.ok,
                                     d.script, d.script_confidence,
                                     d.orientation, script, confidence, turn);
                    }
                }
            });
        }
    }
    std::println("comparados {} | com resposta {} | diferentes {}",
                 files.size(), answered.load(), different.load());
    return different ? 1 : 0;
} catch (const std::exception &e) {
    std::println(std::cerr, "Falhou: {}", e.what());
    return 1;
}
