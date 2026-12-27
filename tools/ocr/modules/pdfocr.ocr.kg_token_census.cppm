export module pdfocr.ocr.kg_token_census;
import std;
import sqlite3;
import nlohmann_json;
import pdfocr.ocr.cache_digest;
import pdfocr.ocr.kg_spans;
import pdfocr.ocr.kg_summaries;
import pdfocr.ocr.kg_volume;

namespace pdfocr::ocr::kg {
export struct CensusOptions {
    std::string corpus = "teste", database, volume,
                index = "data/patristic_indices.db", boundaries;
    bool all = false;
};
namespace census {
using J = nlohmann::json;
using S = std::string;
using N = std::size_t;
namespace fs = std::filesystem;
const J profile = {
    {"basis", "kg-ocr-model-text-1"},
    {"revision", 1},
    {"tokenizer", "tiktokencxx"},
    {"version", "0.1.0"},
    {"encoding", "o200k_base"},
    {"mode", "encode_ordinary"},
    {"vocabulary_sha256",
     "446a9538cb6c348e3516120d7c08b09f57c36495e2acfffe59a5bf8b0cfb1a2d"}};
const std::regex volume_id(R"(^P[GLO][0-9]+([.-][0-9]+)*$)");
const std::regex filename(R"(^.*-([0-9]+)\.txt$)");

S read(const fs::path &path) {
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        throw std::runtime_error("Falha ao abrir " + path.string());
    }
    file.exceptions(std::ios::badbit);
    std::ostringstream data;
    data << file.rdbuf();
    if (file.bad() || data.bad()) {
        throw std::runtime_error("Falha na leitura " + path.string());
    }
    return data.str();
}

struct Store {
    sqlite3_db_ptr db;
    void check(int rc) {
        if (rc != SQLITE_OK) {
            throw sqlite3_error(rc, db.get());
        }
    }
    auto query(std::string_view sql, std::initializer_list<S> args = {}) {
        auto stmt = sqlite3_prepare_v2(db, sql);
        int i = 0;
        for (auto &arg : args) {
            check(sqlite3_bind_text(stmt, ++i, arg));
        }
        return stmt;
    }
    bool step(const sqlite3_stmt_ptr &stmt) {
        int rc = sqlite3_step(stmt);
        if (rc != SQLITE_DONE && rc != SQLITE_ROW) {
            check(rc);
        }
        return rc == SQLITE_ROW;
    }
    void write(std::string_view sql, std::initializer_list<S> args) {
        step(query(sql, args));
    }
    explicit Store(const CensusOptions &o)
        : db(sqlite3_open_v2(o.database,
                             SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE)) {
        check(sqlite3_busy_timeout(db, 5000));
        sqlite3_transaction tx(db.get(), sqlite3_transaction_mode::immediate);
        if (step(query("SELECT 1 FROM sqlite_master WHERE type='table' AND "
                       "name NOT LIKE 'sqlite_%' AND name NOT IN "
                       "('census_meta','census_pages','census_works','census_"
                       "volumes') LIMIT 1"))) {
            throw std::invalid_argument("Use um banco dedicado ao censo");
        }
        check(sqlite3_exec(db, R"sql(
CREATE TABLE IF NOT EXISTS census_meta(id INTEGER PRIMARY KEY CHECK(id=1),root TEXT,profile TEXT);
CREATE TABLE IF NOT EXISTS census_pages(
 volume TEXT,file TEXT,page INTEGER,sha256 TEXT,status TEXT,tokens INTEGER,blocks TEXT,error TEXT,
 PRIMARY KEY(volume,file)) WITHOUT ROWID;
CREATE VIEW IF NOT EXISTS census_blocks AS
 SELECT p.volume,p.file,p.page,b.value->>'block_id' block_id,b.value->>'type' type,
 b.value->>'script' script,coalesce(b.value->>'idioma',b.value->>'lang') language,
 b.value->>'block_sha256' sha256,b.value->>'end_byte' bytes,b.value->>'tokens' tokens
 FROM census_pages p,json_each(p.blocks) b;
CREATE TABLE IF NOT EXISTS census_works(
 volume TEXT,work_key TEXT,basis TEXT,tokens INTEGER,detail TEXT,PRIMARY KEY(volume,work_key)) WITHOUT ROWID;
CREATE TABLE IF NOT EXISTS census_volumes(volume TEXT PRIMARY KEY,updated_at TEXT,report TEXT);
)sql"));
        auto root = fs::canonical(o.corpus).string();
        write("INSERT OR IGNORE INTO census_meta VALUES(1,?,?)",
              {root, profile.dump()});
        if (!step(query("SELECT 1 FROM census_meta WHERE root=? AND profile=?",
                        {root, profile.dump()}))) {
            throw std::invalid_argument(
                "Corpus ou perfil incompatível com este censo");
        }
        tx.commit();
    }
};

struct Piece {
    N tokens;
    S section;
};
// Fixed ceilings are greedy. The elastic plan minimizes squared deviation
// from 8k and discourages splitting a section for a small gain in balance.
J simulation(const std::vector<Piece> &parts) {
    J out = J::object();
    for (N cap : {8000, 10000, 12000}) {
        N calls = 0, used = 0, oversized = 0;
        for (const auto &p : parts) {
            if (p.tokens > cap) {
                oversized++;
                used = 0;
                continue;
            }
            if (!used || used + p.tokens > cap) {
                ++calls;
                used = 0;
            }
            used += p.tokens;
        }
        out[std::to_string(cap)] = {{"calls", calls}, {"oversized", oversized}};
    }
    J cuts = J::array();
    N begin = 0;
    while (begin < parts.size()) {
        if (parts[begin].tokens > 12000) {
            ++begin;
            continue;
        }
        N end = begin, remaining = 0;
        while (end < parts.size() && parts[end].tokens <= 12000) {
            remaining += parts[end].tokens;
            ++end;
        }
        if (remaining <= 12000) {
            cuts.push_back({{"first", begin},
                            {"end_exclusive", end},
                            {"tokens", remaining}});
            begin = end;
            continue;
        }
        std::vector<double> cost(end - begin + 1,
                                 std::numeric_limits<double>::infinity());
        std::vector<N> next(cost.size());
        cost.back() = 0;
        for (N i = end; i > begin;) {
            --i;
            N used = 0;
            for (N k = i; k < end; ++k) {
                used += parts[k].tokens;
                if (used > 12000) {
                    break;
                }
                const bool split = k + 1 < end && !parts[k].section.empty() &&
                                   parts[k].section == parts[k + 1].section;
                double deviation = double(used) - 8000;
                double score = cost[k + 1 - begin] + deviation * deviation +
                               (split ? 16000000 : 0) +
                               (used < 4000 ? 16000000 : 0);
                if (score < cost[i - begin]) {
                    cost[i - begin] = score;
                    next[i - begin] = k + 1;
                }
            }
        }
        for (N i = begin; i < end;) {
            N stop = next[i - begin], tokens = 0;
            for (N k = i; k < stop; ++k) {
                tokens += parts[k].tokens;
            }
            cuts.push_back(
                {{"first", i}, {"end_exclusive", stop}, {"tokens", tokens}});
            i = stop;
        }
        begin = end;
    }
    out["elastic"] = {{"calls", cuts.size()},
                      {"oversized", out.at("12000").at("oversized")},
                      {"cuts", cuts}};
    return out;
}

J measure(const S &xml) {
    bool recovered = false;
    J blocks;
    try {
        blocks = work_blocks(xml, true, &recovered, true);
    } catch (const std::invalid_argument &e) {
        return J{{"status", "invalid"},
                 {"error", e.what()},
                 {"tokens", nullptr},
                 {"blocks", J::array()}};
    }
    std::vector<S> texts;
    S joined;
    for (auto &b : blocks) {
        texts.push_back(std::move(b.at("text").get_ref<S &>()));
        b.erase("text");
        b.erase("start_byte");
        if (!joined.empty()) {
            joined += "\n\n";
        }
        joined += texts.back();
    }
    texts.push_back(std::move(joined));
    auto counts = count_kg_tokens(texts);
    for (N i = 0; i < blocks.size(); ++i) {
        blocks.at(i)["tokens"] = counts.at(i);
    }
    return J{{"status", blocks.empty() ? "empty"
                        : recovered    ? "html_verified"
                                       : "ok"},
             {"tokens", counts.back()},
             {"blocks", std::move(blocks)}};
}
struct WorkTotals {
    N works = 0, measured = 0, tokens = 0;
    std::map<S, N> calls, oversized;
    void add(const J &detail) {
        ++works;
        if (!detail.contains("tokens")) {
            return;
        }
        ++measured;
        tokens += detail.at("tokens").get<N>();
        for (S key : {"8000", "10000", "12000", "elastic"}) {
            const auto &plan = detail.at("simulation").at(key);
            calls[key] += plan.at("calls").get<N>();
            oversized[key] += plan.at("oversized").get<N>();
        }
    }
};
struct Totals {
    N files = 0, cached = 0, invalid = 0, empty = 0, recovered = 0, tokens = 0,
      block_tokens = 0, blocks = 0, ambiguous = 0;
    std::vector<N> sizes;
    std::map<S, N> scripts, languages, calls, oversized;
    std::map<S, WorkTotals> works_by_basis;
    void add(const J &p, bool hit) {
        ++files;
        cached += hit;
        if (p.at("status") == "invalid") {
            ++invalid;
            return;
        }
        recovered += p.at("status") == "html_verified";
        empty += p.at("status") == "empty";
        N n = p.at("tokens").get<N>();
        tokens += n;
        sizes.push_back(n);
        for (const auto &b : p.at("blocks")) {
            N t = b.at("tokens").get<N>();
            ++blocks;
            block_tokens += t;
            scripts[b.value("script", "unknown")] += t;
            languages[b.value("idioma", b.value("lang", "unknown"))] += t;
        }
    }
    void plan(const J &sim) {
        for (S k : {"8000", "10000", "12000", "elastic"}) {
            calls[k] += sim.at(k).at("calls").get<N>();
            oversized[k] += sim.at(k).at("oversized").get<N>();
        }
    }
    J report() {
        J bibliography = J::object();
        for (const auto &[basis, w] : works_by_basis) {
            bibliography[basis] = {{"works", w.works},
                                   {"measured", w.measured},
                                   {"tokens", w.tokens},
                                   {"calls", w.calls},
                                   {"oversized", w.oversized}};
        }
        std::ranges::sort(sizes);
        J stats = nullptr;
        if (!sizes.empty()) {
            stats = {{"mean", double(tokens) / sizes.size()},
                     {"p50", sizes[(sizes.size() - 1) / 2]},
                     {"p95", sizes[(95 * sizes.size() - 1) / 100]},
                     {"max", sizes.back()}};
        }
        return J{{"files", files},
                 {"works_by_basis", bibliography},
                 {"cached", cached},
                 {"invalid", invalid},
                 {"empty", empty},
                 {"html_verified", recovered},
                 {"ambiguous_files", ambiguous},
                 {"page_tokens", tokens},
                 {"page_stats", stats},
                 {"blocks", blocks},
                 {"block_tokens", block_tokens},
                 {"by_script", scripts},
                 {"by_language", languages},
                 {"physical_calls", calls},
                 {"oversized_blocks", oversized}};
    }
};
struct Page {
    S file, hash;
    J data;
};
using Pages = std::map<N, Page>;
void works(Store &store, const CensusOptions &o, const S &volume,
           const Pages &pages, const J &catalog,
           std::initializer_list<Totals *> totals) {
    J manifests = J::object();
    if (!o.boundaries.empty()) {
        fs::path path = o.boundaries;
        const bool directory = fs::is_directory(path);
        if (directory) {
            path /= volume + ".json";
        }
        if (!directory || fs::exists(path)) {
            auto report = J::parse(read(path));
            if (report.at("schema_version") != "kg-boundaries-v2" ||
                report.at("volume") != volume) {
                throw std::invalid_argument("Relatório v2 incompatível com " +
                                            volume);
            }
            for (auto &row : report.at("works")) {
                if (row.at("status") == "candidate" &&
                    row.at("blockers").empty()) {
                    const auto key = row.at("work_key").get<S>();
                    auto &m = row.at("manifest");
                    if (m.at("work_key") != key || m.at("volume") != volume ||
                        manifests.contains(key)) {
                        throw std::invalid_argument(
                            "Manifesto inconsistente em " + volume);
                    }
                    manifests[key] = std::move(m);
                }
            }
        }
    }
    std::map<S, N> numbers;
    for (auto &[n, p] : pages) {
        numbers.emplace(p.file, n);
    }
    auto locate = [&](const J &path) -> N {
        if (!path.is_string()) {
            return 0;
        }
        auto f = fs::path(path.get<S>()).filename().string();
        return numbers.contains(f) ? numbers.at(f) : 0;
    };
    std::set<N> starts;
    for (const auto &w : catalog) {
        starts.insert(locate(w.at("start_file")));
    }
    store.write("DELETE FROM census_works WHERE volume=?", {volume});
    for (const auto &w : catalog) {
        auto key = w.at("work_key").get<S>();
        J detail = {{"title", w.at("title")}, {"author", w.at("author")}};
        S basis = "unlocated";
        std::vector<Piece> pieces;
        N total = 0;
        if (manifests.contains(key)) {
            auto &m = manifests.at(key);
            auto blocks = delimit_work(m, [&](N n) {
                auto &p = pages.at(n);
                auto xml = read(fs::path(o.corpus) / volume / "text" / p.file);
                if (sha256_hex(xml) != p.hash) {
                    throw std::runtime_error("Página alterada durante o censo");
                }
                return xml;
            });
            std::vector<S> texts;
            for (auto &b : blocks) {
                texts.push_back(b.at("text").get<S>());
            }
            auto counts = count_kg_tokens(texts);
            texts.clear();
            for (N i = 0; i < counts.size(); ++i) {
                total += counts[i];
                pieces.push_back(
                    {counts[i], blocks.at(i).at("section").get<S>()});
                texts.push_back(blocks.at(i).dump() + ",");
            }
            const auto serialized = count_kg_tokens(texts);
            detail["serialized_block_tokens"] =
                std::accumulate(serialized.begin(), serialized.end(), N{});
            detail["span_tokens"] = counts;
            detail["manifest_sha256"] = sha256_hex(m.dump());
            detail["spans"] = m.at("spans");
            basis = "candidate_spans";
            manifests.erase(key);
        } else if (N first = locate(w.at("start_file"))) {
            auto last = locate(w.at("end_file"));
            basis = "explicit_pages";
            if (last < first && w.at("end_file").is_string() &&
                w.at("end_file") != "") {
                basis = "incomplete";
            } else if (last < first) {
                auto next = starts.upper_bound(first);
                last = next == starts.end() ? pages.rbegin()->first : *next - 1;
                basis = next == starts.end() ? "volume_end" : "next_start";
            }
            detail["first"] = first;
            detail["last"] = last;
            N expected = first;
            for (auto it = pages.lower_bound(first);
                 it != pages.end() && it->first <= last; ++it) {
                const auto &p = it->second.data;
                if (it->first != expected || p.at("tokens").is_null()) {
                    break;
                }
                ++expected;
                total += p.at("tokens").get<N>();
                for (auto &b : p.at("blocks")) {
                    pieces.push_back({b.at("tokens").get<N>(), {}});
                }
            }
            if (expected <= last) {
                basis = "incomplete";
            }
        }
        if (basis != "incomplete" && basis != "unlocated") {
            detail["tokens"] = total;
            detail["simulation"] = simulation(pieces);
        }
        for (auto *stats : totals) {
            stats->works_by_basis[basis].add(detail);
        }
        store.write("INSERT INTO census_works SELECT ?,?,?,j->>'tokens',j FROM "
                    "(SELECT ? AS j)",
                    {volume, key, basis, detail.dump()});
    }
    if (!manifests.empty()) {
        throw std::invalid_argument("Candidato ausente no índice");
    }
}

J scan(Store &store, const CensusOptions &o, const S &volume, Totals &all,
       Totals &collection) {
    auto dir = fs::path(o.corpus) / volume / "text";
    std::map<S, N> files;
    std::map<N, N> multiplicity;
    for (const auto &entry : fs::directory_iterator(dir)) {
        if (!entry.is_regular_file() || entry.path().extension() != ".txt") {
            continue;
        }
        auto file = entry.path().filename().string();
        std::smatch m;
        N number = 0;
        if (std::regex_match(file, m, filename)) {
            auto digits = m[1].str();
            if (std::from_chars(digits.data(), digits.data() + digits.size(),
                                number)
                        .ec != std::errc{} ||
                number > std::numeric_limits<int>::max()) {
                number = 0;
            }
        }
        files.emplace(file, number);
        ++multiplicity[number];
    }
    J catalog = J::array();
    if (!o.index.empty()) {
        summaries::Reader index(o.index);
        catalog = index.rows(
            "SELECT "
            "json_object('work_key',work_key,'title',title_raw,'author',author_"
            "raw,'start_file',start_file,'end_file',end_file) FROM works WHERE "
            "volume_id=? ORDER BY work_order,work_key",
            {volume});
    }
    sqlite3_transaction tx(store.db.get(), sqlite3_transaction_mode::immediate);
    std::map<S, S> previous;
    {
        auto stmt = store.query(
            "SELECT file,sha256 FROM census_pages WHERE volume=?", {volume});
        while (store.step(stmt)) {
            previous.emplace(sqlite3_column_string(stmt.get(), 0),
                             sqlite3_column_string(stmt.get(), 1));
        }
    }
    Pages pages;
    Totals totals;
    for (const auto &[file, n] : files) {
        auto xml = read(dir / file);
        auto hash = sha256_hex(xml);
        const bool hit = previous.contains(file) && previous.at(file) == hash;
        J data;
        if (hit) {
            auto stmt = store.query(
                "SELECT "
                "json_object('status',status,'tokens',tokens,'blocks',json("
                "blocks)) FROM census_pages WHERE volume=? AND file=?",
                {volume, file});
            if (!store.step(stmt)) {
                throw std::runtime_error("Cache incompleto");
            }
            data = J::parse(sqlite3_column_string(stmt.get(), 0));
        } else {
            data = measure(xml);
            store.write(R"sql(INSERT OR REPLACE INTO census_pages
                SELECT ?,?,NULLIF(CAST(? AS INTEGER),0),?,j->>'status',j->>'tokens',j->'blocks',j->>'error' FROM (SELECT ? AS j))sql",
                        {volume, file, std::to_string(n), hash, data.dump()});
        }
        previous.erase(file);
        for (auto *stats : {&totals, &all, &collection}) {
            stats->add(data, hit);
            if (!n || multiplicity.at(n) > 1) {
                ++stats->ambiguous;
            }
        }
        if (n && multiplicity.at(n) == 1) {
            pages.emplace(n, Page{file, hash, std::move(data)});
        }
    }
    for (auto &[file, hash] : previous) {
        store.write("DELETE FROM census_pages WHERE volume=? AND file=?",
                    {volume, file});
    }
    std::vector<Piece> parts;
    auto flush = [&] {
        auto plan = simulation(parts);
        for (auto *stats : {&totals, &all, &collection}) {
            stats->plan(plan);
        }
        parts.clear();
    };
    N last = 0, gaps = 0;
    for (const auto &[n, p] : pages) {
        if (last && n != last + 1) {
            gaps += n - last - 1;
            flush();
        }
        last = n;
        if (p.data.at("status") == "invalid") {
            flush();
            continue;
        }
        for (auto &block : p.data.at("blocks")) {
            parts.push_back({block.at("tokens").get<N>(), {}});
        }
    }
    flush();
    works(store, o, volume, pages, catalog, {&totals, &all, &collection});
    auto report = totals.report();
    report["volume"] = volume;
    report["internal_gaps"] = gaps;
    report["removed"] = previous.size();
    store.write(
        "INSERT OR REPLACE INTO census_volumes VALUES(?,CURRENT_TIMESTAMP,?)",
        {volume, report.dump()});
    tx.commit();
    return report;
}
} // namespace census
export nlohmann::json token_census(const CensusOptions &o) {
    using namespace census;
    const bool single = !o.volume.empty();
    if (o.database.empty() || o.all == single ||
        (!o.all && !std::regex_match(o.volume, volume_id)) ||
        (!o.boundaries.empty() &&
         (o.index.empty() || (o.all && !fs::is_directory(o.boundaries))))) {
        throw std::invalid_argument(
            "Informe --db e exatamente um de --volume ou --all. Para --all, "
            "--boundaries requer diretório.");
    }
    std::set<S> volumes;
    J missing = J::array();
    if (o.all) {
        for (const auto &entry : fs::directory_iterator(o.corpus)) {
            auto name = entry.path().filename().string();
            if (!entry.is_directory() || !std::regex_match(name, volume_id)) {
                continue;
            }
            if (fs::is_directory(entry.path() / "text")) {
                volumes.insert(name);
            } else {
                missing.push_back(name);
            }
        }
    } else {
        volumes.insert(o.volume);
    }
    if (volumes.empty()) {
        throw std::invalid_argument("Nenhum volume OCR");
    }
    Store store(o);
    Totals all;
    std::map<S, Totals> collections;
    J rows = J::array(), by = J::object();
    for (const auto &volume : volumes) {
        std::println(stderr, "kg-token-census [{}/{}] {}", rows.size() + 1,
                     volumes.size(), volume);
        rows.push_back(
            scan(store, o, volume, all, collections[volume.substr(0, 2)]));
    }
    for (auto &[name, stats] : collections) {
        by[name] = stats.report();
    }
    return J{{"schema_version", "kg-token-census-v1"},
             {"profile", profile},
             {"totals", all.report()},
             {"by_collection", by},
             {"volumes", std::move(rows)},
             {"without_text_directory", missing}};
}
} // namespace pdfocr::ocr::kg
