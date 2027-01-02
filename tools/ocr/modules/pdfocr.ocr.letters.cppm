// Letras reais recortadas de impressos, rotuladas pelo OCR e pela transcrição.
// O Tesseract só diz onde cada símbolo está. O recorte vem da mancha de tinta,
// que é o que o OSD enxerga, e o rótulo exige acordo com a transcrição.
module;
#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>
export module pdfocr.ocr.letters;

import std;
import icu_uc;
import tesseract;

namespace pdfocr::ocr::letters {

export struct Letter {
    char32_t base = 0;
    std::string full; // NFC, com os sinais combinantes
};

std::u32string decode(std::string_view text) {
    std::u32string out;
    for (std::size_t i = 0; i < text.size();) {
        const unsigned char c = text[i];
        const int n = c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4;
        char32_t value = n == 1 ? c : c & (0xFF >> (n + 1));
        for (int k = 1; k < n && i + k < text.size(); ++k) {
            value = value << 6 | (text[i + k] & 0x3F);
        }
        out.push_back(value);
        i += n;
    }
    return out;
}

export std::string encode(std::u32string_view text) {
    std::string out;
    for (const char32_t c : text) {
        if (c < 0x80) {
            out += char(c);
        } else if (c < 0x800) {
            out += {char(0xC0 | c >> 6), char(0x80 | (c & 0x3F))};
        } else if (c < 0x10000) {
            out += {char(0xE0 | c >> 12), char(0x80 | (c >> 6 & 0x3F)),
                    char(0x80 | (c & 0x3F))};
        } else {
            out += {char(0xF0 | c >> 18), char(0x80 | (c >> 12 & 0x3F)),
                    char(0x80 | (c >> 6 & 0x3F)), char(0x80 | (c & 0x3F))};
        }
    }
    return out;
}

std::string normalize(const std::string &text, bool compose) {
    UErrorCode status = U_ZERO_ERROR;
    const UNormalizer2 *form = compose ? unorm2_getNFCInstance(&status)
                                       : unorm2_getNFDInstance(&status);
    std::u16string wide(text.size() + 1, 0);
    std::int32_t size = 0;
    u_strFromUTF8WithSub(wide.data(), std::int32_t(wide.size()), &size,
                         text.data(), std::int32_t(text.size()), 0xFFFD,
                         nullptr, &status);
    std::u16string done(size * 4 + 8, 0);
    const std::int32_t length =
        unorm2_normalize(form, wide.data(), size, done.data(),
                         std::int32_t(done.size()), &status);
    std::string out(length * 3 + 1, 0);
    std::int32_t bytes = 0;
    u_strToUTF8(out.data(), std::int32_t(out.size()), &bytes, done.data(),
                length, &status);
    if (status > U_ZERO_ERROR) {
        throw std::runtime_error("Falha na normalização Unicode");
    }
    out.resize(bytes);
    return out;
}

export UScriptCode script_code(const std::string &name) {
    UScriptCode code[4];
    UErrorCode status = U_ZERO_ERROR;
    if (uscript_getCode(name.c_str(), code, 4, &status) != 1 ||
        status > U_ZERO_ERROR) {
        throw std::invalid_argument("Escrita desconhecida: " + name);
    }
    return code[0];
}

bool is_mark(char32_t c) {
    const auto type = u_charType(UChar32(c));
    return type == U_NON_SPACING_MARK || type == U_COMBINING_SPACING_MARK ||
           type == U_ENCLOSING_MARK;
}

UScriptCode script_of(char32_t c) {
    UErrorCode status = U_ZERO_ERROR;
    return uscript_getScript(UChar32(c), &status);
}

// Só as letras do texto, cada uma com seus sinais.
export std::vector<Letter> letters_of(const std::string &text) {
    std::vector<std::u32string> groups;
    bool open = false;
    for (const char32_t c : decode(normalize(text, false))) {
        if (is_mark(c)) {
            if (open) {
                groups.back().push_back(c);
            }
        } else {
            // O tatweel só estica a ligação entre letras árabes.
            open = u_isalpha(UChar32(c)) && c != 0x640;
            if (open) {
                groups.push_back({c});
            }
        }
    }
    std::vector<Letter> out;
    for (const auto &group : groups) {
        out.push_back({group[0], normalize(encode(group), true)});
    }
    return out;
}

// Escrita dominante pela propriedade Unicode das letras. Vazio se houver
// mistura ou poucas letras. Independe do idioma anotado em qualquer outro
// lugar.
export std::map<UScriptCode, int> script_counts(const std::string &text) {
    std::map<UScriptCode, int> counts;
    for (const char32_t c : decode(text)) {
        if (u_isalpha(UChar32(c))) {
            ++counts[script_of(c)];
        }
    }
    return counts;
}

export struct Alignment {
    std::vector<int> match; // índice na referência, ou -1
    int matched = 0;
};

// Alinhamento local: a linha pode ser um trecho da página inteira.
export Alignment align(const std::vector<Letter> &line,
                       const std::vector<Letter> &reference) {
    const std::size_t rows = line.size() + 1, cols = reference.size() + 1;
    std::vector<int> score(rows * cols);
    std::size_t best = 0;
    for (std::size_t i = 1; i < rows; ++i) {
        for (std::size_t j = 1; j < cols; ++j) {
            const bool same = line[i - 1].base == reference[j - 1].base;
            const int value = std::max(
                {0, score[(i - 1) * cols + j - 1] + (same ? 2 : -2),
                 score[(i - 1) * cols + j] - 2, score[i * cols + j - 1] - 2});
            score[i * cols + j] = value;
            if (value > score[best]) {
                best = i * cols + j;
            }
        }
    }
    Alignment out{std::vector<int>(line.size(), -1), 0};
    while (score[best] > 0) {
        const std::size_t i = best / cols, j = best % cols;
        const bool same = line[i - 1].base == reference[j - 1].base;
        if (score[best] == score[best - cols - 1] + (same ? 2 : -2)) {
            if (same) {
                out.match[i - 1] = int(j - 1);
                ++out.matched;
            }
            best -= cols + 1;
        } else if (score[best] == score[best - cols] - 2) {
            best -= cols;
        } else {
            --best;
        }
    }
    return out;
}

export struct Symbol {
    std::string text;
    cv::Rect box;
    float confidence = 0;
};
export struct Word {
    std::vector<Symbol> symbols;
    cv::Rect box;
};
export struct Line {
    std::vector<Word> words;
    cv::Rect box;
};

export class Reader {
    tesseract::TessBaseAPI api;

