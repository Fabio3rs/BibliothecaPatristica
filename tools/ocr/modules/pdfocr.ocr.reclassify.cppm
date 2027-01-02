export module pdfocr.ocr.reclassify;

import std;
import icu_uc;
import pdfocr.ocr.editorial;

namespace pdfocr::ocr::retry {

export using Bounds = std::array<int, 4>;

export std::u32string letters(std::string_view text) {
    auto value = icu_74::UnicodeString::fromUTF8(
        icu_74::StringPiece(text.data(), static_cast<int>(text.size())));
    value.foldCase();
    std::u32string result;
    for (int i = 0; i < value.length();) {
        auto c = value.char32At(i);
        i += 1 + (c > 65535);
        if (u_isalpha(c)) {
            result += c;
        }
    }
    return result;
}

// Script evidence comes from the actual letters, independently of the XML label.
export struct Evidence {
    std::string script;
    int count = 0, total = 0;
    bool dominant() const {
        return count >= 20 && count * 5 >= total * 4;
    }
};

export Evidence inspect(std::u32string_view text) {
    Evidence out;
    std::map<std::string, int> counts;
    for (auto c : text) {
        if (!u_isalpha(c)) {
            continue;
        }
        UErrorCode status = U_ZERO_ERROR;
        const auto code = uscript_getScript(c, &status);
        if (status > U_ZERO_ERROR || code == USCRIPT_COMMON || code == USCRIPT_INHERITED) {
            continue;
        }
        const std::string name = uscript_getName(code);
        ++out.total;
        if (++counts[name] > out.count) {
            out.count = counts[name];
            out.script = name;
        }
    }
    return out;
}

// Directional support: a crop usually covers only part of an editorial block.
export double support(std::u32string_view text, std::u32string_view ref) {
    if (text.size() < 3 || ref.size() < 3) {
        return 0;
    }
    std::map<std::u32string_view, int> counts;
    for (std::size_t i = 2; i < ref.size(); ++i) {
        ++counts[ref.substr(i - 2, 3)];
    }
    int hits = 0;
    for (std::size_t i = 2; i < text.size(); ++i) {
        auto it = counts.find(text.substr(i - 2, 3));
        if (it != counts.end() && it->second > 0) {
            --it->second;
            ++hits;
        }
    }
    return double(hits) / (text.size() - 2);
}

export struct Match {
    int index = 0;
    double coverage = 0, similarity = 0;
    Evidence evidence;
};

export Match match(const std::vector<EditorialSource> &refs, Bounds crop,
                   std::u32string_view original) {
    Match best;
    double first = 0, second = 0;
    int index = 0;
    for (const auto &ref : refs) {
        ++index;
        const auto evidence = inspect(ref.letters);
        if (!evidence.dominant()) {
            continue;
        }
        double coverage = 0;
        if (ref.box) {
            const auto &b = *ref.box;
            auto fraction = [&](int axis) {
                int span = crop[axis + 2] - crop[axis];
                int end = std::min(crop[axis + 2], b[axis + 2] + 20);
                int start = std::max(crop[axis], b[axis] - 20);
                return double(std::max(0, end - start)) / std::max(1, span);
            };
            coverage = fraction(0) * fraction(1);
        }
        const auto similarity = support(original, ref.letters);
        if (coverage < 0.6 && (similarity < 0.45 || original.size() < 20)) {
            continue;
        }
        const double score = 0.55 * coverage + 0.45 * similarity;
        if (score > first) {
            second = first;
            first = score;
            best = {index, coverage, similarity, evidence};
        } else {
            second = std::max(second, score);
        }
    }
    return first - second >= 0.10 ? best : Match{};
}

export bool suggest(double before, double after, int initial_size, const Evidence &candidate,
                    std::string_view expected, double old_support, double new_support) {
    return after >= 50 && after >= before + 10 && candidate.dominant() &&
           candidate.script == expected && candidate.total * 2 >= initial_size &&
           new_support >= old_support;
}

}
