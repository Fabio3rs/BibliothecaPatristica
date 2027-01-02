export module pdfocr.ocr.kg_boundaries;
import std;
import nlohmann_json;
import pdfocr.ocr.kg_unicode;
import pdfocr.ocr.kg_summaries;
import pdfocr.ocr.kg_spans;

namespace pdfocr::ocr::kg {
namespace boundaries {
using S = std::string;
using J = nlohmann::json;
namespace fs = std::filesystem;

std::set<S> words(const S &text) {
    std::set<S> out;
    S word;
    auto flush = [&] {
        if (!word.empty()) {
            out.insert(word);
            word.clear();
        }
    };
    for (const auto &g : glyphs(text)) {
        if (g.letter || g.digit) {
            word += g.key;
        } else {
            flush();
        }
    }
    flush();
    return out;
}

bool body(const J &block) {
    static const std::set<S> types{
        "titulo",  "title",   "texto_principal", "body",    "secao",
        "section", "rubrica", "rubric",          "citacao", "quote"};
    return types.contains(block.at("type").get<S>());
}

// Latin document headings, including a possible footnote marker.
// Keep the original byte offset, including the marker but not indentation.
std::vector<std::size_t> rubrics(const S &text) {
    static const std::regex heading(
        R"(^(\([a-z0-9]+\)[ \t]*)?(EXEMPLUM|EPISTOLA|RESPONSIO|CONFESSIO|APPENDIX)[ \t]+[A-Z].*)");
    std::vector<std::size_t> out;
    std::size_t pos = 0;
    while (pos < text.size()) {
        const auto end = text.find('\n', pos);
        const auto first = text.find_first_not_of(" \t", pos);
        if (first < end &&
            (end == S::npos ? text.size() : end) - first <= 200 &&
            std::regex_match(text.substr(first, end - first), heading)) {
            out.push_back(first);
        }
        if (end == S::npos) {
            break;
        }
        pos = end + 1;
    }
    return out;
}

struct Draft {
    J spans = J::array(), candidates = J::array(), blockers = J::array();
    int section = 1, starts = 0;
    std::set<S> title;
    explicit Draft(const S &name) : title(words(name)) {}
    void page(int page, const S &key, const J &summary, const J &blocks,
              bool inside, J &signals) {
        const bool verified = summary.at("ocr_match") == "verified";
        bool start = false;
        if (!verified) {
            signals.push_back(summary.at("ocr_match"));
            if (inside) {
                blockers.push_back(std::format("unverified_page:{}", page));
            }
        } else {
            if (summary.at("reset") == 1) {
                signals.push_back("context_reset");
            }
            if (summary.at("status") == "metadata_pending" ||
                !summary.at("issues").empty() ||
                !summary.at("conflicts").empty()) {
                signals.push_back("review_metadata");
            }
            for (const auto &seg : summary.at("segments")) {
                if (seg.at("kind") == "transition") {
                    signals.push_back("transition");
                }
                if (seg.at("kind") == "work_start" &&
                    seg.contains("work_key") && seg.at("work_key") == key) {
                    start = true;
                    signals.push_back("work_start");
                }
                if (seg.contains("work_key") &&
                    seg.at("work_key").is_string() &&
                    seg.at("work_key") != "" && seg.at("work_key") != key) {
                    signals.push_back("other_work");
                    if (inside && starts > 0) {
                        blockers.push_back(std::format("mixed_work:{}", page));
                    }
                }
            }
        }
        if (!inside) {
            return;
        }
        for (const auto &block : blocks) {
            if (!body(block)) {
                continue;
            }
            const auto &text = block.at("text").get_ref<const S &>();
            const auto id = block.at("block_id").get<S>();
            if (!verified) {
                continue;
            }
            if (start && title.size() >= 2 && text.size() <= 768 &&
                std::ranges::includes(words(text), title)) {
                ++starts;
                signals.push_back("title_match");
                candidates.push_back({{"kind", "title"},
                                      {"page", page},
                                      {"block_id", id},
                                      {"start_byte", 0u},
                                      {"quote", text}});
            }
            if (starts != 1) {
                continue;
            }
            auto append = [&](std::size_t from, std::size_t to) {
                if (from < to &&
                    !blank(std::string_view(text).substr(from, to - from))) {
                    spans.push_back({{"section", std::format("s{}", section)},
                                     {"page", static_cast<unsigned>(page)},
                                     {"block_id", id},
                                     {"block_sha256", block.at("block_sha256")},
                                     {"start_byte", from},
                                     {"end_byte", to}});
                }
            };
            std::size_t from = 0;
            for (auto cut : rubrics(text)) {
                if (blank(std::string_view(text).substr(0, cut))) {
                    cut = 0;
                    if (spans.empty()) {
                        continue;
                    }
                }
                append(from, cut);
                from = cut;
                ++section;
                signals.push_back("possible_document_change");
                auto first = text.find_first_not_of(" \t\n", cut);
                candidates.push_back(
                    {{"kind", "rubric"},
                     {"page", page},
                     {"block_id", id},
                     {"start_byte", cut},
                     {"quote",
                      text.substr(first, text.find('\n', first) - first)}});
            }
            append(from, text.size());
        }
    }
};
} // namespace boundaries

namespace boundaries {
J index_hints(const J &entries, const J &candidates) {
    auto hints = J::array();
    for (const auto &candidate : candidates) {
        if (candidate.at("kind") != "rubric") {
            continue;
        }
        auto terms = words(candidate.at("quote").get<S>());
        std::erase_if(terms, [](const S &word) { return word.size() < 5; });
        if (terms.size() < 2) {
            continue;
        }
        int count = 0;
        for (const auto &entry : entries) {
            if (!entry.at("text").is_string()) {
                continue;
            }
            const auto text = entry.at("text").get<S>();
            for (auto part : std::views::split(text, '.')) {
                const S phrase(part.begin(), part.end());
                if (phrase.size() > 300 || phrase.size() < 10) {
                    continue;
                }
                const auto lower = folded(phrase);
                if (std::ranges::count_if(terms, [&](const S &w) {
                        return lower.contains(w);
                    }) < 2) {
                    continue;
                }
                const auto tokens = words(phrase);
                if (std::ranges::count_if(terms, [&](const S &w) {
                        return tokens.contains(w);
                    }) >= 2) {
                    hints.push_back({{"entry_key", entry.at("id")},
                                     {"phrase", phrase},
                                     {"rubric", candidate.at("quote")},
                                     {"page", candidate.at("page")},
                                     {"block_id", candidate.at("block_id")}});
                    ++count;
                    break;
                }
            }
            if (count >= 5) {
                break;
            }
        }
    }
    return hints;
}

struct Verse {
    J row;
    std::set<S> terms;
};

J compare_verse(const std::vector<Verse> &verses, const J &occurrence,
                const S &context) {
    const auto terms = words(context);
    J result = {{"cited", nullptr}};
    double best = 0, cited = 0;
    const Verse *closest = nullptr;
    for (const auto &v : verses) {
        const auto shared = std::ranges::count_if(
            v.terms, [&](const auto &t) { return terms.contains(t); });
        const double score =
            double(shared) / std::max<std::size_t>(1, v.terms.size());
        if (v.row.at("chapter") == occurrence.at("chapter") &&
            v.row.at("verse") == occurrence.at("verse")) {
            result["cited"] = v.row;
            cited = score;
        }
        if (shared >= 8 && score > best) {
            best = score;
            closest = &v;
        }
    }
    if (closest && best >= 0.75 && best > cited + 0.25) {
        result["alternative_for_review"] = closest->row;
    }
    return result;
}
} // namespace boundaries

void cross_references(nlohmann::json &report, ReferenceSources &sources,
                      const std::string &version, const nlohmann::json &catalog,
                      const std::function<std::string(int)> &read) {
    using namespace boundaries;
    const auto entries = sources.entries(report.at("volume").get<S>());
    auto &refs = report["cross_references"];
    refs = {{"version", version},
            {"index_entries", entries.size()},
            {"index_hints", index_hints(entries, report.at("candidates"))},
            {"scripture", J::array()}};
    if (report.at("manifest").is_null()) {
        return;
    }
    const auto &manifest = report.at("manifest");
    const auto blocks = delimit_work(manifest, read);
    std::map<S, std::vector<Verse>> cache;
    std::map<int, std::vector<std::size_t>> by_page;
    for (std::size_t i = 0; i < blocks.size(); ++i) {
        by_page[manifest.at("spans").at(i).at("page").get<int>()].push_back(i);
    }
    for (const auto &page : report.at("pages")) {
        const auto n = page.at("page").get<int>();
        if (!by_page.contains(n)) {
            continue;
        }
        for (const auto &ref : page.at("summary").at("scripture")) {
            const auto raw = ref.at("raw").get<S>();
            if (raw.empty() || !ref.contains("occurrences")) {
                continue;
            }
            for (const auto i : by_page.at(n)) {
                const auto &block = blocks.at(i);
                const auto &text = block.at("text").get_ref<const S &>();
                const auto pos = text.find(raw);
                if (pos == S::npos || text.find(raw, pos + 1) != S::npos) {
                    continue;
                }
                auto begin = pos > 220 ? pos - 220 : 0;
                while (begin < pos && (static_cast<unsigned char>(text[begin]) &
                                       0xc0) == 0x80) {
                    ++begin;
                }
                const auto context = text.substr(begin, pos - begin);
                for (const auto &occ : ref.at("occurrences")) {
                    if (occ.value("status", "") != "normalized" ||
                        !occ.contains("book_key") ||
                        !occ.at("book_key").is_string()) {
                        continue;
                    }
                    const auto key = occ.at("book_key").get<S>();
                    if (!catalog.contains(key)) {
                        continue;
                    }
                    const auto book = catalog.at(key).get<S>();
                    if (!cache.contains(book)) {
                        auto &list = cache[book];
                        for (const auto &row : sources.verses(version, book)) {
                            list.push_back(
                                {row, words(row.at("text").get<S>())});
                        }
                    }
                    auto match = compare_verse(cache.at(book), occ, context);
                    match["raw"] = raw;
                    match["locator"] = block.at("id");
                    match["context"] = context;
                    match["book"] = book;
                    match["occurrence"] = occ;
                    refs["scripture"].push_back(std::move(match));
                }
            }
        }
    }
}
export struct BoundaryVolume {
    std::string volume;
    nlohmann::json works;
    std::map<int, std::filesystem::path> files;
    std::map<std::string, int> numbers;