    static cv::Rect box_at(const tesseract::ResultIterator &it,
                           tesseract::PageIteratorLevel level) {
        int left = 0, top = 0, right = 0, bottom = 0;
        it.BoundingBox(level, &left, &top, &right, &bottom);
        return {left, top, right - left, bottom - top};
    }

  public:
    explicit Reader(const std::string &profile) {
        if (api.Init(nullptr, profile.c_str(), tesseract::OEM_LSTM_ONLY) != 0) {
            throw std::runtime_error("Perfil Tesseract indisponível: " +
                                     profile);
        }
    }

    std::vector<Line> read(const cv::Mat1b &gray, bool single_line) {
        api.SetPageSegMode(single_line ? tesseract::PSM_SINGLE_LINE
                                       : tesseract::PSM_AUTO);
        api.SetImage(gray.data, gray.cols, gray.rows, 1, int(gray.step));
        std::vector<Line> lines;
        if (api.Recognize(nullptr) != 0) {
            return lines;
        }
        const std::unique_ptr<tesseract::ResultIterator> it(api.GetIterator());
        if (!it) {
            return lines;
        }
        do {
            if (it->IsAtBeginningOf(tesseract::RIL_TEXTLINE)) {
                lines.push_back({{}, box_at(*it, tesseract::RIL_TEXTLINE)});
            }
            if (lines.empty()) {
                continue;
            }
            if (it->IsAtBeginningOf(tesseract::RIL_WORD)) {
                lines.back().words.push_back(
                    {{}, box_at(*it, tesseract::RIL_WORD)});
            }
            const std::unique_ptr<char[]> text(
                it->GetUTF8Text(tesseract::RIL_SYMBOL));
            if (text && !lines.back().words.empty()) {
                lines.back().words.back().symbols.push_back(
                    {text.get(), box_at(*it, tesseract::RIL_SYMBOL),
                     it->Confidence(tesseract::RIL_SYMBOL)});
            }
        } while (it->Next(tesseract::RIL_SYMBOL));
        return lines;
    }
};

// Os mesmos filtros de os_detect() no Tesseract 5.3.4.
export bool visible_to_osd(const cv::Rect &box) {
    return box.height >= 10 && std::max(box.width, box.height) <=
                                   2 * std::min(box.width, box.height);
}

export struct Sample {
    std::string label;
    cv::Mat1b ink; // 255 = tinta
};

struct Blob {
    cv::Rect box; // na página
    int id = 0, area = 0;
};

// Pedaços ligados de uma palavra árabe ou siríaca, na ordem de leitura.
export std::vector<std::vector<int>>
joined_groups(const std::vector<Letter> &letters) {
    std::vector<std::vector<int>> groups;
    bool joined = false;
    for (int i = 0; i < int(letters.size()); ++i) {
        const auto type =
            u_getIntPropertyValue(UChar32(letters[i].base), UCHAR_JOINING_TYPE);
        const bool accepts = type == U_JT_DUAL_JOINING ||
                             type == U_JT_RIGHT_JOINING ||
                             type == U_JT_JOIN_CAUSING;
        if (!joined || !accepts) {
            groups.emplace_back();
        }
        groups.back().push_back(i);
        joined = type == U_JT_DUAL_JOINING || type == U_JT_JOIN_CAUSING;
    }
    return groups;
}

export enum class Evidence { none, transcription, reader };

export struct Extraction {
    std::vector<Sample> samples;
    int letters = 0, matched = 0;
    Evidence evidence = Evidence::none;
};

constexpr float sure = 90; // confiança mínima do símbolo sem transcrição

// `trust_reader` vale para linhas cuja escrita já foi classificada e confirmada
// pela transcrição da página. Se o texto não casar, a letra vem só do OCR. Um
// engano ali troca a letra, não a escrita.
export Extraction extract(const cv::Mat1b &page, const Line &line,
                          const std::vector<Letter> &reference,
                          UScriptCode script, bool cursive, bool trust_reader) {
    struct Item {
        Letter letter;
        int word, symbol;
    };
    std::vector<Item> items;
    std::vector<Letter> read;
    for (int w = 0; w < int(line.words.size()); ++w) {
        for (int s = 0; s < int(line.words[w].symbols.size()); ++s) {
            for (auto &letter : letters_of(line.words[w].symbols[s].text)) {
                items.push_back({letter, w, s});
                read.push_back(std::move(letter));
            }
        }
    }
    Extraction out;
    out.letters = int(items.size());
    if (items.size() < 6) {
        return out;
    }
    const Alignment aligned = align(read, reference);
    out.matched = aligned.matched;
    const auto own = std::ranges::count_if(read, [&](const Letter &letter) {
        return script_of(letter.base) == script;
    });
    if (aligned.matched * 4 >= int(items.size()) * 3) {
        out.evidence = Evidence::transcription;
    } else if (trust_reader && own * 10 >= std::ssize(items) * 9) {
        out.evidence = Evidence::reader;
    } else {
        return out;
    }
    const bool checked = out.evidence == Evidence::transcription;

    // Folga vertical para sinais e hastes. O que encosta na borda foi cortado.
    const int pad = line.box.height / 3 + 2;
    const cv::Rect area =
        cv::Rect(line.box.x - pad, line.box.y - pad, line.box.width + 2 * pad,
                 line.box.height + 2 * pad) &
        cv::Rect(0, 0, page.cols, page.rows);
    if (area.empty()) {
        return out;
    }
    cv::Mat1b ink;
    cv::threshold(page(area), ink, 0, 255,
                  cv::THRESH_BINARY_INV | cv::THRESH_OTSU);
    cv::Mat1i ids;
    cv::Mat stats, centers;
    const int count =
        cv::connectedComponentsWithStats(ink, ids, stats, centers, 8, CV_32S);
    std::vector<Blob> blobs;
    for (int c = 1; c < count; ++c) {
        const cv::Rect box(stats.at<int>(c, 0), stats.at<int>(c, 1),
                           stats.at<int>(c, 2), stats.at<int>(c, 3));
        if (box.y > 0 && box.br().y < area.height) {
            blobs.push_back({box + area.tl(), c, stats.at<int>(c, 4)});
        }
    }
    auto add = [&](const Blob &blob, const std::string &label) {
        if (visible_to_osd(blob.box) && label.size() <= 24) {
            out.samples.push_back(
                {label, ids(blob.box - area.tl()) == blob.id});
        }
    };
    // Sinais só entram no rótulo quando as duas leituras os trazem.
    auto name = [&](int i) {
        if (!checked) {
            return encode({&read[i].base, 1});
        }
        const auto &other = reference[aligned.match[i]];
        return other.full == read[i].full ? read[i].full
                                          : encode({&read[i].base, 1});
    };
    auto usable = [&](int i) {
        const auto &symbol = line.words[items[i].word].symbols[items[i].symbol];
        return script_of(read[i].base) == script &&
               (checked ? aligned.match[i] >= 0 : symbol.confidence >= sure);
    };

    if (!cursive) {
        std::map<std::pair<int, int>, std::vector<const Blob *>> owned;
        std::map<std::pair<int, int>, std::vector<int>> content;
        for (int i = 0; i < int(items.size()); ++i) {
            content[{items[i].word, items[i].symbol}].push_back(i);
        }
        for (const auto &blob : blobs) {
            double best = 0, second = 0;
            std::pair<int, int> owner;
            for (int w = 0; w < int(line.words.size()); ++w) {
                for (int s = 0; s < int(line.words[w].symbols.size()); ++s) {
                    const auto &box = line.words[w].symbols[s].box;
                    const double part =
                        double((box & blob.box).area()) / blob.box.area();
                    if (part > best) {
                        second = std::exchange(best, part);
                        owner = {w, s};
                    } else {
                        second = std::max(second, part);
                    }
                }
            }
            if (best >= .8 && second < .2) {
                owned[owner].push_back(&blob);
            }
        }
        for (const auto &[key, list] : owned) {
            const auto found = content.find(key);
            if (found == content.end() || found->second.size() != 1 ||
                !usable(found->second[0])) {
                continue;
            }
            const auto *main = *std::ranges::max_element(
                list, {}, [](const Blob *b) { return b->area; });
            int total = 0;
            for (const auto *blob : list) {
                total += blob->area;
            }
            // Letra quebrada em pedaços parecidos não ensina a forma inteira.
            if (main->area * 10 >= total * 7) {
                add(*main, name(found->second[0]));
            }
        }
        return out;
    }

    // Em escrita ligada a caixa do símbolo é imprecisa e a da palavra não. O
    // número de pedaços previsto pelo texto precisa bater com o de manchas.
    std::vector<int> heights;
    for (const auto &blob : blobs) {
        if (blob.box.height >= 10) {
            heights.push_back(blob.box.height);
        }
    }
    if (heights.empty()) {
        return out;
    }
    std::ranges::sort(heights);
    const double typical = heights[heights.size() / 2];
    cv::Mat1i profile;
    cv::reduce(ink / 255, profile, 1, cv::REDUCE_SUM, CV_32S);
    cv::Point peak;
    cv::minMaxLoc(profile, nullptr, nullptr, nullptr, &peak);
    const double baseline = area.y + peak.y;
    for (int w = 0; w < int(line.words.size()); ++w) {
        std::vector<Letter> word;
        std::vector<int> index;
        bool clean = true;
        for (int i = 0; i < int(items.size()); ++i) {
            if (items[i].word == w) {
                word.push_back(read[i]);
                index.push_back(i);
                clean = clean && usable(i);
            }
        }
        for (const auto &symbol : line.words[w].symbols) {
            clean = clean && !letters_of(symbol.text).empty();
        }
        if (!clean || word.empty()) {
            continue;
        }
        std::vector<const Blob *> main;
        for (const auto &blob : blobs) {
            const auto &box = line.words[w].box;
            const int middle = blob.box.x + blob.box.width / 2;
            if (middle < box.x || middle >= box.br().x) {
                continue;
            }
            if (std::max(blob.box.width, blob.box.height) >= .45 * typical &&
                blob.box.y <= baseline + 1 &&
                blob.box.br().y >= baseline - .2 * typical) {
                main.push_back(&blob);
            }
        }
        const auto groups = joined_groups(word);
        if (groups.size() != main.size()) {
            continue;
        }
        std::ranges::sort(main, std::greater{},
                          [](const Blob *b) { return b->box.br().x; });
        for (std::size_t g = 0; g < groups.size(); ++g) {
            std::string label;
            for (const int i : groups[g]) {
                label += name(index[i]);
            }
            add(*main[g], label);
        }
    }
    return out;
}
// Descarta formas que destoam das outras com o mesmo rótulo ou que se parecem
// mais com outro. Rótulos raros não têm com o que comparar e saem.
export void
keep_consistent(std::map<std::string, std::vector<Sample>> &by_label) {
    constexpr std::size_t enough = 6;
    struct Shapes {
        std::vector<cv::Mat1f> list;
        cv::Mat1f mean;
    };
    auto similarity = [](const cv::Mat1f &a, const cv::Mat1f &b) {
        cv::Mat1f score;
        cv::matchTemplate(a, b, score, cv::TM_CCOEFF_NORMED);
        return score(0, 0);
    };
    std::erase_if(by_label, [&](const auto &entry) {
        return entry.second.size() < enough;
    });
    std::map<std::string, Shapes> shapes;
    for (const auto &[label, samples] : by_label) {
        Shapes &own = shapes[label];
        own.mean = cv::Mat1f(24, 24, 0.F);
        for (const auto &sample : samples) {
            cv::Mat1b small;
            cv::resize(sample.ink, small, {24, 24}, 0, 0, cv::INTER_AREA);
            cv::Mat1f shape;
            small.convertTo(shape, CV_32F, 1. / 255);
            own.mean += shape;
            own.list.push_back(shape);
        }
        own.mean /= double(samples.size());
    }
    for (auto &[label, samples] : by_label) {
        const Shapes &own = shapes.at(label);
        std::vector<Sample> kept;
        for (std::size_t i = 0; i < samples.size(); ++i) {
            const float mine = similarity(own.list[i], own.mean);
            // A folga preserva variantes quase iguais, como letra com acento.
            const bool stolen = std::ranges::any_of(shapes, [&](const auto &o) {
                return similarity(own.list[i], o.second.mean) > mine + .1F;
            });
            if (mine >= .6F && !stolen) {
                kept.push_back(std::move(samples[i]));
            }
        }
        samples = std::move(kept);
    }
    std::erase_if(by_label, [&](const auto &entry) {
        return entry.second.size() < enough;
    });
}
} // namespace pdfocr::ocr::letters
