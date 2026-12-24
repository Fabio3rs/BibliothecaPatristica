export module pdfocr.ocr.jev_text;
import std;
import icu_uc;
namespace pdfocr::ocr::judge {
using namespace icu_74;
using S = std::string;
using G = std::vector<S>;
void check_icu(UErrorCode e) {
    if (e > U_ZERO_ERROR) {
        throw std::runtime_error("icu_error");
    }
}
UnicodeString decode(const S &s) {
    return UnicodeString::fromUTF8(
        StringPiece(s.data(), static_cast<int>(s.size())));
}
S utf(const UnicodeString &s) {
    S result;
    s.toUTF8String(result);
    return result;
}
S norm(const S &s, bool compose = true) {
    UErrorCode e = U_ZERO_ERROR;
    auto n = compose ? Normalizer2::getNFCInstance(e)
                     : Normalizer2::getNFDInstance(e);
    check_icu(e);
    auto r = n->normalize(decode(s), e);
    check_icu(e);
    return utf(r);
}
export bool multiline(const S &s) {
    return s.find_first_of("\r\n\v\f") != S::npos || s.contains("\\n") ||
           s.contains("\\r") || s.contains("\u0085") || s.contains("\u2028") ||
           s.contains("\u2029");
}
export S clean(const S &s) {
    auto text = decode(norm(s));
    UnicodeString result;
    bool space = false;
    for (int i = 0; i < text.length();) {
        auto c = text.char32At(i);
        i += 1 + (c > 65535);
        if (u_isUWhiteSpace(c)) {
            space = !result.isEmpty();
            continue;
        }
        if (space) {
            result.append(u' ');
            space = false;
        }
        result.append(c);
    }
    return utf(result);
}
// Usar somente na comparação. O payload conserva as fronteiras de palavras.
export S comparison_key(S text) {
    std::erase(text, ' ');
    return text;
}
export bool watermark(const S &s) {
    S x;
    for (unsigned char c : s) {
        if (c < 128 && std::isalpha(c)) {
            x += char(std::tolower(c));
        }
    }
    return x == "google" || x.contains("digitizedby") ||
           x.contains("digitisedby") || x.contains("googledigitized") ||
           x.contains("googlebook") || x.contains("googlelivros") ||
           x.contains("booksgooglecom") || x.contains("digitalizadoporgoogle");
}
export G split(const S &s) {
    UErrorCode e = U_ZERO_ERROR;
    std::unique_ptr<BreakIterator> it(
        BreakIterator::createCharacterInstance(Locale::getRoot(), e));
    check_icu(e);
    auto text = decode(s);
    it->setText(text);
    G g;
    for (int a = it->first(), b = it->next(); b != BreakIterator::DONE;
         a = b, b = it->next()) {
        g.push_back(utf(text.tempSubStringBetween(a, b)));
    }
    return g;
}
} // namespace pdfocr::ocr::judge
namespace pdfocr::ocr::judge {
export struct Edit {
    S kind, position, text, before, after;
    int offset;
};
export std::vector<Edit> mutations(const S &text, std::uint64_t seed) {
    auto g = split(text);
    int n = g.size();
    std::mt19937_64 rng(seed);
    std::vector<Edit> result;
    auto add = [&](S kind, int a, int b, S value, S pos = "other") {
        S before = std::accumulate(g.begin() + a, g.begin() + b, S{});
        S changed = clean(std::accumulate(
            g.begin() + b, g.end(),
            std::accumulate(g.begin(), g.begin() + a, S{}) + value));
        if (changed.empty() || changed == text) {
            return;
        }
        if (!kind.ends_with("_word")) {
            auto h = split(changed);
            auto expect = g;
            expect.erase(expect.begin() + a, expect.begin() + b);
            if (!value.empty()) {
                expect.insert(expect.begin() + a, value);
            }
            if (expect != h) {
                return;
            }
        }
        result.push_back({kind, pos, changed, before, value, a});
    };
    std::vector<int> indices(n);
    std::iota(indices.begin(), indices.end(), 0);
    std::shuffle(indices.begin(), indices.end(), rng);
    std::set<int> used;
    bool accent = false, punct = false, cross = false, word = false;
    const std::map<S, S> swaps = {
        {"α", "a"}, {"a", "α"}, {"ο", "o"}, {"o", "ο"}, {"ρ", "p"}, {"p", "ρ"},
        {"ν", "v"}, {"v", "ν"}, {"Α", "A"}, {"A", "Α"}, {"Ο", "O"}, {"O", "Ο"}};
    auto letter = [&](int i) {
        return i >= 0 && i < n && u_isalpha(decode(g[i]).char32At(0));
    };
    for (int i : indices) {
        auto c = decode(g[i]).char32At(0);
        if (!punct && u_ispunct(c)) {
            add("punctuation", i, i + 1, g[i] == "." ? "," : ".");
            punct = true;
        }
        if (!letter(i)) {
            continue;
        }
        if (!word && (i == 0 || g[i - 1] == " ")) {
            int j = i;
            while (letter(j)) {
                ++j;
            }
            if ((j == n || g[j] == " ") && j - i < n) {
                S token = std::accumulate(g.begin() + i, g.begin() + j, S{});
                add("missing_word", i, j, "");
                add("extra_word", i, i, token + " ");
                word = true;
            }
        }
        if (!cross && swaps.contains(g[i])) {
            add("cross_script", i, i + 1, swaps.at(g[i]));
            cross = true;
        }
        if (!accent) {
            auto d = decode(norm(g[i], false));
            for (int j = 0; j < d.length(); ++j) {
                if (u_charType(d.char32At(j)) == U_NON_SPACING_MARK) {
                    d.remove(j, 1);
                    add("diacritic", i, i + 1, norm(utf(d)));
                    accent = true;
                    break;
                }
            }
        }
        UErrorCode err = U_ZERO_ERROR;
        auto script = uscript_getScript(c, &err);
        check_icu(err);
        int k = 3 * i / n;
        if ((script != USCRIPT_GREEK && script != USCRIPT_LATIN) ||
            !used.insert(k).second) {
            continue;
        }
        S pos = std::array<S, 3>{"start", "middle", "end"}[k];
        S alphabet = script == USCRIPT_GREEK
                         ? (u_isupper(c) ? "ΑΒΓΔΕΖΗΘΙΚΛΜΝΞΟΠΡΣΤΥΦΧΨΩ"
                                         : "αβγδεζηθικλμνξοπρστυφχψω")
                         : (u_isupper(c) ? "ABCDEFGHIJKLMNOPQRSTUVWXYZ"
                                         : "abcdefghijklmnopqrstuvwxyz");
        auto letters = split(alphabet);
        S repl;
        do {
            repl = letters[rng() % letters.size()];
        } while (repl == g[i]);
        add("substitution", i, i + 1, repl, pos);
        add("deletion", i, i + 1, "", pos);
        add("insertion", i, i, repl, pos);
    }
    return result;
}
} // namespace pdfocr::ocr::judge
namespace pdfocr::ocr::judge {
export S alphabet(const S &s) {
    bool latin = false, greek = false;
    UErrorCode e = U_ZERO_ERROR;
    auto text = decode(s);
    for (int i = 0; i < text.length();) {
        auto c = text.char32At(i);
        i += 1 + (c > 65535);
        auto script = uscript_getScript(c, &e);
        check_icu(e);
        latin |= script == USCRIPT_LATIN;
        greek |= script == USCRIPT_GREEK;
    }
    return greek ? (latin ? "mixed" : "greek") : (latin ? "latin" : "other");
}
} // namespace pdfocr::ocr::judge