    BoundaryVolume(SummarySources &sources, const std::string &id,
                   const std::string &root)
        : BoundaryVolume(id, root) {
        works = sources.works(volume);
    }
    BoundaryVolume(const std::string &id, const std::string &root)
        : volume(id) {
        using namespace boundaries;
        if (!std::regex_match(volume,
                              std::regex("[A-Za-z]+[0-9]+(\\.[0-9]+)?"))) {
            throw std::invalid_argument("Volume inválido");
        }
        const std::regex pattern(R"(^.*-([0-9]+)\.txt$)");
        for (const auto &entry :
             fs::directory_iterator(fs::path(root) / volume / "text")) {
            const auto name = entry.path().filename().string();
            std::smatch match;
            if (std::regex_match(name, match, pattern)) {
                int n = std::stoi(match[1]);
                if (n <= 0 || !files.emplace(n, entry.path()).second) {
                    throw std::invalid_argument("Página duplicada ou inválida");
                }
                numbers.emplace(name, n);
            }
        }
    }
    int physical(const nlohmann::json &path) const {
        if (!path.is_string()) {
            return 0;
        }
        auto name =
            std::filesystem::path(path.get<std::string>()).filename().string();
        return numbers.contains(name) ? numbers.at(name) : 0;
    }
    std::string read(int n) const {
        std::ifstream in(files.at(n), std::ios::binary);
        if (!in) {
            throw std::runtime_error("Falha na leitura do OCR");
        }
        return std::string(std::istreambuf_iterator<char>(in), {});
    }
};

export nlohmann::json boundary_report(
    SummarySources &sources, const BoundaryVolume &input,
    const std::string &key, std::int64_t run = 0,
    ReferenceSources *refs = nullptr,
    const std::string &version = "VulgClementine",
    const std::function<void(int, const nlohmann::json &)> &on_page = {}) {
    using namespace boundaries;
    const auto &[volume, works, files, numbers] = input;
    if (key.empty() || run < 0) {
        throw std::invalid_argument("Informe obra e run válidos");
    }
    const auto work = std::ranges::find_if(
        works, [&](const J &w) { return w.at("work_key") == key; });
    if (work == works.end()) {
        throw std::invalid_argument("Obra ausente neste volume");
    }
    const int first = input.physical(work->at("start_file"));
    if (!first) {
        throw std::invalid_argument("Início físico não localizado");
    }
    int last = input.physical(work->at("end_file"));
    S method = "explicit";
    if (last < first) {
        last = files.rbegin()->first;
        method = "volume_end";
        for (const auto &w : works) {
            auto next = input.physical(w.at("start_file"));
            if (next > first && next <= last) {
                last = next - 1;
                method = "next_start";
            }
        }
    }
    Draft draft(work->at("title").get<S>());
    J pages = J::array();
    std::set<std::int64_t> runs;
    auto read = [&](int n) { return input.read(n); };
    auto it = files.find(first);
    if (it != files.begin()) {
        --it;
    }
    int expected = first;
    for (; it != files.end(); ++it) {
        const int n = it->first;
        bool inside = n >= first && n <= last;
        if (inside) {
            if (n != expected) {
                draft.blockers.push_back(
                    std::format("missing_page:{}", expected));
            }
            expected = n + 1;
        }
        const auto xml = read(n);
        auto summary = sources.page(volume, n, run, xml);
        auto signals = J::array();
        if (inside && summary.contains("run")) {
            runs.insert(summary.at("run").get<std::int64_t>());
        }
        try {
            bool recovered = false;
            auto blocks =
                inside ? work_blocks(xml, true, &recovered) : J::array();
            if (recovered) {
                signals.push_back("html_verified");
            }
            if (inside && on_page) {
                on_page(n, blocks);
            }
            draft.page(n, key, summary, blocks, inside, signals);
        } catch (const std::invalid_argument &err) {
            draft.blockers.push_back(std::format("ocr:{}:{}", n, err.what()));
        }
        pages.push_back({{"page", n},
                         {"inside", inside},
                         {"signals", signals},
                         {"summary", std::move(summary)}});
        if (n > last) {
            break;
        }
    }
    if (expected <= last) {
        draft.blockers.push_back("missing_end");
    }
    if (runs.size() > 1) {
        draft.blockers.push_back("mixed_runs");
    }
    if (draft.starts != 1) {
        draft.blockers.push_back("no_unique_title");
    }
    J manifest = nullptr;
    if (draft.blockers.empty() && !draft.spans.empty()) {
        const auto &end = draft.spans.back();
        draft.candidates.push_back({{"kind", "end_of_selection"},
                                    {"page", end.at("page")},
                                    {"block_id", end.at("block_id")},
                                    {"end_byte", end.at("end_byte")},
                                    {"method", method}});
        manifest = {{"schema_version", "kg-work-manifest-v1"},
                    {"work_key", key},
                    {"volume", volume},
                    {"basis", "kg-ocr-model-text-1"},
                    {"spans", draft.spans}};
        delimit_work(manifest, read);
    }
    J report = {{"schema_version", "kg-boundaries-v1"},
                {"volume", volume},
                {"work", *work},
                {"first", first},
                {"last", last},
                {"end_method", method},
                {"review_required", true},
                {"pages", std::move(pages)},
                {"candidates", draft.candidates},
                {"blockers", draft.blockers},
                {"manifest", std::move(manifest)}};
    if (refs) {
        std::ifstream names("tools/knowledge_graph/bible-books.json");
        cross_references(report, *refs, version, J::parse(names), read);
    }
    return report;
}
export nlohmann::json
boundary_report(SummarySources &sources, const std::string &volume,
                const std::string &key, const std::string &root,
                std::int64_t run = 0, ReferenceSources *refs = nullptr,
                const std::string &version = "VulgClementine") {
    return boundary_report(sources, BoundaryVolume(sources, volume, root),
                           key, run, refs, version);
}
} // namespace pdfocr::ocr::kg
