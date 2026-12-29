export module pdfocr.ocr.rtl;
import std;
import icu_uc;
import pdfocr.ocr.kg_unicode;
import pdfocr.ocr.retry_benchmark;
import pdfocr.ocr.reclassify;

namespace pdfocr::ocr::rtl {
using Text = std::u32string;
using View = std::u32string_view;

export Text compact(const std::string &s) {
    auto text = bench::normalize(s);
    std::erase(text, U' ');
    return text;
}

export std::array<Text, 6> normalizations(const std::string &s) {
    auto input = icu_74::UnicodeString::fromUTF8(icu_74::StringPiece(s.data(), s.size()));
    UErrorCode status = U_ZERO_ERROR;
    auto nfc = icu_74::Normalizer2::getNFCInstance(status);
    auto nfkd = icu_74::Normalizer2::getNFKDInstance(status);
    if (!nfc || !nfkd || status > U_ZERO_ERROR) {
        throw std::runtime_error("ICU indisponível");
    }
    auto decode = [](const icu_74::UnicodeString &u) {
        Text result;
        for (int i = 0; i < u.length();) {
            auto c = u.char32At(i);
            result += c;
            i += 1 + (c > 65535);
        }
        return result;
    };
    auto n1 = nfc->normalize(input, status), n2 = nfkd->normalize(input, status);
    if (status > U_ZERO_ERROR) {
        throw std::runtime_error("Erro de normalização");
    }
    return {decode(input), decode(n1), decode(n2), retry::letters(s), bench::normalize(s), compact(s)};
}

export std::string reverse_clusters(std::string_view s) {
    auto bounds = kg::grapheme_boundaries(s);
    std::string out;
    size_t end = s.size();
    for (size_t i = end; i > 0;) {
        --i;
        if (bounds[i]) {
            out += s.substr(i, end - i);
            end = i;
        }
    }
    return out;
}

export std::vector<std::string> words(std::string_view s) {
    std::vector<std::string> out;
    std::istringstream input{std::string(s)};
    for (std::string word; input >> word;) {
        out.push_back(word);
    }
    return out;
}

export std::string join(const std::vector<std::string> &parts) {
    std::string result;
    for (auto &s : parts) {
        result += s + " ";
    }
    return result;
}

export std::map<std::string, Text> directions(const std::string &s) {
    std::vector<std::string> lines, reverse, word_order, inside;
    for (auto line : std::views::split(s, '\n')) {
        auto value = std::string_view(line.begin(), line.end());
        auto parts = words(value);
        if (parts.empty()) {
            continue;
        }
        lines.emplace_back(value);
        reverse.push_back(reverse_clusters(value));
        std::ranges::reverse(parts);
        word_order.push_back(join(parts));
        std::ranges::reverse(parts);
        for (auto &w : parts) {
            inside.push_back(reverse_clusters(w));
        }
    }
    std::ranges::reverse(lines);
    return {{"native", compact(s)},
            {"all", compact(reverse_clusters(s))},
            {"line_chars", compact(join(reverse))},
            {"words", compact(join(word_order))},
            {"inside", compact(join(inside))},
            {"lines", compact(join(lines))}};
}

export struct Fit {
    size_t start = 0, end = 0;
    double score = 0;
    std::vector<std::pair<char32_t, char32_t>> substitutions;
};

// Free prefix and suffix of the reference. Charge all edits within the crop.
export Fit fit(View crop, View ref, bool trace = false) {
    if (crop.empty() || ref.empty() || crop.size() > 8000000 / ref.size()) {
        throw std::invalid_argument("Alinhamento fora dos limites");
    }
    struct Cell {
        int cost;
        size_t start;
    };
    auto n = ref.size() + 1;
    std::vector<Cell> row(n);
    for (size_t j = 0; j < n; ++j) {
        row[j] = {0, j};
    }
    std::vector<unsigned char> path(trace ? n * (crop.size() + 1) : 0);
    for (size_t i = 1; i <= crop.size(); ++i) {
        auto diag = row[0];
        ++row[0].cost;
        for (size_t j = 1; j < n; ++j) {
            auto top = row[j], left = row[j - 1];
            auto best = diag;
            best.cost += crop[i - 1] != ref[j - 1];
            unsigned char op = 0;
            if (top.cost + 1 < best.cost) {
                best = {top.cost + 1, top.start};
                op = 1;
            }
            if (left.cost + 1 < best.cost) {
                best = {left.cost + 1, left.start};
                op = 2;
            }
            if (trace) {
                path[i * n + j] = op;
            }
            row[j] = best;
            diag = top;
        }
    }
    auto end = std::ranges::min_element(row, {}, &Cell::cost);
    Fit f{end->start, size_t(end - row.begin()), 1. - double(end->cost) / crop.size()};
    if (trace) {
        size_t i = crop.size(), j = f.end;
        while (i && j) {
            auto op = path[i * n + j];
            if (op != 1) {
                --j;
            }
            if (op != 2) {
                --i;
            }
            if (op == 0 && crop[i] != ref[j]) {
                f.substitutions.emplace_back(crop[i], ref[j]);
            }
        }
    }
    return f;
}
} // namespace pdfocr::ocr::rtl
