export module pdfocr.ocr.editorial;

import std;
import xml2;
import icu_uc;
import pdfocr.ocr.layout;
import pdfocr.ocr.columns;
import pdfocr.ocr.reconstruction;

namespace pdfocr::ocr {
export struct NoEditorialBlocks : std::invalid_argument {
    using std::invalid_argument::invalid_argument;
};

namespace {
using Grams = std::set<std::u32string>;
using Bounds = std::array<int, 4>;

std::u32string normalize(const std::string &text, bool fold_greek = false) {
    auto unicode = icu_74::UnicodeString::fromUTF8(
        icu_74::StringPiece(text.data(), static_cast<int>(text.size())));
    if (fold_greek) {
        // Strip Greek marks before folding so iota subscript does not become a letter.
        UErrorCode error = U_ZERO_ERROR;
        const auto *nfd = icu_74::Normalizer2::getNFDInstance(error);
        if (error > U_ZERO_ERROR || !nfd) {
            throw std::runtime_error("ICU NFD indisponível");
        }
        icu_74::UnicodeString base;
        for (int i = 0; i < unicode.length();) {
            const auto c = unicode.char32At(i);
            i += 1 + (c > 65535);
            icu_74::UnicodeString decomposition;
            if (uscript_getScript(c, &error) == USCRIPT_GREEK &&
                nfd->getDecomposition(c, decomposition)) {
                base.append(decomposition.char32At(0));
            } else if (c != 0x0345) {
                base.append(c);
            }
        }
        unicode = std::move(base);
    }
    unicode.foldCase();
    std::u32string letters;
    for (int i = 0; i < unicode.length();) {
        const auto c = unicode.char32At(i);
        i += 1 + (c > 65535);
        if (u_isalnum(c)) {
            letters += c;
        }
    }
    return letters;
}

Grams grams(const std::string &text) {
    const auto letters = normalize(text);
    Grams keys;
    for (std::size_t i = 3; i < letters.size(); ++i) {
        keys.insert(letters.substr(i - 3, 4));
    }
    return keys;
}

std::optional<Bounds> bounds(const std::string &value) {
    std::istringstream in(value);
    Bounds b{};
    char sep;
    for (int i = 0; i < 4; ++i) {
        if ((i && (!(in >> sep) || sep != ',')) || !(in >> b[i]) ||
            b[i] < 0 || b[i] > 1000) {
            return {};
        }
    }
    if (in >> sep || b[0] >= b[2] || b[1] >= b[3]) {
        return {};
    }
    return b;
}

struct Reference {
    int index;
    std::string type;
    Grams keys;
    std::optional<Bounds> box;
    std::u32string letters;
    std::string text;
};

std::string owned(xmlChar *s) {
    std::unique_ptr<xmlChar, decltype(xmlFree)> ptr(s, xmlFree);
    return s ? reinterpret_cast<const char *>(s) : "";
}

std::vector<Reference> references(const std::string &xml, bool lines = false,
                                  bool fold_greek = false) {
    if (xml.contains("<!DOCTYPE") || xml.contains('\0') || !std::in_range<int>(xml.size())) {
        throw std::invalid_argument("XML editorial inválido");
    }
    std::unique_ptr<xmlDoc, decltype(&xmlFreeDoc)> doc(
        xmlReadMemory(xml.data(), static_cast<int>(xml.size()), nullptr, "UTF-8",
                      XML_PARSE_NONET | XML_PARSE_NOERROR | XML_PARSE_NOWARNING), xmlFreeDoc);
    auto *root = doc ? xmlDocGetRootElement(doc.get()) : nullptr;
    auto chars = [](const char *s) { return reinterpret_cast<const xmlChar *>(s); };
    if (!root || !xmlStrEqual(root->name, chars("pagina"))) {
        throw std::invalid_argument("Esperado XML editorial com raiz pagina");
    }
    std::vector<Reference> refs;
    int index = 0;
    for (auto *node = root->children; node; node = node->next) {
        if (node->type != XML_ELEMENT_NODE || !xmlStrEqual(node->name, chars("bloco"))) {
            continue;
        }
        ++index;
        auto type = owned(xmlGetProp(node, chars("tipo")));
        static constexpr std::string_view types[]{"cabecalho", "rodape", "texto_principal",
                                                  "aparato_critico", "nota", "nota_marginal"};
        if (!std::ranges::contains(types, type)) {
            type = "outro";
        }
        const auto text = owned(xmlNodeGetContent(node));
        refs.push_back({index, type, lines ? Grams{} : grams(text),
                        bounds(owned(xmlGetProp(node, chars("bbox")))), lines ? normalize(text, fold_greek) : std::u32string{}, lines ? text : std::string{}});
    }
    if (refs.empty()) {
        throw NoEditorialBlocks("XML editorial sem blocos");
    }
    return refs;
}

std::optional<double> proximity(Box box, const ColumnLayout &layout, const Reference &ref) {
    const double x = 1000.0 * (box.left + box.width * 0.5) / layout.width;
    const double y = 1000.0 * (box.top + box.height * 0.5) / layout.height;
    if (ref.box) {
        const auto [l, t, r, b] = *ref.box;
        const double dx = std::max({l - x, x - r, 0.0});
        const double dy = std::max({t - y, y - b, 0.0});
        return std::exp(-std::hypot(dx, dy) / 120.0);
    }
    return {};
}

struct Match {
    const Reference *source = nullptr;
    double support = 0;
    std::optional<double> proximity;
    double score = 0;
    bool accepted = false;
    bool distinct = false;
    std::size_t begin = 0, end = 0;
    bool contextual = false;
};

Match rank(const Grams &keys, Box box, const ColumnLayout &layout,
           const std::vector<Reference> &refs) {
    if (keys.size() < 6) {
        return {};
    }
    Match best;
    double rival = 0;
    for (const auto &ref : refs) {
        const auto hits = std::ranges::count_if(keys, [&](const auto &key) {
            return ref.keys.contains(key);
        });
        if (hits < 6) {
            continue;
        }
        Match m{&ref, double(hits) / keys.size(), {}};
        m.proximity = proximity(box, layout, ref);
        m.score = 0.8 * m.support + 0.2 * m.proximity.value_or(0.5);
        const bool different = best.source && best.source->type != ref.type;
        if (m.score > best.score) {
            if (different) {
                rival = std::max(rival, best.score);
            }
            best = m;
        } else if (different) {
            rival = std::max(rival, m.score);
        }
    }
    best.accepted = best.support >= 0.35 && best.score >= 0.55 && best.score - rival >= 0.12;
    return best;
}
}

export void apply_editorial(ColumnLayout &layout, const std::string &xml) {
    if (layout.width <= 0 || layout.height <= 0) {
        throw std::invalid_argument("Dimensões inválidas para associação editorial");
    }
    const auto refs = references(xml);
    for (auto &block : layout.blocks) {
        std::string text;
        std::set<std::string> types;
        bool weak_edge = false;
        for (const auto &line : block.lines) {
            text += line.text;
            const auto keys = grams(line.text);
            const auto hit = rank(keys, line.box, layout, refs);
            if (hit.accepted) {
                types.insert(hit.source->type);
            } else if (keys.size() >= 6 && hit.support < 0.15 &&
                       (&line == &block.lines.front() || &line == &block.lines.back())) {
                weak_edge = true;
            }
        }
        const auto m = rank(grams(text), block.box, layout, refs);
        if (m.accepted) {
            types.insert(m.source->type);
        }
        const bool matched = m.accepted && !weak_edge && types.size() == 1 && m.source->type != "outro";
        block.tipo = matched ? m.source->type : "outro";
        block.editorial_status = matched ? "matched" : types.size() > 1 ? "mixed" : "unresolved";
        block.editorial_source = matched ? m.source->index : 0;
        block.text_support = m.support;
        block.proximity = m.proximity;
    }
}

namespace {
// Semi-global Levenshtein: consume the complete OCR line, allowing free
// prefixes and suffixes in the reference block (which may have no newlines).
void similarity(std::u32string_view line, std::u32string_view ref, Match &match) {
    std::vector<int> row(line.size() + 1);
    std::iota(row.begin(), row.end(), 0);
    std::vector<std::size_t> starts(row.size());
    std::size_t offset = 0;
    int best = row.back();
    for (const auto c : ref) {
        auto start = starts[0];
        starts[0] = ++offset;
        int diagonal = 0;
        for (std::size_t i = 1; i < row.size(); ++i) {
            const int old = row[i];
            row[i] = std::min({old + 1, row[i - 1] + 1, diagonal + (c != line[i - 1])});
            const auto prior = starts[i];
            if (row[i] == diagonal + (c != line[i - 1])) {
                starts[i] = start;
            } else if (row[i] == row[i - 1] + 1) {
                starts[i] = starts[i - 1];
            }
            start = prior;
            diagonal = old;
        }
        if (row.back() < best) {
            best = row.back();
            match.begin = starts.back();
            match.end = offset;
        }
        if (best == 0) {
            break;
        }
    }
    match.support = 1.0 - double(best) / line.size();
}

Match align_line(const EditorialLine &line, const ColumnLayout &layout,
                 const std::vector<Reference> &refs, bool fold_greek) {
    const auto text = normalize(line.text, fold_greek);
    if (text.size() < 10) {
        return {};
    }
    Match best;
    double runner_up = 0;
    for (const auto &ref : refs) {
        if (ref.letters.size() < 10) {
            continue;
        }
        Match m{&ref};
        similarity(text, ref.letters, m);
        m.proximity = proximity(line.box, layout, ref);
        m.score = 0.8 * m.support + 0.2 * m.proximity.value_or(0.5);
        if (m.score > best.score) {
            runner_up = best.score;
            best = m;
        } else {
            runner_up = std::max(runner_up, m.score);
        }
    }
    best.distinct = best.score - runner_up >= 0.12;
    best.accepted = best.support >= 0.65 && best.score >= 0.63 &&
                    best.distinct && best.source->type != "outro";
    return best;
}

// Only examine gaps between independently accepted anchors. Each intermediate
// line must locate its own text, in order, within the remaining interval.
void refine_sequence(std::vector<Match> &matches, const EditorialBlock &block, bool fold_greek) {
    std::optional<std::size_t> previous;
    for (std::size_t right = 0; right < matches.size(); ++right) {
        const auto &b = matches[right];
        if (!b.accepted) {
            continue;
        }
        const auto left = std::exchange(previous, right);
        if (!left || right <= *left + 1 || right > *left + 4) {
            continue;
        }
        const auto &a = matches[*left];
        if (a.source != b.source || a.end >= b.begin) {
            continue;
        }
        auto cursor = a.end;
        for (auto i = *left + 1; i < right && cursor < b.begin; ++i) {
            auto &m = matches[i];
            if (m.source != a.source || !m.distinct || m.support < 0.55) {
                continue;
            }
            const auto text = normalize(block.lines[i].text, fold_greek);
            const auto remaining = std::u32string_view(a.source->letters).substr(
                cursor, b.begin - cursor);
            Match hit;
            similarity(text, remaining, hit);
            if (hit.support < 0.55 || hit.support + 0.03 < m.support) {
                continue;
            }
            m.support = hit.support;
            m.begin = cursor + hit.begin;
            m.end = cursor + hit.end;
            m.contextual = true;
            m.accepted = true;
            cursor = m.end;
        }
    }
}

Box enclose(Box a, Box b) {
    const auto x = std::min(a.left, b.left);
    const auto y = std::min(a.top, b.top);
    return {x, y, std::max(a.left + a.width, b.left + b.width) - x,
            std::max(a.top + a.height, b.top + b.height) - y};
}
}

export void apply_editorial_lines(ReconstructedPage &page, const std::string &xml,
                                  bool sequential = false, bool fold_greek = false) {
    auto &layout = page.geometry;
    page.editorial_greek_fold = fold_greek;
    if (layout.width <= 0 || layout.height <= 0) {
        throw std::invalid_argument("Dimensões inválidas para associação editorial");
    }
    const auto refs = references(xml, true, fold_greek);
    std::vector<EditorialBlock> blocks;
    std::vector<std::vector<std::pair<std::size_t, std::size_t>>> targets;
    for (const auto &original : layout.blocks) {
        auto &map = targets.emplace_back();
        std::vector<Match> matches;
        for (const auto &line : original.lines) {
            matches.push_back(align_line(line, layout, refs, fold_greek));
        }
        if (sequential) {
            refine_sequence(matches, original, fold_greek);
        }
        // A missing match is not a boundary. Only separate adjacent lines
        // with distinct references, requiring at least one strong match.
        for (std::size_t start = 0; start < matches.size();) {
            auto end = start + 1;
            while (end < matches.size()) {
                const auto &a = matches[end - 1];
                const auto &b = matches[end];
                if (a.distinct && b.distinct && a.source != b.source && (a.accepted || b.accepted) &&
                    a.support >= 0.50 && b.support >= 0.50) {
                    break;
                }
                ++end;
            }
            auto &part = blocks.emplace_back(original.zone, original.source_block,
                                            original.lines[start].box, std::vector<EditorialLine>{});
            part.line_alignment = true;
            part.editorial_continuation = original.editorial_continuation || start != 0;
            const auto *source = matches[start].source;
            bool unanimous = true;
            for (auto i = start; i < end; ++i) {
                const auto &m = matches[i];
                unanimous &= m.accepted && m.source == source;
                map.emplace_back(blocks.size() - 1, part.lines.size());
                auto &line = part.lines.emplace_back(original.lines[i]);
                line.alignment = m.support;
                line.aligned = m.accepted;
                line.contextual = m.contextual;
                if (sequential && m.end > m.begin) {
                    line.reference_span = std::pair{m.begin, m.end};
                }
                line.candidate_block = m.source ? m.source->index : 0;
                line.candidate_type = m.source ? m.source->type : "";
                line.candidate_proximity = m.proximity;
                part.box = enclose(part.box, line.box);
                part.text_support += m.support;
            }
            part.text_support /= part.lines.size();
            part.editorial_status = unanimous ? "matched" : "unresolved";
            if (unanimous) {
                part.tipo = source->type;
                part.editorial_source = source->index;
                part.proximity = proximity(part.box, layout, *source);
            }
            start = end;
        }
    }
    for (auto &reading : page.readings) {
        auto &t = reading.target;
        std::tie(t.block, t.line) = targets.at(t.block).at(t.line);
    }
    layout.blocks = std::move(blocks);
    refresh_scripts(page);
}
}

namespace pdfocr::ocr {
export struct EditorialSource {
    std::string type;
    std::optional<std::array<int, 4>> box;
    std::size_t length;
    std::u32string letters;
    std::string text;
};

export std::vector<EditorialSource> editorial_sources(const std::string &xml, bool fold_greek) {
    std::vector<EditorialSource> sources;
    for (const auto &ref : references(xml, true, fold_greek)) {
        sources.push_back({ref.type, ref.box, ref.letters.size(), ref.letters, ref.text});
    }
    return sources;
}
}
