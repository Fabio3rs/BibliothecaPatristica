export module pdfocr.ocr.png;

import std;

namespace pdfocr::ocr {

namespace {
void require(bool ok, std::string_view what) {
    if (!ok) {
        throw std::runtime_error(std::string(what));
    }
}

} // namespace

export struct PngPage {
    std::string bytes;
    int width, height;
};

export PngPage read_png(const std::filesystem::path &path) {
    std::ifstream in(path, std::ios::binary | std::ios::ate);
    require(in.is_open(), "Não foi possível abrir o PNG");

    const std::streamsize size = in.tellg();
    require(size >= 33, "Esperado um arquivo PNG");

    in.seekg(0);

    std::string bytes;
    bytes.resize_and_overwrite(static_cast<std::size_t>(size),
                               [&](char *data, std::size_t) noexcept {
                                   in.read(data, size);
                                   return static_cast<std::size_t>(in.gcount());
                               });

    require(in.good(), "Falha na leitura do PNG");

    require(bytes.starts_with("\x89PNG\r\n\x1a\n") &&
                bytes.compare(12, 4, "IHDR") == 0,
            "Esperado um arquivo PNG");

    auto dim = [&](int pos) {
        unsigned x = 0;

        for (int i = 0; i < 4; ++i) {
            x = (x << 8) | static_cast<unsigned char>(bytes[pos + i]);
        }

        require(x > 0 && x <= 2147483647u, "Dimensão inválida");

        return static_cast<int>(x);
    };

    const int w = dim(16), h = dim(20);

    return {std::move(bytes), w, h};
}

} // namespace pdfocr::ocr
