export module pdfocr.ocr.jev_image;

import std;
import leptonica;

namespace pdfocr::ocr::jev {
export constexpr int preprocessing_version = 2;
constexpr int min_side = 280;
constexpr int max_side = 1568;

export struct PreparedImage {
    std::string bytes;
    int source_width{}, source_height{}, width{}, height{};
};

struct PixDeleter {
    void operator()(Pix *p) const noexcept { pixDestroy(&p); }
};
using Image = std::unique_ptr<Pix, PixDeleter>;

Image checked(Pix *p) {
    if (!p) {
        throw std::runtime_error("unsupported_image");
    }
    return Image(p);
}

[[nodiscard]] Image pad_for_jev(Pix *src) {
    const int dx = std::max(0, min_side - pixGetWidth(src));
    const int dy = std::max(0, min_side - pixGetHeight(src));
    if (dx == 0 && dy == 0) {
        return checked(pixClone(src));
    }
    return checked(pixAddBlackOrWhiteBorder(src, dx / 2, dx - dx / 2, dy / 2,
                                            dy - dy / 2, L_GET_WHITE_VAL));
}

export PreparedImage prepare_image(const std::string &source) {
    if ((!source.starts_with("\x89PNG\r\n\x1a\n") &&
         !source.starts_with("\xff\xd8\xff")) ||
        source.size() > 16 * 1024 * 1024) {
        throw std::runtime_error("unsupported_image");
    }
    auto pix = checked(pixReadMem(
        reinterpret_cast<const unsigned char *>(source.data()), source.size()));
    const int w = pixGetWidth(pix.get()), h = pixGetHeight(pix.get());
    const int longest = std::max(w, h);
    if (longest <= max_side && std::min(w, h) >= min_side) {
        return {source, w, h, w, h};
    }
    // Normaliza a paleta antes de criar a borda. Branco deve ser opaco.
    if (pixGetColormap(pix.get())) {
        pix = checked(pixRemoveColormap(pix.get(), REMOVE_CMAP_BASED_ON_SRC));
    }
    if (pixGetSpp(pix.get()) == 4) {
        pix = checked(pixRemoveAlpha(pix.get()));
    }
    if (longest > max_side) {
        auto fit = [&](int side) {
            return std::max(1, static_cast<int>(std::lround(
                                   double(side) * max_side / longest)));
        };
        pix = checked(pixScaleToSize(pix.get(), fit(w), fit(h)));
    }
    auto padded = pad_for_jev(pix.get());
    unsigned char *data = nullptr;
    std::size_t size = 0;
    const auto rc = pixWriteMemPng(&data, &size, padded.get(), 0);
    std::unique_ptr<unsigned char, void (*)(void *)> buffer(data, lept_free);
    if (rc || !buffer || !size || size > 16 * 1024 * 1024) {
        throw std::runtime_error("encoding");
    }
    return {std::string(reinterpret_cast<const char *>(buffer.get()), size), w,
            h, pixGetWidth(padded.get()), pixGetHeight(padded.get())};
}
} // namespace pdfocr::ocr::jev

namespace pdfocr::ocr::jev {
// Perfil vertical do recorte original. Faixas curtas de tinta isolada
// (acentos, pontos) não devem contar como uma segunda linha.
export bool single_row(const std::string &source) {
    auto pix = checked(pixReadMem(
        reinterpret_cast<const unsigned char *>(source.data()), source.size()));
    auto gray = checked(pixConvertTo8(pix.get(), 0));
    auto ink = checked(pixThresholdToBinary(gray.get(), 128));
    std::unique_ptr<NUMA, void (*)(NUMA *)> rows(
        pixCountPixelsByRow(ink.get(), nullptr),
        [](NUMA *p) { numaDestroy(&p); });
    if (!rows) {
        throw std::runtime_error("unsupported_image");
    }
    int n = pixGetHeight(ink.get());
    std::vector<int> counts(n + 2), profile(n);
    for (int i = 0; i < n; ++i) {
        if (numaGetIValue(rows.get(), i, &counts[i + 1])) {
            throw std::runtime_error("unsupported_image");
        }
    }
    for (int i = 0; i < n; ++i) {
        profile[i] = counts[i] + 2 * counts[i + 1] + counts[i + 2];
    }
    auto peak = std::ranges::max(profile);
    for (double threshold : {.45, .55}) {
        int first = -1, last = -1, bands = 0;
        for (int i = 0; i < n; ++i) {
            if (profile[i] <= threshold * peak) {
                continue;
            }
            if (first < 0 || i - last > 3) {
                if (first >= 0 && last - first >= 3) {
                    ++bands;
                }
                first = i;
            }
            last = i;
        }
        if (bands + (last - first >= 3) != 1) {
            return false;
        }
    }
    return true;
}
} // namespace pdfocr::ocr::jev
