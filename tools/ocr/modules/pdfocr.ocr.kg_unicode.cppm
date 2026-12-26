export module pdfocr.ocr.kg_unicode;
import std;
import icu_uc;

namespace pdfocr::ocr::kg {
// UText sobre UTF-8 conserva os índices em bytes usados pelo chunker.
export std::vector<bool> grapheme_boundaries(std::string_view text) {
    if (!std::in_range<std::int32_t>(text.size())) {
        throw std::invalid_argument("Bloco excede o limite do ICU");
    }
    UErrorCode status = U_ZERO_ERROR;
    std::unique_ptr<UText, decltype(utext_close)> source(
        utext_openUTF8(nullptr, text.data(), text.size(), &status),
        utext_close);
    std::unique_ptr<UBreakIterator, decltype(ubrk_close)> it(
        ubrk_open(UBRK_CHARACTER, "root", nullptr, 0, &status), ubrk_close);
    if (status > U_ZERO_ERROR || !source || !it) {
        throw std::runtime_error("Falha ao inicializar segmentação ICU");
    }
    ubrk_setUText(it.get(), source.get(), &status);
    if (status > U_ZERO_ERROR) {
        throw std::runtime_error("Falha ao segmentar bloco UTF-8");
    }
    std::vector<bool> cuts(text.size() + 1);
    for (auto i = ubrk_first(it.get()); i >= 0; i = ubrk_next(it.get())) {
        cuts.at(i) = true;
    }
    return cuts;
}

export bool corrupt(std::string_view text) {
    if (text.contains("\xef\xbf\xbd")) {
        return true;
    }
    for (unsigned char c : text) {
        if ((c < 32 && c != '\n' && c != '\r' && c != '\t') || c == 127) {
            return true;
        }
    }
    return false;
}

export bool blank(std::string_view text) {
    const auto input = icu_74::UnicodeString::fromUTF8(
        icu_74::StringPiece(text.data(), static_cast<int>(text.size())));
    for (int i = 0; i < input.length(); ++i) {
        if (!u_isUWhiteSpace(input.charAt(i))) {
            return false;
        }
    }
    return true;
}

export std::string folded(std::string_view text) {
    UErrorCode status = U_ZERO_ERROR;
    const auto *nfc = icu_74::Normalizer2::getNFCInstance(status);
    if (status > U_ZERO_ERROR || !nfc) {
        throw std::runtime_error("ICU NFC indisponível");
    }
    auto input = icu_74::UnicodeString::fromUTF8(
        icu_74::StringPiece(text.data(), static_cast<int>(text.size())));
    std::string result;
    nfc->normalize(input.foldCase(), status).toUTF8String(result);
    if (status > U_ZERO_ERROR) {
        throw std::runtime_error("Falha na normalização NFC");
    }
    return result;
}

// Each key carries the byte range of its complete original grapheme.
export struct Glyph {
    std::string key;
    std::size_t start, end;
    bool letter, digit;
};

export std::vector<Glyph> glyphs(std::string_view text) {
    auto cuts = grapheme_boundaries(text);
    std::vector<Glyph> result;
    std::size_t start = 0;
    for (std::size_t end = 1; end <= text.size(); ++end) {
        if (!cuts[end]) {
            continue;
        }
        const auto part = text.substr(start, end - start);
        auto key = folded(part);
        auto cp = icu_74::UnicodeString::fromUTF8(key).char32At(0);
        if (u_isUWhiteSpace(cp)) {
            key = " ";
        }
        result.push_back({std::move(key), start, end, bool(u_isalpha(cp)),
                          bool(u_isdigit(cp))});
        start = end;
    }
    return result;
}
} // namespace pdfocr::ocr::kg
