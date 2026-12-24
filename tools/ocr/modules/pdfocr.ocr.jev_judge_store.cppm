export module pdfocr.ocr.jev_judge_store;
import std;
import cpprequests;
import sqlite3;
import pdfocr.ocr.cache_digest;
import pdfocr.ocr.jev;
import pdfocr.ocr.jev_judge;
namespace pdfocr::ocr::judge {
using J = nlohmann::json;
using Str = std::string;
export struct TrainingManifest {
    std::vector<std::int64_t> ids;
    std::unordered_map<std::int64_t, J> items;
    void read(std::istream &in, const Str &volume) {
        Str line;
        while (std::getline(in, line)) {
            auto item = J::parse(line);
            if (item.at("text_source") != "weighted_consensus" ||
                item.at("consensus_score").get<int>() < 3 ||
                (!volume.empty() && item.at("volume") != volume)) {
                continue;
            }
            auto id = item.at("line_id").get<std::int64_t>();
            if (id <= 0 || !item.at("models").is_array() ||
                !item.at("text").is_string() ||
                !item.at("source_png_sha256").is_string() ||
                !items.emplace(id, std::move(item)).second) {
                throw std::invalid_argument("invalid_training_manifest");
            }
            ids.push_back(id);
        }
        if (in.bad()) {
            throw std::runtime_error("manifest_read_error");
        }
    }
};
export struct Sample {
    std::int64_t id{};
    Str source, digest, reference, origin;
    J candidates = J::object();
    jev::PreparedImage image;
    std::vector<J> tasks;
    std::vector<std::pair<J, J>> previous;
};
export class Database {
    sqlite3_db_ptr db;
    bool has_visual = false, has_cache = false;
    void check(int rc) {
        if (rc != SQLITE_OK) {
            throw sqlite3_error(rc, db.get());
        }
    }

