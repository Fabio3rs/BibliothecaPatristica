export module pdfocr.ocr.reconstruction;

import std;
import icu_uc;
export import pdfocr.ocr.page_plan;
export import pdfocr.ocr.layout;
export import pdfocr.ocr.columns;
import pdfocr.ocr.regions;
import pdfocr.ocr.tsv;
import pdfocr.ocr.tesseract;

namespace pdfocr::ocr {

export struct RecognizedWord {
    std::string text;
    Box box;
    double confidence;
};

export struct LineReading {
    PageTarget target;
    std::string profile;
    int psm = 0;
    std::optional<Box> ocr_box;
    std::string status, error;
    std::vector<RecognizedWord> words;

    std::optional<double> mean_confidence() const {
        double sum = 0;
        int count = 0;
        for (const auto &word : words) {
            if (word.confidence >= 0) {
                sum += word.confidence;
                ++count;
            }
        }
        if (!count) {
            return std::nullopt;
        }
        return sum / count;
    }
};

export struct ReconstructedPage {
    ColumnLayout geometry;
    std::vector<LineReading> readings;
    std::string image, png_sha256, classification_key, engine_version;
    bool editorial_greek_fold = false;
    bool needs_review() const {
        return readings.empty() || geometry.multiple_gutters ||
               !geometry.review_lines.empty() ||
               std::ranges::any_of(geometry.blocks, [](const auto &b) {
                   return b.editorial_status == "mixed" || b.editorial_status == "unresolved";
               }) ||
               std::ranges::any_of(
                   readings, [](const auto &r) { return r.status != "ok"; });
    }
    const EditorialLine &line(const PageTarget &t) const {
        return geometry.blocks.at(t.block).lines.at(t.line);
    }
};

namespace {
// Spellings follow the XML vocabulary in main2.py. Language and OCR
// profile alone cannot distinguish the scripts recognized by migne.
std::string script_name(UScriptCode code) {
    switch (code) {
    case USCRIPT_LATIN: return "latino";
    case USCRIPT_GREEK: return "grego";
    case USCRIPT_COPTIC: return "copta";
    case USCRIPT_SYRIAC: return "siriaco";
    case USCRIPT_CYRILLIC: return "cirilico";
    case USCRIPT_ETHIOPIC: return "ethiopico";
    case USCRIPT_ARMENIAN: return "armenio";
    case USCRIPT_ARABIC: return "arabe";
    case USCRIPT_HEBREW: return "hebraico";
    default: return "desconhecido";
    }
}

struct ScriptEvidence {
    int letters = 0, reliable = 0;
    std::map<UScriptCode, int> counts;

    void add(const RecognizedWord &word) {
        const auto text = icu_74::UnicodeString::fromUTF8(
            icu_74::StringPiece(word.text.data(), static_cast<int>(word.text.size())));
        for (int i = 0; i < text.length();) {
            const auto c = text.char32At(i);
            i += 1 + (c > 65535);
            if (!u_isalpha(c)) {
                continue;
            }
            UErrorCode error = U_ZERO_ERROR;
            const auto script = uscript_getScript(c, &error);
            if (error > U_ZERO_ERROR || script == USCRIPT_COMMON ||
                script == USCRIPT_INHERITED) {
                continue;
            }
            ++letters;
            if (word.confidence >= 60.0) {
                ++counts[script];
                ++reliable;
            }
        }
    }

