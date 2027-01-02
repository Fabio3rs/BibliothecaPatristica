export module pdfocr.ocr.retry_benchmark;
import std;
import icu_uc;
import openai;
import pdfocr.ocr.retry_policy;

namespace pdfocr::ocr::bench {
using Json = openai::Json;

export std::string policy(const Json &g) {
    if (g.at("decision") != "review" && g.at("decision") != "accept_script") {
        return {};
    }
    return retry::policies(g);
}

export std::u32string normalize(const std::string &text) {
    UErrorCode status = U_ZERO_ERROR;
    auto *nfkd = icu_74::Normalizer2::getNFKDInstance(status);
    icu_74::UnicodeString unicode;
    if (!nfkd || status > U_ZERO_ERROR) {
        throw std::runtime_error("ICU NFKD indisponível");
    }
    nfkd->normalize(icu_74::UnicodeString::fromUTF8(icu_74::StringPiece(text.data(), text.size())), unicode,
                    status);
    if (status > U_ZERO_ERROR) {
        throw std::runtime_error("Erro ICU");
    }
    unicode.foldCase();
    std::u32string out;
    for (int i = 0; i < unicode.length();) {
        auto c = unicode.char32At(i);
        i += 1 + (c > 65535);
        if (u_isalpha(c)) {
            out += c;
        } else if (u_isUWhiteSpace(c) && !out.empty() && out.back() != U' ') {
            out += U' ';
        }
    }
    if (out.ends_with(U' ')) {
        out.pop_back();
    }
    return out;
}

using View = std::u32string_view;
export double overlap(View x, View y, int n) {
    std::unordered_map<View, int> counts;
    auto visit = [n](View v, auto emit) {
        if (n == 0) {
            for (auto w : std::views::split(v, U' ')) {
                if (!w.empty()) {
                    emit(View(w.begin(), w.end()));
                }
            }
        } else {
            for (size_t i = n; i <= v.size(); ++i) {
                emit(v.substr(i - n, n));
            }
        }
    };
    visit(y, [&](View w) { ++counts[w]; });
    int hits = 0, total = 0;
    visit(x, [&](View w) {
        auto it = counts.find(w);
        if (it != counts.end() && it->second > 0) {
            ++hits;
            --it->second;
        }
        ++total;
    });
    return total ? double(hits) / total : 0;
}

export struct Scores {
    double edit, local, lcs;
};

// One row per metric. Global edit, local Smith-Waterman (+2,-1,-2), directional LCS.
export Scores align(View x, View y) {
    if (x.empty() || y.empty()) {
        return {};
    }
    struct Cell {
        int d, s, l;
    };
    std::vector<Cell> row(y.size() + 1);
    for (size_t j = 0; j < row.size(); ++j) {
        row[j].d = j;
    }
    int best = 0;
    for (auto c : x) {
        auto diag = row[0];
        ++row[0].d;
        for (size_t j = 1; j < row.size(); ++j) {
            auto top = row[j], left = row[j - 1];
            bool eq = c == y[j - 1];
            row[j] = {std::min({diag.d + !eq, top.d + 1, left.d + 1}),
                      std::max({0, diag.s + (eq ? 2 : -1), top.s - 2, left.s - 2}),
                      eq ? diag.l + 1 : std::max(top.l, left.l)};
            best = std::max(best, row[j].s);
            diag = top;
        }
    }
    return {1.0 - double(row.back().d) / std::max(x.size(), y.size()), double(best) / (2 * x.size()),
            double(row.back().l) / x.size()};
}
} // namespace pdfocr::ocr::bench
