export module pdfocr.ocr.rtl_analysis;
import std;
import openai;
import sqlite3;
import pdfocr.ocr.cache_digest;
import pdfocr.ocr.editorial;
import pdfocr.ocr.reclassify;
import pdfocr.ocr.retry_benchmark;
import pdfocr.ocr.rtl;
import icu_uc;

namespace pdfocr::ocr::rtl {
using Json = openai::Json;
using Path = std::filesystem::path;
namespace {
using Seq = std::u32string;
using Counts = std::map<std::pair<char32_t, char32_t>, int>;
struct Work {
    std::string key, volume;
    int start, end;
};
int number(std::string path) {
    auto stem = Path(path).stem().string();
    auto part = stem.substr(stem.rfind('-') + 1);
    int p = 0;
    auto r = std::from_chars(part.data(), part.data() + part.size(), p);
    if (r.ec != std::errc{} || r.ptr != part.data() + part.size()) {
        return 0;
    }
    return p;
}
std::vector<Work> load_works(const Path &path) {
    auto db = sqlite3_open_v2(path.string(), SQLITE_OPEN_READONLY);
    auto q = sqlite3_prepare_v2(db, "select work_key,volume_id,start_file,end_file from works where "
                                    "start_file is not null and end_file is not null");
    std::vector<Work> works;
    for (;;) {
        int rc = sqlite3_step(q);
        if (rc == SQLITE_DONE) {
            return works;
        }
        if (rc != SQLITE_ROW) {
            throw sqlite3_error(rc, db.get());
        }
        auto col = [&](int i) { return std::string(sqlite3_column_string_view(q, i)); };
        int start = number(col(2)), end = number(col(3));
        if (start > 0 && end >= start) {
            works.push_back({col(0), col(1), start, end});
        }
    }
}
struct Entry {
    std::string id, image, work, script, raw, reference;
    Seq crop, ref;
    int block;
};
std::ofstream report(const Path &dir, std::string name, std::string header) {
    std::ofstream f(dir / (name + ".tsv"));
    f.exceptions(std::ios::failbit | std::ios::badbit);
    f << header << '\n';
    return f;
}

bool feasible(const Seq &x, const Seq &y) {
    return !x.empty() && !y.empty() && y.size() <= 8000000 / x.size();
}

void control(std::ostream &out, const Entry &e, std::string name, std::string other, const Seq &x,
             const Seq &y) {
    if (!feasible(x, y)) {
        return;
    }
    auto s = bench::align(x, y);
    out << e.id << '\t' << name << '\t' << other << '\t' << x.size() << '\t' << y.size() << '\t'
        << bench::overlap(x, y, 2) << '\t' << bench::overlap(x, y, 3) << '\t' << s.local << '\t' << s.lcs
        << '\t' << fit(x, y).score << '\n';
}

std::string code(char32_t c) {
    return std::format("U+{:04X}", unsigned(c));
}
} // namespace

export Json analyze(const std::vector<Json> &groups, const Path &dir, const Path &index,
                    const Path &versions) {
    auto works = load_works(index);
    auto db = sqlite3_open_v2(versions.string(), SQLITE_OPEN_READONLY);
    sqlite3_busy_timeout(db, 5000);
    std::vector<Entry> rows;
    std::map<std::string, std::vector<std::pair<int, Seq>>> neighbors;
    std::map<std::string, std::string> work_by_image;
    int skipped = 0;
    for (auto &g : groups) {
        Entry e;
        e.id = g.at("id").get<std::string>();
        e.image = g.at("image").get<std::string>();
        e.raw = g.at("candidate").at("text").get<std::string>();
        e.reference = g.at("versions").at(0).at("text").get<std::string>();
        e.script = g.at("expected_script").get<std::string>();
        e.block = g.at("reference_block").get<int>();
        e.crop = compact(e.raw);
        e.ref = compact(e.reference);
        if (!feasible(e.crop, e.ref)) {
            ++skipped;
            continue;
        }
        if (!neighbors.contains(e.image)) {
            auto volume = Path(e.image).parent_path().parent_path().filename().string();
            int page = number(e.image);
            for (auto &w : works) {
                if (volume == w.volume && page > w.start && page < w.end) {
                    if (!e.work.empty()) {
                        e.work.clear();
                        break;
                    }
                    e.work = w.key;
                }
            }
            work_by_image[e.image] = e.work;
            auto &blocks = neighbors[e.image];
            auto q = sqlite3_prepare_v2(db, "select text_content,image_hash from ocr_results where id=?1");
            int rc = sqlite3_bind_int(q, 1, g.at("reference").at("result_id").get<int>());
            if (rc != SQLITE_OK) {
                throw sqlite3_error(rc, db.get());
            }
            if (sqlite3_step(q) != SQLITE_ROW) {
                throw std::runtime_error("Referência ausente " + e.id);
            }
            std::string xml(sqlite3_column_string_view(q, 0));
            if (Json(sha256_hex(xml)) != g.at("reference").at("text_sha256") ||
                Json(std::string(sqlite3_column_string_view(q, 1))) != g.at("png_sha256")) {
                throw std::runtime_error("Referência divergente " + e.id);
            }
            int i = 0;
            for (auto &b : editorial_sources(xml, true)) {
                ++i;
                auto ev = retry::inspect(b.letters);
                if (ev.dominant() && ev.script == e.script) {
                    blocks.emplace_back(i, compact(b.text));
                }
            }
        }
        e.work = work_by_image.at(e.image);
        rows.push_back(std::move(e));
    }
    if (rows.empty()) {
        throw std::runtime_error("Sem referências utilizáveis");
    }
    auto direction = report(dir, "direction", "id\tmode\ttrigram\tfit\tsmith_waterman");
    auto norm = report(dir, "normalization", "id\tmode\tletters_or_codepoints\ttrigram\tfit");
    auto controls = report(dir, "negative-controls",
                           "id\tcontrol\ttarget\tcrop_size\tref_size\tbigram\ttrigram\tlocal\tlcs\tfit");
    auto intervals =
        report(dir, "alignment", "id\twork\tblock\tstart\tend\tglobal\tfit\tneighbor\tneighbor_fit");
    auto counts = report(dir, "character-confusions", "ocr\treference\tall\tstrong");
    auto chars = report(dir, "characters", "codepoint\tscript\tocr\treference");
    std::map<char32_t, std::array<int, 2>> histogram;
    Counts all, strong;
    int reliable = 0;
    std::vector<size_t> sorted(rows.size());
    std::iota(sorted.begin(), sorted.end(), 0);
    std::stable_sort(sorted.begin(), sorted.end(),
                     [&](size_t a, size_t b) { return rows[a].ref.size() < rows[b].ref.size(); });
    for (auto &e : rows) {
        auto &x = e.crop, &y = e.ref;
        auto f = fit(x, y, true);
        bool good = f.score >= .8 && x.size() >= 40;
        reliable += good;
        for (auto pair : f.substitutions) {
            ++all[pair];
            if (good) {
                ++strong[pair];
            }
        }
        auto a = normalizations(e.raw), b = normalizations(e.reference);
        for (auto c : a[0]) {
            ++histogram[c][0];
        }
        for (auto c : b[0]) {
            ++histogram[c][1];
        }
        for (size_t i = 0; i < a.size(); ++i) {
            if (!feasible(a[i], b[i])) {
                continue;
            }
            norm << e.id << "\tN" << i << '\t' << a[i].size() << '\t' << bench::overlap(a[i], b[i], 3) << '\t'
                 << fit(a[i], b[i]).score << '\n';
        }
        for (auto &[name, seq] : directions(e.raw)) {
            if (!feasible(seq, y)) {
                continue;
            }
            direction << e.id << '\t' << name << '\t' << bench::overlap(seq, y, 3) << '\t'
                      << fit(seq, y).score << '\t' << bench::align(seq, y).local << '\n';
        }
        int neighbor = 0;
        double best = -1;
        for (auto &[index, seq] : neighbors.at(e.image)) {
            if (index == e.block || seq == y || !feasible(x, seq)) {
                continue;
            }
            auto score = fit(x, seq).score;
            if (score > best) {
                best = score;
                neighbor = index;
            }
            control(controls, e, "page", std::to_string(index), x, seq);
        }
        intervals << e.id << '\t' << e.work << '\t' << e.block << '\t' << f.start << '\t' << f.end << '\t'
                  << bench::align(x, y).edit << '\t' << f.score << '\t' << neighbor << '\t' << best << '\n';
        control(controls, e, "paired", e.id, x, y);
        std::mt19937 rng(std::stoul(sha256_hex(e.id).substr(0, 8), nullptr, 16));
        auto parts = words(e.raw);
        std::shuffle(parts.begin(), parts.end(), rng);
        auto shuffled = compact(join(parts));
        if (shuffled != x) {
            control(controls, e, "words", "-", shuffled, y);
        }
        shuffled = x;
        std::shuffle(shuffled.begin(), shuffled.end(), rng);
        if (shuffled != x) {
            control(controls, e, "letters", "-", shuffled, y);
        }
        if (e.work.empty()) {
            continue;
        }
        // Select without looking at the similarity, within 10% of reference length.
        auto lo = std::ranges::lower_bound(sorted, (9 * y.size() + 9) / 10, {},
                                           [&](size_t i) { return rows[i].ref.size(); });
        auto hi = std::ranges::upper_bound(sorted, 11 * y.size() / 10, {},
                                           [&](size_t i) { return rows[i].ref.size(); });
        bool same = false, different = false;
        auto size = hi - lo;
        auto offset = rng() % size;
        for (int j = 0; j < size && (!same || !different); ++j) {
            auto &other = rows[lo[(offset + j) % size]];
            if (other.work.empty() || other.image == e.image || other.script != e.script || other.ref == y ||
                !feasible(x, other.ref)) {
                continue;
            }
            auto &done = other.work == e.work ? same : different;
            if (!done) {
                control(controls, e, other.work == e.work ? "same_work" : "other_work", other.id, x,
                        other.ref);
                done = true;
            }
        }
    }
    for (auto &[pair, n] : all) {
        counts << code(pair.first) << '\t' << code(pair.second) << '\t' << n << '\t' << strong[pair] << '\n';
    }
    for (auto &[c, n] : histogram) {
        UErrorCode status = U_ZERO_ERROR;
        auto script = uscript_getScript(c, &status);
        chars << code(c) << '\t' << (status > U_ZERO_ERROR ? "unknown" : uscript_getName(script)) << '\t'
              << n[0] << '\t' << n[1] << '\n';
    }
    direction.close();
    norm.close();
    controls.close();
    intervals.close();
    counts.close();
    chars.close();
    return {{"measured", rows.size()}, {"empty_or_oversize", skipped}, {"strong_pairs", reliable}};
}
} // namespace pdfocr::ocr::rtl