    std::string label() const {
        if (reliable < 3 || 3 * reliable < letters) {
            return "desconhecido";
        }
        std::optional<UScriptCode> primary;
        for (const auto &[script, count] : counts) {
            // Ignore isolated lookalikes and short foreign abbreviations.
            if (count < 3 || 10 * count < reliable) {
                continue;
            }
            if (primary) {
                return "misto";
            }
            primary = script;
        }
        return primary ? script_name(*primary) : "desconhecido";
    }
};

int overlap(int a, int w, int b, int v) {
    return std::max(0, std::min(a + w, b + v) - std::max(a, b));
}

std::string clean(std::string text) {
    while (!text.empty() && (text.back() == '\n' || text.back() == '\r')) {
        text.pop_back();
    }
    if (text.find_first_not_of(" \r\n\t") == std::string::npos) {
        return {};
    }
    return text;
}
} // namespace

export void refresh_scripts(ReconstructedPage &result) {
    std::vector<ScriptEvidence> evidence(result.geometry.blocks.size());
    for (const auto &reading : result.readings) {
        if (reading.status == "ok") {
            for (const auto &word : reading.words) {
                evidence[reading.target.block].add(word);
            }
        }
    }
    for (std::size_t i = 0; i < evidence.size(); ++i) {
        result.geometry.blocks[i].script = evidence[i].label();
    }
}

// The OCR callback makes the same pipeline usable with recorded observations.
export using RegionReader =
    std::function<std::string(Box, const std::string &, bool, std::string *)>;

export ReconstructedPage reconstruct_page(PagePlan plan,
                                          const RegionReader &read) {
    ReconstructedPage result{std::move(plan.geometry)};
    for (auto &target : plan.targets) {
        result.readings.push_back({std::move(target)});
    }
    for (const auto &region : plan.regions) {
        auto group =
            std::span(result.readings)
                .subspan(region.first - 1, region.last - region.first + 1);
        for (auto &r : group) {
            r.profile = region.profile;
            r.status = "uncertain";
        }
        if (region.profile.empty()) {
            continue;
        }
        auto recognize = [&](std::span<LineReading> rows, Box box) {
            const bool single = rows.size() == 1;
            for (auto &r : rows) {
                r.psm = single ? 7 : 6;
                r.ocr_box = box;
                r.words.clear();
                r.status = "empty";
            }
            if (too_small_for_ocr(box)) {
                for (auto &r : rows) {
                    r.status = "too_small";
                    r.error = "Recorte menor que três pixels em um dos eixos";
                }
                return;
            }
            try {
                std::string tsv;
                const auto text =
                    clean(read(box, region.profile, single, &tsv));
                if (text.empty()) {
                    return;
                }
                // SetRectangle returns absolute pixel coordinates, including
                // the TSV root.
                const auto nodes = read_tsv_lossless(
                    tsv, result.geometry.width, result.geometry.height,
                    std::array{box.left, box.top, box.width, box.height});
                std::vector<bool> retry(rows.size());
                for (const auto &word : nodes) {
                    if (word.level != 5 || word.text.empty()) {
                        continue;
                    }
                    const Box bounds{word.left, word.top, word.width,
                                     word.height};
                    int best = 0;
                    std::size_t chosen = 0;
                    std::vector<std::size_t> ties;
                    for (std::size_t i = 0; i < rows.size(); ++i) {
                        const auto target = result.line(rows[i].target).box;
                        if (!overlap(word.left, word.width, target.left,
                                     target.width)) {
                            continue;
                        }
                        const auto score = overlap(word.top, word.height,
                                                   target.top, target.height);
                        if (score > best) {
                            best = score;
                            chosen = i;
                            ties.clear();
                        } else if (score == best && score > 0) {
                            ties.push_back(i);
                        }
                    }
                    if (!best && !single) {
                        // An unassigned occurrence makes this crop unsafe to
                        // distribute.
                        std::fill(retry.begin(), retry.end(), true);
                        break;
                    }
                    for (auto other : ties) {
                        retry[other] = true;
                        retry[chosen] = true;
                    }
                    rows[chosen].words.push_back(
                        {std::string(word.text), bounds, word.confidence});
                }
                for (std::size_t i = 0; i < rows.size(); ++i) {
                    auto &r = rows[i];
                    if (retry[i] || (!single && r.words.empty())) {
                        continue;
                    }
                    auto &out = result.geometry.blocks[r.target.block]
                                    .lines[r.target.line]
                                    .text;
                    if (single) {
                        out = text;
                    } else {
                        for (const auto &word : r.words) {
                            if (!out.empty()) {
                                out += ' ';
                            }
                            out += word.text;
                        }
                    }
                    r.status = "ok";
                }
            } catch (const std::exception &e) {
                for (auto &r : rows) {
                    r.status = "error";
                    r.error = e.what();
                }
            }
        };
        recognize(group, region.box);
        if (group.size() > 1) {
            for (auto &r : group) {
                if (r.status == "empty") {
                    recognize(std::span(&r, 1), result.line(r.target).box);
                }
            }
        }
    }
    refresh_scripts(result);
    return result;
}

export ReconstructedPage reconstruct_page(PagePlan plan, TesseractPage &page) {
    return reconstruct_page(
        std::move(plan), [&](Box box, const std::string &profile, bool single,
                             std::string *tsv) {
            return page.recognize_region(box, profile, single, tsv);
        });
}

export std::string page_text(const ReconstructedPage &page) {
    std::string text;
    for (const auto &block : page.geometry.blocks) {
        if (!text.empty() && !block.editorial_continuation) {
            text += '\n';
        }
        for (const auto &line : block.lines) {
            text += line.text;
            text += '\n';
        }
    }
    return text;
}
} // namespace pdfocr::ocr