  public:
    auto query(std::string_view sql, std::initializer_list<Str> args = {}) {
        auto stmt = sqlite3_prepare_v2(db, sql);
        int i = 0;
        for (auto &arg : args) {
            check(sqlite3_bind_text(stmt, ++i, arg));
        }
        return stmt;
    }
    bool row(const sqlite3_stmt_ptr &s) {
        int rc = sqlite3_step(s);
        if (rc == SQLITE_DONE) {
            return false;
        }
        if (rc != SQLITE_ROW) {
            check(rc);
        }
        return true;
    }
    static Str field(const sqlite3_stmt_ptr &s, int i) {
        return sqlite3_column_string(s.get(), i);
    }
    bool exists(Str name) {
        return row(query("select 1 from sqlite_master where name=?", {name}));
    }
    Database(const Str &path, bool write)
        : db(sqlite3_open_v2(path, write ? SQLITE_OPEN_READWRITE
                                         : SQLITE_OPEN_READONLY)) {
        check(sqlite3_busy_timeout(db, 120000));
        check(sqlite3_exec(db, "PRAGMA foreign_keys=ON"));
        has_visual =
            exists("jev_evaluations") &&
            row(query("SELECT 1 FROM pragma_table_info('jev_evaluations') "
                      "WHERE name='source_sha256'"));
        has_cache = exists("jev_judge_results");
    }
    void start(Str run, J config) {
        std::ifstream f(std::filesystem::path(__FILE__).parent_path() /
                        "../../../ocr-jev-judge-v1.sql");
        Str sql(std::istreambuf_iterator<char>{f}, {});
        if (sql.empty()) {
            throw std::runtime_error("missing_schema");
        }
        sqlite3_transaction tx(db.get(), sqlite3_transaction_mode::immediate);
        check(sqlite3_exec(db, sql.c_str()));
        row(query("insert into jev_judge_runs(run_id,config) values (?,?)",
                  {run, config.dump()}));
        tx.commit();
        has_cache = true;
    }
    std::optional<J> cached(const Sample &l, const Str &hash) {
        if (!has_cache) {
            return {};
        }
        auto q =
            query("SELECT result FROM jev_judge_results WHERE line_id=? AND "
                  "request_hash=? AND result IS NOT NULL ORDER BY id LIMIT 1",
                  {std::to_string(l.id), hash});
        if (!row(q)) {
            return {};
        }
        auto answer = J::parse(field(q, 0));
        answer["cached"] = true;
        answer.erase("cost");
        answer.erase("usage");
        return answer;
    }
    Str load(Sample &l, const Str &mode, const Str &source, int minimum,
             const J *training = nullptr) {
        auto id = std::to_string(l.id);
        auto q = query(
            "SELECT status,reviewed_text,tesseract_text,qwen_text,line_image "
            "FROM lines WHERE id=?",
            {id});
        if (!row(q)) {
            throw std::runtime_error("line_not_found");
        }
        auto status = field(q, 0);
        if (status == "processing" || status == "rejected" ||
            status == "skipped" || status == "error") {
            return "status";
        }
        auto vet = [](const Str &t) -> Str {
            if (multiline(t)) {
                return "newline";
            }
            if (watermark(t)) {
                return "watermark";
            }
            return {};
        };
        for (int i = 1; i <= 3; ++i) {
            if (auto reason = vet(field(q, i)); !reason.empty()) {
                return reason;
            }
        }
        auto reviewed = clean(field(q, 1));
        bool manual = status == "approved" || status == "corrected";
        if (manual && !reviewed.empty()) {
            l.reference = reviewed;
            l.origin = "reviewed";
        }
        auto v = query(
            "SELECT id,model,provider,text_content,is_current FROM "
            "line_versions WHERE line_id=? ORDER BY updated_at DESC,id DESC",
            {id});
        std::set<Str> models;
        std::map<Str, Str> representatives;
        while (row(v)) {
            auto raw = field(v, 3);
            if (auto reason = vet(raw); !reason.empty()) {
                return reason;
            }
            auto m = field(v, 1);
            if (!sqlite3_column_int(v, 4) || m.empty() ||
                !models.insert(m).second) {
                continue;
            }
            auto t = clean(raw);
            if (t.empty() || t.contains("\ufffd")) {
                continue;
            }
            auto key = comparison_key(t);
            auto &representative =
                representatives.try_emplace(key, t).first->second;
            l.candidates[representative].push_back(
                {{"version_id", sqlite3_column_int64(v, 0)},
                 {"text_sha256", sha256_hex(raw)},
                 {"model", m},
                 {"provider", field(v, 2)}});
        }
        if (training) {
            if (!reviewed.empty()) {
                return "manual_override";
            }
            auto text = training->at("text").get<Str>();
            if (auto reason = vet(text); !reason.empty()) {
                return reason;
            }
            if (clean(text).empty()) {
                return "no_reference";
            }
            l.origin = "weighted_consensus";
            l.candidates = J::object();
            l.candidates[text] = training->at("models");
            if (mode == "benchmark") {
                l.reference = text;
            }
        }
        if (mode == "benchmark") {
            if (source == "consensus" && !manual && reviewed.empty()) {
                for (auto x : l.candidates.items()) {
                    auto count = x.value().size();
                    if (count >= 3 && count * 2 > models.size()) {
                        l.reference = x.key();
                        l.origin = "consensus";
                    }
                }
            }
            if (l.origin != source || l.reference.empty() ||
                l.reference.contains("[?]") || l.reference.contains("\ufffd")) {
                return "no_reference";
            }
            if (split(l.reference).size() < std::size_t(minimum)) {
                return "short";
            }
        } else if (l.candidates.size() < (mode == "choice" ? 2u : 1u)) {
            return "few_candidates";
        }
        auto blob = sqlite3_column_blob_view(q, 4);
        if (!blob || blob->empty() || blob->size() > 16 * 1024 * 1024) {
            return "missing_image";
        }
        Str bytes(reinterpret_cast<const char *>(blob->data()), blob->size());
        l.source = sha256_hex(bytes);
        if (training && training->at("source_png_sha256") != l.source) {
            return "image_changed";
        }
        if (has_visual) {
            auto previous =
                query(R"(SELECT multiple_probability>=0.5 FROM jev_evaluations
WHERE line_id=? AND source_sha256=? AND model=? AND transport_version=? AND preprocessing_version=?
AND questionnaire_version=? AND error_code IS NULL ORDER BY id DESC LIMIT 1)",
                      {id, l.source, Str(jev::model),
                       std::to_string(jev::transport_version),
                       std::to_string(jev::preprocessing_version),
                       std::to_string(jev::questionnaire_version)});
            if (row(previous) && sqlite3_column_int(previous, 0)) {
                return "jev_multiple";
            }
        }
        try {
            l.image = jev::prepare_image(bytes);
            if (!jev::single_row(bytes)) {
                return "physical_rows";
            }
        } catch (const std::runtime_error &) {
            return "invalid_image";
        }
        l.digest = sha256_hex(l.image.bytes);
        return {};
    }
    void save(const Str &run, const Sample &l, const J &task, const J &answer,
              const Str &error) {
        sqlite3_transaction tx(db.get(), sqlite3_transaction_mode::immediate);
        auto id = std::to_string(l.id);
        J meta = {{"candidates", l.candidates},
                  {"reference", l.reference},
                  {"origin", l.origin},
                  {"width", l.image.source_width},
                  {"height", l.image.source_height}};
        row(query(
            "INSERT OR IGNORE INTO jev_judge_candidates VALUES(?,?,?,?,?)",
            {run, id, l.source, l.digest, meta.dump()}));
        row(query("INSERT INTO "
                  "jev_judge_results(run_id,line_id,request_hash,task,result,"
                  "error_code) VALUES(?,?,?,?,NULLIF(?,''),NULLIF(?,''))",
                  {run, id, task.at("hash").get<Str>(), task.dump(),
                   error.empty() ? answer.dump() : Str{}, error}));
        tx.commit();
    }
};
} // namespace pdfocr::ocr::judge
