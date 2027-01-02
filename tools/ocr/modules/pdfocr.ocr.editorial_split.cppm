export module pdfocr.ocr.editorial_split;
import std;
import icu_uc;
import pdfocr.ocr.layout;
import pdfocr.ocr.editorial;
import pdfocr.ocr.reclassify;
import pdfocr.ocr.retry_benchmark;

namespace pdfocr::ocr::split {
// Omit explicit editorial gaps only when measuring the reference.
export std::u32string evidence(std::string text) {
    for (std::string_view marker : {"[ilegivel]", "[ilegível]"}) {
        for (auto pos = text.find(marker); pos != std::string::npos; pos = text.find(marker, pos)) {
            text.erase(pos, marker.size());
        }
    }
    return retry::letters(text);
}

export bool near(Box line, std::array<int, 4> ref, int width, int height, int tolerance) {
    if (width <= 0 || height <= 0 || line.width <= 0 || line.height <= 0) {
        return false;
    }
    double x = 1000. * line.left / width, w = 1000. * line.width / width;
    double cy = 1000. * (line.top + line.height * .5) / height;
    double overlap = std::min(x + w, double(ref[2])) - std::max(x, double(ref[0]));
    return overlap >= .60 * w && cy >= ref[1] - tolerance && cy <= ref[3] + tolerance;
}

// Keep the pagination and Roman numerals when comparing short editorial headings.
export std::u32string key(const std::string &s) {
    UErrorCode status = U_ZERO_ERROR;
    auto nfkd = icu_74::Normalizer2::getNFKDInstance(status);
    if (!nfkd || status > U_ZERO_ERROR) {
        throw std::runtime_error("ICU NFKD indisponível");
    }
    auto t =
        nfkd->normalize(icu_74::UnicodeString::fromUTF8(icu_74::StringPiece(s.data(), s.size())), status);
    if (status > U_ZERO_ERROR) {
        throw std::runtime_error("Erro Unicode");
    }
    t.foldCase();
    std::u32string out;
    for (int i = 0; i < t.length();) {
        auto c = t.char32At(i);
        i += 1 + (c > 65535);
        if (u_isalnum(c)) {
            out += c;
        }
    }
    return out;
}
export double score(const std::string &text, const std::string &reference) {
    auto a = key(text), b = key(reference);
    if (a.size() > 256 || b.size() > 256 || b.size() < 6) {
        return 0.;
    }
    return bench::align(a, b).edit;
}
export bool latin(const std::string &text) {
    auto ev = retry::inspect(retry::letters(text));
    return ev.script == "Latin" && ev.count >= 5 && ev.count * 5 >= 4 * ev.total;
}
// A single physical heading may be three XML blocks (number, title, number).
export std::vector<EditorialSource> merge_headers(std::vector<EditorialSource> refs) {
    std::vector<EditorialSource> result;
    for (auto &ref : refs) {
        if (!result.empty() && ref.type == "cabecalho" && ref.box &&
            result.back().type == ref.type && result.back().box) {
            auto &prev = result.back();
            auto &a = *prev.box;
            const auto &b = *ref.box;
            if (a[2] <= b[0] && std::max(a[1], b[1]) < std::min(a[3], b[3])) {
                a[1] = std::min(a[1], b[1]);
                a[2] = b[2];
                a[3] = std::max(a[3], b[3]);
                prev.text += " " + ref.text;
                prev.letters += ref.letters;
                prev.length = prev.letters.size();
                continue;
            }
        }
        result.push_back(std::move(ref));
    }
    return result;
}
export bool improved(double before, double after) {
    return after >= .75 && after >= before + .10;
}
} // namespace pdfocr::ocr::split
