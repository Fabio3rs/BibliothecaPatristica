export module pdfocr.ocr.kg_boundaries_v2;
import std;
import nlohmann_json;
import pdfocr.ocr.kg_unicode;
import pdfocr.ocr.kg_summaries;
import pdfocr.ocr.kg_boundaries;
import pdfocr.ocr.kg_volume;
import pdfocr.ocr.kg_spans;

namespace pdfocr::ocr::kg {
namespace v2 {
using J = nlohmann::json;
using S = std::string;
using Terms = std::vector<S>;
using Pos = std::pair<int, std::size_t>;

Terms terms(const S &text) {
    static const std::set<S> stop = {
        "de",     "et",          "ad",
        "in",     "seu",         "vel",
        "ex",     "a",           "s",
        "b",      "ab",          "br",
        "sancti", "liber",       "libri",
        "unus",   "duo",         "duodecim",
        "cum",    "praefatione", "dissertationibus"};
    Terms out;
    S word;
    auto flush = [&] {
        if (!word.empty() && !stop.contains(word)) {
            out.push_back(word);
        }
        word.clear();
    };
    for (const auto &g : glyphs(text)) {
        if (!g.letter) {
            flush();
        } else {
            word += g.key == "æ"   ? "ae"
                    : g.key == "œ" ? "oe"
                    : g.key == "ſ" ? "s"
                                   : g.key;
        }
    }
    flush();
    return out;
}

// One insertion, deletion or substitution in longer Latin words.
bool near(const S &a, const S &b) {
    if (a == b) {
        return true;
    }
    if (a.size() > b.size()) {
        return near(b, a);
    }
    if (a.size() < 5 || b.size() > a.size() + 1 ||
        a.find_first_not_of("abcdefghijklmnopqrstuvwxyz") != S::npos ||
        b.find_first_not_of("abcdefghijklmnopqrstuvwxyz") != S::npos) {
        return false;
    }
    auto i = std::mismatch(a.begin(), a.end(), b.begin()).first - a.begin();
    return a.substr(i + (a.size() == b.size())) == b.substr(i + 1);
}

double coverage(const Terms &query, const Terms &words) {
    if (query.empty()) {
        return 0;
    }
    auto remaining = words;
    int count = 0;
    for (const auto &q : query) {
        auto it = std::ranges::find_if(remaining,
                                       [&](const S &s) { return near(q, s); });
        if (it != remaining.end()) {
            remaining.erase(it);
            ++count;
        }
    }
    return double(count) / query.size();
}

struct Entry {
    S id, title;
    int page;
    Terms words;
};
struct Alphabet {
    std::map<S, Terms> rows;
    std::map<S, std::set<S>> by_word;
    void add(const S &id, const S &text) {
        auto &words = rows[id];
        words = terms(text);
        for (const auto &word : words) {
            by_word[word].insert(id);
        }
    }
    J lookup(const Terms &query) const {
        J hits = J::array();
        if (query.size() < 2) {
            return hits;
        }
        std::set<S> ids;
        for (const auto &word : query) {
            if (auto it = by_word.find(word); it != by_word.end()) {
                ids.insert(it->second.begin(), it->second.end());
            }
        }
        for (const auto &id : ids) {
            const auto &words = rows.at(id);
            for (std::size_t i = 0; i < words.size(); ++i) {
                if (words[i] != query.front()) {
                    continue;
                }
                Terms part(words.begin() + i,
                           words.begin() +
                               std::min(words.size(), i + query.size() + 2));
                if (coverage(query, part) == 1) {
                    hits.push_back({{"entry_key", id},
                                    {"term_offset", i},
                                    {"terms", part}});
                    break;
                }
            }
            if (hits.size() == 3) {
                break;
            }
        }
        return hits;
    }
};

struct Work {
    J row, original = nullptr;
    int first = 0, last = 0, target = 0;
    Pos start{}, stop{};
    std::set<int> starts;
    bool continuation = false;
    bool body_only = false;
    Terms title, alias;
};
using Pages = std::map<int, J>;

bool body(const J &b) {
    static const std::set<S> types = {
        "texto_principal", "body",    "titulo", "title",   "secao",
        "section",         "rubrica", "rubric", "citacao", "quote"};
    return types.contains(b.at("type").get<S>());
}

void locate(Work &w, const Pages &pages) {
    if (!w.original.is_null()) {
        const auto &s = w.original.at("spans").front();
        w.start = {s.at("page").get<int>(),
                   std::stoul(s.at("block_id").get<S>().substr(1)) - 1};
        w.row["method"] = "v1";
        return;
    }
    static const std::regex upper("[A-Z]{3}");
    static const std::regex running(R"(^\s*\d+\s+[^\n]+\s+\d+\s*$)");
    int best = 0;
    bool tied = false;
    for (auto it = pages.lower_bound(w.first);
         it != pages.end() && it->first <= w.last; ++it) {
        const int n = it->first;
        if (n > w.first + 10 && n != w.target && !w.starts.contains(n)) {
            continue;
        }
        const auto &blocks = it->second;
        for (std::size_t i = 0; i < blocks.size(); ++i) {
            const auto &b = blocks.at(i);
            if (!body(b) && b.at("type") != "cabecalho" &&
                b.at("type") != "rodape") {
                continue;
            }
            const auto &text = b.at("text").get_ref<const S &>();
            S heading;
            std::istringstream lines(text);
            for (S line; std::getline(lines, line) && heading.size() < 450;) {
                if (blank(line)) {
                    continue;
                }
                if (heading.empty() &&
                    line.find_first_not_of(" \t0123456789,-") == S::npos) {
                    continue;
                }
                if (line.size() > 240 || !std::regex_search(line, upper)) {
                    break;
                }
                heading += line + "\n";
            }
            if (heading.empty() || std::regex_match(heading, running)) {
                continue;
            }
            if (b.at("type") == "cabecalho" &&
                std::ranges::count(heading, '\n') == 1 &&
                !w.starts.contains(n) && n != w.target && n != w.first) {
                continue;
            }
            if (i == 0 && b.at("type") == "cabecalho" &&
                heading.find_first_of("0123456789") != S::npos &&
                std::ranges::count(heading, '\n') < 3) {
                continue;
            }
            auto words = terms(heading);
            double match =
                std::max(coverage(w.title, words), coverage(w.alias, words));
            bool fragments =
                std::ranges::find(w.title, "fragmenta") != w.title.end() &&
                heading.contains("FRAGMENTA") && heading.contains("EX LIBRO");
            if (fragments) {
                match = std::max(match, 0.80);
            }
            if (match < 0.74 || (words.size() < 2 && w.title.size() != 1)) {
                continue;
            }
            int score = int(match * 100) + (w.starts.contains(n) ? 20 : 0) +
                        (std::ranges::count(heading, '\n') >= 2 ? 5 : 0) +
                        (n == w.target ? 10 : 0) + (n == w.first ? 5 : 0);
            if (score < best) {
                continue;
            }
            tied = score == best;
            best = score;
            w.start = {n, i};
            w.row["heading"] = heading;
            w.row["score"] = score;
            w.row["method"] = fragments ? "collection_heading" : "title";
        }
    }
    if (tied) {
        w.start = {};
        w.row["blockers"].push_back("ambiguous_title");
    }
}

struct Cut {
    std::size_t byte;
    S kind;
    int number;
};
std::vector<Cut> cuts(const S &text) {
    static const Terms latin = {"",          "PRIMUS",  "SECUNDUS", "TERTIUS",
                                "QUARTUS",   "QUINTUS", "SEXTUS",   "SEPTIMUS",
                                "OCTAVUS",   "NONUS",   "DECIMUS",  "UNDECIMUS",
                                "DUODECIMUS"};
    static const Terms roman = {"",      "I",    "II",   "III", "IV",  "V",
                                "VI",    "VII",  "VIII", "IX",  "X",   "XI",
                                "XII",   "XIII", "XIV",  "XV",  "XVI", "XVII",
                                "XVIII", "XIX",  "XX"};
    static const std::regex label(
        R"(^[ \t]*(?:[0-9, -]+ |I )?(?:SANCTI [A-Z ]+ AD [A-Z ]+ )?(LIBER|FRAGMENTUM|DISSERTATIO) ([A-Z]+)(?:[.;]| \(Alias|$))");
    static const Terms feminine = {"",       "PRIMA",  "SECUNDA",
                                   "TERTIA", "QUARTA", "QUINTA"};
    std::vector<Cut> out;
    std::istringstream lines(text);
    std::size_t offset = 0;
    for (S line; std::getline(lines, line); offset += line.size() + 1) {
        std::smatch m;
        if (!std::regex_search(line, m, label)) {
            continue;
        }
        for (auto list : {&latin, &roman, &feminine}) {
            auto it = std::ranges::find(*list, m[2].str());
            if (it != list->end()) {
                auto byte =
                    m[1] == "DISSERTATIO" && m[2] == "PRIMA" &&
                            text.substr(0, offset).contains("DISSERTATIONES")
                        ? 0
                        : offset;
                out.push_back({byte, m[1].str(), int(it - list->begin())});
                break;
            }
        }
    }
    return out;
}

J build(Work &w, const Pages &pages, const S &volume) {
    if (!w.original.is_null() && w.last == w.row.at("last") &&
        (w.original.at("spans").back().at("section") != "s1" ||
         w.start.first == w.last)) {
        auto &spans = w.original.at("spans").get_ref<J::array_t &>();
        std::erase_if(spans, [&](const J &s) {
            Pos p{s.at("page").get<int>(),
                  std::stoul(s.at("block_id").get<S>().substr(1)) - 1};
            return p >= w.stop;
        });
        return std::move(w.original);
    }
    J spans = J::array();
    int number = 0, section = 1;
    S kind;
    for (auto it = pages.lower_bound(w.start.first);
         it != pages.end() && it->first <= w.last; ++it) {
        const auto n = it->first;
        const auto &blocks = it->second;
        for (std::size_t i = 0; i < blocks.size(); ++i) {
            const Pos pos{n, i};
            if (pos < w.start || pos >= w.stop) {
                continue;
            }
            const auto &b = blocks.at(i);
            const auto &text = b.at("text").get_ref<const S &>();
            const auto marks = cuts(text);
            if (pos != w.start && !body(b) &&
                !(b.at("type") == "cabecalho" && !marks.empty() &&
                  marks.front().number == number + 1)) {
                continue;
            }
            auto append = [&](std::size_t from, std::size_t to) {
                if (from == to ||
                    blank(std::string_view(text).substr(from, to - from))) {
                    return;
                }
                spans.push_back({{"section", "s" + std::to_string(section)},
                                 {"page", unsigned(n)},
                                 {"block_id", b.at("block_id")},
                                 {"block_sha256", b.at("block_sha256")},
                                 {"start_byte", from},
                                 {"end_byte", to}});
            };
            std::size_t from = 0;
            for (const auto &cut : marks) {
                if (cut.number != number + 1 || (number && cut.kind != kind)) {
                    continue;
                }
                append(from, cut.byte);
                from = cut.byte;
                number = cut.number;
                kind = cut.kind;
                section = number + (kind == "DISSERTATIO" ? 1 : 0);
                w.row["markers"].push_back({{"kind", kind},
                                            {"ordinal", number},
                                            {"page", n},
                                            {"block_id", b.at("block_id")},
                                            {"byte", from}});
            }
            append(from, text.size());
        }
    }
    return {{"schema_version", "kg-work-manifest-v1"},
            {"volume", volume},
            {"work_key", w.row.at("work_key")},
            {"basis", "kg-ocr-model-text-1"},
            {"spans", std::move(spans)}};
}

// Whole sections take precedence. Only split an oversized section between
// spans.
J plan(const J &spans, std::span<const std::size_t> tokens,
       std::size_t budget) {
    if (tokens.size() != spans.size() || !budget) {
        throw std::invalid_argument("Orçamento ou blocos inválidos");
    }
    J sections = J::array(), calls = J::array();
    std::size_t begin = 0, used = 0;
    auto flush = [&](std::size_t end) {
        if (end > begin) {
            calls.push_back({{"span_begin", begin},
                             {"span_end", end},
                             {"tokens", used},
                             {"first_section", spans.at(begin).at("section")},
                             {"last_section", spans.at(end - 1).at("section")},
                             {"fits", used <= budget}});
        }
        begin = end;
        used = 0;
    };
    for (std::size_t i = 0; i < tokens.size();) {
        auto id = spans.at(i).at("section");
        std::size_t end = i, total = 0;
        while (end < tokens.size() && spans.at(end).at("section") == id) {
            total += tokens[end++];
        }
        sections.push_back({{"section", id},
                            {"tokens", total},
                            {"first_page", spans.at(i).at("page")},
                            {"last_page", spans.at(end - 1).at("page")},
                            {"split", total > budget}});
        if (used + total > budget) {
            flush(i);
        }
        for (; i < end; ++i) {
            if (used + tokens[i] > budget) {
                flush(i);
            }
            used += tokens[i];
        }
        if (total > budget) {
            flush(end);
        }
    }
    flush(tokens.size());
    return {{"sections", sections}, {"calls", calls}};
}
} // namespace v2

export nlohmann::json boundaries_v2(SummarySources &sources,
                                    const std::string &index,
                                    const std::string &alphabetical,
                                    const std::string &volume,
                                    const std::string &root, std::int64_t run,
                                    int context, int output, int overhead) {
    using namespace v2;
    if (run < 0 || output <= 0 || overhead < 0 || context <= output ||
        context - output <= overhead) {
        throw std::invalid_argument("Run ou janela inválida");
    }
    BoundaryVolume input(sources, volume, root);
    if (input.works.empty()) {
        throw std::invalid_argument("Volume sem obras");
    }
    summaries::Reader catalog(index), alpha(alphabetical);
    std::vector<Entry> entries;
    for (
        const auto &e : catalog.rows(
            R"sql(SELECT json_object('id',e.id,'title',coalesce(e.target_raw,e.entry_raw),'file',e.target_file)
        FROM index_entries e JOIN index_sections s USING(section_key) WHERE s.volume_id=? ORDER BY e.id)sql",
            {volume})) {
        auto name = e.at("title").get<S>();
        entries.push_back({e.at("id").dump(), name,
                           input.physical(e.at("file")), terms(name)});
    }
    Alphabet lex;
    for (
        const auto &e : alpha.rows(
            R"sql(SELECT json_object('id',entry_key,'text',entry_raw) FROM alphabetical_entries JOIN alphabetical_sections USING(section_key) WHERE volume_id=?)sql",
            {volume})) {
        lex.add(e.at("id").get<S>(), e.at("text").get<S>());
    }
    std::vector<Work> works;
    Pages pages;
    for (const auto &item : input.works) {
        auto &w = works.emplace_back();
        const auto key = item.at("work_key").get<S>();
        w.row = {{"work_key", key},        {"title", item.at("title")},
                 {"blockers", J::array()}, {"review_required", true},
                 {"markers", J::array()},  {"manifest", nullptr},
                 {"status", "blocked"}};
        if (!input.physical(item.at("start_file"))) {
            w.row["blockers"].push_back("missing_start");
            continue;
        }
        auto baseline = boundary_report(
            sources, input, key, run, nullptr, "VulgClementine",
            [&](int n, const J &blocks) { pages.try_emplace(n, blocks); });
        w.first = baseline.at("first").get<int>();
        w.last = baseline.at("last").get<int>();
        w.stop = {w.last + 1, 0};
        w.row["first"] = w.first;
        w.row["last"] = w.last;
        w.row["end_method"] = baseline.at("end_method");
        w.row["v1_blockers"] = baseline.at("blockers");
        w.original = std::move(baseline.at("manifest"));
        std::set<std::int64_t> runs;
        for (const auto &p : baseline.at("pages")) {
            const auto &summary = p.at("summary");
            const int n = p.at("page").get<int>();
            if (summary.at("ocr_match") == "verified") {
                const auto id = summary.at("run").get<std::int64_t>();
                if (p.at("inside") == true) {
                    runs.insert(id);
                }
                for (const auto &seg : summary.at("segments")) {
                    if (!seg.contains("work_key") ||
                        seg.at("work_key") != key) {
                        continue;
                    }
                    if (p.at("inside") == true &&
                        seg.at("kind") == "title_page") {
                        w.starts.insert(n);
                    }
                    if (n == w.last + 1 && seg.at("kind") == "body" &&
                        runs.contains(id)) {
                        w.continuation = true;
                        w.row["possible_continuation"] = n;
                        w.body_only = std::ranges::all_of(
                            summary.at("segments"), [&](const J &part) {
                                return part.contains("work_key") &&
                                       part.at("work_key") == key &&
                                       part.at("kind") == "body";
                            });
                    }
                }
            }
            if (!p.at("inside").get<bool>()) {
                continue;
            }
            for (const auto &s : p.at("signals")) {
                if (s == "work_start") {
                    w.starts.insert(p.at("page").get<int>());
                }
            }
        }
        w.row["summary_starts"] = w.starts;
        w.title = terms(item.at("title").get<S>());
        double best = 0;
        for (const auto &e : entries) {
            if (e.page < w.first || e.page > w.last) {
                continue;
            }
            double score = std::min(coverage(w.title, e.words),
                                    coverage(e.words, w.title));
            if (score >= 0.60 && score > best) {
                best = score;
                w.alias = e.words;
                w.target = e.page;
                w.row["index_link"] = {{"id", e.id},
                                       {"title", e.title},
                                       {"page", e.page},
                                       {"score", score}};
            }
        }
        auto links = lex.lookup(w.title);
        if (links.empty() && !w.alias.empty()) {
            links = lex.lookup(w.alias);
        }
        w.row["alphabetical_mentions"] = std::move(links);
        locate(w, pages);
        if (!w.start.first) {
            w.row["blockers"].push_back("no_unique_title");
            continue;
        }
        const auto &b = pages.at(w.start.first).at(w.start.second);
        w.row["start"] = {{"page", w.start.first},
                          {"block_id", b.at("block_id")},
                          {"type", b.at("type")},
                          {"summary_match", w.starts.contains(w.start.first)}};
        for (const auto &reason : w.row.at("v1_blockers")) {
            if (reason != "no_unique_title") {
                w.row["blockers"].push_back(reason);
            }
        }
    }
    Terms texts;
    for (auto &w : works) {
        if (!w.start.first) {
            continue;
        }
        // Only extend over a verified adjacent page with a visible stop.
        if (w.continuation) {
            const int next = w.last + 1;
            if (!pages.contains(next)) {
                try {
                    pages.emplace(next, work_blocks(input.read(next), true));
                } catch (const std::invalid_argument &) {
                    w.row["blockers"].push_back("invalid_continuation");
                }
            }
            if (pages.contains(next)) {
                const auto &blocks = pages.at(next);
                std::size_t end = blocks.size();
                for (const auto &other : works) {
                    if (other.start.first == next) {
                        end = std::min(end, other.start.second);
                    }
                }
                bool seen_body = false;
                for (std::size_t i = 0; i < end; ++i) {
                    auto text = blocks.at(i).at("text").get<S>();
                    if (seen_body && (text.contains("PRÆFATIO.") ||
                                      text.contains("ADMONITIO") ||
                                      text.contains("PRÆVIA DISSERTATIO"))) {
                        end = i;
                        break;
                    }
                    if (body(blocks.at(i))) {
                        seen_body = true;
                    }
                }
                if (seen_body && end < blocks.size()) {
                    w.last = next;
                    w.stop = {next, end};
                    w.row["continuation_until"] = blocks.at(end).at("block_id");
                } else if (seen_body && w.body_only && w.original.is_null() &&
                           std::ranges::any_of(works, [&](const Work &other) {
                               return other.first == next + 1 &&
                                      other.start.first != 0;
                           })) {
                    w.last = next;
                    w.stop = {next + 1, 0};
                    w.row["continuation_until"] = "page_end";
                }
            }
        }
        for (const auto &other : works) {
            if (&w == &other || !other.start.first) {
                continue;
            }
            if (other.start == w.start) {
                w.row["blockers"].push_back("shared_start");
            }
            if (w.start < other.start && other.start < w.stop) {
                w.stop = other.start;
                w.row["until_work"] = other.row.at("work_key");
            }
        }
        // An editorial heading inside the final page can precede the
        // next catalogued work (or be part of its front matter).
        if (pages.contains(w.last)) {
            const auto &last = pages.at(w.last);
            for (std::size_t i = 0; i < last.size(); ++i) {
                const Pos pos{w.last, i};
                if (pos <= w.start || pos >= w.stop) {
                    continue;
                }
                const auto &text = last.at(i).at("text").get_ref<const S &>();
                static const std::regex editorial(
                    R"(^\s*(?:[0-9, -]+ )?(?:APPENDIX\.|MONITUM EDITORIS\.|IN SEQUENTEM LIBRUM ADMONITIO\.))");
                if (!(i == 0 && last.at(i).at("type") == "cabecalho") &&
                    std::regex_search(text, editorial)) {
                    w.stop = pos;
                    w.row["editorial_stop"] = last.at(i).at("block_id");
                    break;
                }
            }
        }
        auto manifest = build(w, pages, volume);
        if (manifest.at("spans").empty()) {
            w.row["blockers"].push_back("empty_selection");
            continue;
        }
        auto blocks =
            delimit_work(manifest, [&](int n) { return input.read(n); });
        for (const auto &b : blocks) {
            texts.push_back(b.dump() + ",");
        }
        w.row["manifest"] = std::move(manifest);
    }
    auto tokens = count_kg_tokens(texts);
    std::size_t offset = 0, located = 0, candidates = 0, linked = 0,
                mentions = 0, confirmed = 0, planned = 0;
    J rows = J::array();
    for (auto &w : works) {
        auto &row = w.row;
        linked += row.contains("index_link");
        mentions += row.contains("alphabetical_mentions") &&
                    !row.at("alphabetical_mentions").empty();
        confirmed += row.contains("start") &&
                     row.at("start").at("summary_match") == true;
        if (!row.at("manifest").is_null()) {
            ++located;
            auto &spans = row.at("manifest").at("spans");
            auto schedule =
                plan(spans, std::span(tokens).subspan(offset, spans.size()),
                     context - output - overhead);
            offset += spans.size();
            for (const auto &call : schedule.at("calls")) {
                if (call.at("fits") == false) {
                    row["blockers"].push_back("oversized_span");
                    break;
                }
            }
            row["plan"] = std::move(schedule);
            if (row.at("blockers").empty()) {
                row["status"] = "candidate";
                ++candidates;
                planned += row.at("plan").at("calls").size();
            } else {
                row["draft_manifest"] = std::move(row.at("manifest"));
                row["manifest"] = nullptr;
            }
        }
        rows.push_back(std::move(row));
    }
    return {{"schema_version", "kg-boundaries-v2"},
            {"volume", volume},
            {"mode", "dry_run"},
            {"run", run},
            {"budget",
             {{"context", context},
              {"max_tokens", output},
              {"overhead", overhead},
              {"encoding", "o200k_base"},
              {"available", context - output - overhead}}},
            {"totals",
             {{"works", rows.size()},
              {"located", located},
              {"index_links", linked},
              {"with_alphabetical_mentions", mentions},
              {"summary_start_matches", confirmed},
              {"candidate_calls", planned},
              {"candidates", candidates},
              {"blocked", rows.size() - candidates}}},
            {"works", std::move(rows)}};
}
} // namespace pdfocr::ocr::kg
