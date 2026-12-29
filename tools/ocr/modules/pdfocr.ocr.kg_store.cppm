export module pdfocr.ocr.kg_store;
import std;
import sqlite3;
import nlohmann_json;
import pdfocr.ocr.cache_digest;

namespace pdfocr::ocr::kg {
using Json = nlohmann::json;
using Str = std::string;

constexpr auto schema = R"sql(
CREATE TABLE IF NOT EXISTS kg_runs_v1 (
    id INTEGER PRIMARY KEY,
    cache_key TEXT NOT NULL,
    mode TEXT NOT NULL CHECK(mode IN ('execute','replay')),
    request_sha256 TEXT NOT NULL,
    prompt TEXT NOT NULL,
    request TEXT NOT NULL,
    status TEXT NOT NULL,
    started_at TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP,
    finished_at TEXT,
    result TEXT
);
CREATE UNIQUE INDEX IF NOT EXISTS kg_active_v1 ON kg_runs_v1(cache_key)
    WHERE status='running';
CREATE INDEX IF NOT EXISTS kg_history_v1 ON kg_runs_v1(cache_key,id);
CREATE INDEX IF NOT EXISTS kg_page_v1 ON kg_runs_v1(
    json_extract(prompt,'$.volume'),json_extract(prompt,'$.page'));
CREATE TABLE IF NOT EXISTS kg_jobs_v1 (
    id INTEGER PRIMARY KEY,
    batch TEXT NOT NULL,
    cache_key TEXT NOT NULL,
    config TEXT NOT NULL,
    payload TEXT NOT NULL,
    run_id INTEGER REFERENCES kg_runs_v1(id),
    cached INTEGER NOT NULL DEFAULT 0,
    UNIQUE(batch,cache_key)
);
CREATE INDEX IF NOT EXISTS kg_pending_v1 ON kg_jobs_v1(batch,id) WHERE run_id IS NULL;
)sql";

export using JobSink = std::function<void(const Json &, const Json &)>;
export class RunStore {
    sqlite3_db_ptr db;
    void check(int rc) {
        if (rc != SQLITE_OK) {
            throw sqlite3_error(rc, db.get());
        }
    }
    auto query(std::string_view sql, std::initializer_list<Str> args = {}) {
        auto stmt = sqlite3_prepare_v2(db, sql);
        int i = 0;
        for (const auto &arg : args) {
            check(sqlite3_bind_text(stmt, ++i, arg));
        }
        return stmt;
    }
    bool row(const sqlite3_stmt_ptr &stmt) {
        const int rc = sqlite3_step(stmt);
        if (rc != SQLITE_DONE && rc != SQLITE_ROW) {
            check(rc);
        }
        return rc == SQLITE_ROW;
    }
    void update(std::string_view sql, std::initializer_list<Str> args) {
        row(query(sql, args));
        if (sqlite3_changes(db) != 1) {
            throw std::runtime_error(
                "Execução ausente, encerrada ou de outra requisição");
        }
    }

  public:
    RunStore(const Str &path, bool write)
        : db(sqlite3_open_v2(path,
                             write ? SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE
                                   : SQLITE_OPEN_READONLY)) {
        check(sqlite3_busy_timeout(db, 5000));
        if (write) {
            sqlite3_transaction tx(db.get(),
                                   sqlite3_transaction_mode::immediate);
            check(sqlite3_exec(db, schema));
            tx.commit();
        }
    }

  private:
    // Reserve a run before sending, without holding a lock during inference.
    // A replay has its own identity, including the provenance of the envelope.
    static Str cache_key(const Json &out, const Str &replay_hash) {
        const auto prompt = out.at("prompt").dump();
        const auto request = out.at("request").dump();
        const auto mode = out.at("mode").get<Str>();
        const auto digest = out.at("request_sha256").get<Str>();
        if ((mode != "execute" && mode != "replay") ||
            (mode == "replay") != !replay_hash.empty() ||
            digest != sha256_hex(request)) {
            throw std::invalid_argument("Identificação de execução inválida");
        }
        return sha256_hex(
            Json::array({mode, digest, prompt, replay_hash}).dump());
    }
    bool reserve_locked(Json &out, const Str &key, bool force,
                        std::int64_t resume) {
        if (resume) {
            update("UPDATE kg_runs_v1 SET "
                   "status='interrupted',finished_at=CURRENT_TIMESTAMP "
                   "WHERE id=? AND cache_key=? AND status='running'",
                   {std::to_string(resume), key});
        } else {
            auto s = query(
                "SELECT id,status,result FROM kg_runs_v1 WHERE cache_key=? "
                "AND (status='running' OR result IS NOT NULL) ORDER BY id DESC "
                "LIMIT 1",
                {key});
            if (row(s)) {
                const auto id = sqlite3_column_int64(s, 0);
                if (sqlite3_column_string(s.get(), 1) == "running") {
                    throw std::runtime_error(
                        std::format("Execução {} em andamento. Se "
                                    "interrompida, use --resume-run {}",
                                    id, id));
                }
                if (!force) {
                    out["run_id"] = id;
                    out["cached"] = true;
                    out["result"] =
                        Json::parse(sqlite3_column_string(s.get(), 2));
                    return false;
                }
            }
        }
        update(
            "INSERT INTO "
            "kg_runs_v1(cache_key,mode,request_sha256,prompt,request,status) "
            "VALUES (?,?,?,?,?,'running')",
            {key, out.at("mode").get<Str>(),
             out.at("request_sha256").get<Str>(), out.at("prompt").dump(),
             out.at("request").dump()});
        out["run_id"] = sqlite3_last_insert_rowid(db.get());
        out["cached"] = false;
        return true;
    }

  public:
    // Older blind judgments included the entire discovery report's digest
    // in the key. Only reuse validated answers for the same request and
    // remaining provenance, even if the report was regenerated from cache.
    std::optional<Json> lookup_legacy_discovery_judge(const Json &out) {
        const auto &prompt = out.at("prompt");
        if (out.at("mode") != "execute" ||
            prompt.at("kind") != "kg-discovery-judge-v1" ||
            prompt.contains("parent_sha256")) {
            return std::nullopt;
        }
        const auto digest = sha256_hex(out.at("request").dump());
        if (digest != out.at("request_sha256").get<Str>()) {
            throw std::invalid_argument("Identificação de execução inválida");
        }
        auto s = query(
            "SELECT id,result FROM kg_runs_v1 WHERE mode='execute' "
            "AND request_sha256=? AND status='valid' AND result IS NOT NULL "
            "AND json_type(prompt,'$.parent_sha256')='text' "
            "AND json_remove(prompt,'$.parent_sha256')=? ORDER BY id DESC LIMIT 1",
            {digest, prompt.dump()});
        if (!row(s)) {
            return std::nullopt;
        }
        return Json{{"run_id", sqlite3_column_int64(s, 0)},
                    {"result", Json::parse(sqlite3_column_string(s.get(), 1))}};
    }

    // Inspect a live request without reserving it or modifying the history.
    std::optional<Json> lookup_execution(const Json &out) {
        auto s = query(
            "SELECT id,status,result FROM kg_runs_v1 WHERE cache_key=? "
            "AND (status='running' OR result IS NOT NULL) ORDER BY id DESC LIMIT 1",
            {cache_key(out, "")});
        if (!row(s)) {
            return std::nullopt;
        }
        Json found = {{"run_id", sqlite3_column_int64(s, 0)},
                      {"status", sqlite3_column_string(s.get(), 1)}};
        if (found.at("status") != "running") {
            found["result"] = Json::parse(sqlite3_column_string(s.get(), 2));
        }
        return found;
    }

    bool reserve(Json &out, const Str &replay_hash, bool force,
                 std::int64_t resume) {
        const auto key = cache_key(out, replay_hash);
        sqlite3_transaction tx(db.get(), sqlite3_transaction_mode::immediate);
        const bool fresh = reserve_locked(out, key, force, resume);
        tx.commit();
        return fresh;
    }

    void require_batch(const Str &batch) {
        if (!row(query("SELECT 1 FROM kg_jobs_v1 WHERE batch=? LIMIT 1",
                       {batch}))) {
            throw std::invalid_argument("Lote inexistente");
        }
    }

    // Stage one job at a time without locking the history during OCR input.
    void enqueue(const Str &batch,
                 const std::function<void(const JobSink &)> &generate) {
        if (batch.empty() ||
            row(query("SELECT 1 FROM kg_jobs_v1 WHERE batch=? LIMIT 1",
                      {batch}))) {
            throw std::invalid_argument("Nome de lote vazio ou já usado");
        }
        sqlite3_transaction tx(db.get());
        check(sqlite3_exec(db, "CREATE TEMP TABLE kg_stage(cache_key "
                               "TEXT,config TEXT,payload TEXT)"));
        generate([&](const Json &config, const Json &out) {
            update("INSERT INTO kg_stage VALUES (?,?,?)",
                   {cache_key(out, ""), config.dump(), out.dump()});
        });
        row(query("INSERT INTO kg_jobs_v1(batch,cache_key,config,payload) "
                  "SELECT ?1,cache_key,config,payload FROM kg_stage "
                  "WHERE NOT EXISTS (SELECT 1 FROM kg_jobs_v1 WHERE batch=?1) "
                  "ORDER BY rowid",
                  {batch}));
        if (!sqlite3_changes(db)) {
            throw std::invalid_argument("Lote vazio ou já existente");
        }
        check(sqlite3_exec(db, "DROP TABLE kg_stage"));
        tx.commit();
    }

    void requeue(const Str &batch, std::int64_t resume) {
        sqlite3_transaction tx(db.get(), sqlite3_transaction_mode::immediate);
        if (resume > 0) {
            update("UPDATE kg_runs_v1 SET "
                   "status='interrupted',finished_at=CURRENT_TIMESTAMP "
                   "WHERE id=? AND status='running' AND id IN (SELECT run_id "
                   "FROM kg_jobs_v1 WHERE batch=?)",
                   {std::to_string(resume), batch});
            update(
                "UPDATE kg_jobs_v1 SET run_id=NULL WHERE batch=? AND run_id=?",
                {batch, std::to_string(resume)});
        } else {
            row(query(
                "UPDATE kg_jobs_v1 SET run_id=NULL WHERE batch=? AND run_id IN "
                "(SELECT id FROM kg_runs_v1 WHERE status='failed')",
                {batch}));
        }
        tx.commit();
    }

    std::optional<Json> claim(const Str &batch) {
        sqlite3_transaction tx(db.get(), sqlite3_transaction_mode::immediate);
        auto s = query("SELECT id,config,payload,cache_key FROM kg_jobs_v1 j "
                       "WHERE batch=? AND run_id IS NULL AND NOT EXISTS "
                       "(SELECT 1 FROM kg_runs_v1 r WHERE "
                       "r.cache_key=j.cache_key AND r.status='running') "
                       "ORDER BY id LIMIT 1",
                       {batch});
        if (!row(s)) {
            return std::nullopt;
        }
        auto field = [&](int i) { return sqlite3_column_string(s.get(), i); };
        const auto id = sqlite3_column_int64(s, 0);
        auto out = Json::parse(field(2));
        const auto key = cache_key(out, "");
        if (key != field(3)) {
            throw std::runtime_error("Requisição armazenada divergente");
        }
        const bool fresh = reserve_locked(out, key, false, 0);
        update(
            "UPDATE kg_jobs_v1 SET run_id=?,cached=? WHERE id=? AND run_id IS "
            "NULL",
            {out.at("run_id").dump(), fresh ? "0" : "1", std::to_string(id)});
        out["job_id"] = id;
        out["config"] = Json::parse(field(1));
        tx.commit();
        return out;
    }

    void jobs(const Str &batch, std::ostream &out) {
        require_batch(batch);
        auto s = query(R"sql(
          SELECT json_patch(json_object('batch',batch,'job_id',j.id,'run_id',run_id,
            'cached',json(CASE cached WHEN 1 THEN 'true' ELSE 'false' END),
            'status',coalesce(r.status,'pending'),
            'volume',coalesce(payload->'$.origin.prompt.volume',payload->'$.prompt.volume'),
            'page',coalesce(payload->'$.origin.prompt.page',payload->'$.prompt.page'),
            'arm',coalesce(payload->'$.origin.prompt.arm',payload->'$.prompt.arm'),
            'structured',coalesce(payload->'$.origin.prompt.structured',payload->'$.prompt.structured'),
            'model',payload->'$.request.body.model','provider',payload->'$.request.provider',
            'url',payload->'$.request.url','request_sha256',payload->'$.request_sha256'),
            json_object('source_run_id',payload->'$.prompt.source_run_id',
              'source_batch',payload->'$.origin.batch','extractor',payload->'$.origin.config.model'))
          FROM kg_jobs_v1 j LEFT JOIN kg_runs_v1 r ON r.id=j.run_id
          WHERE batch=? ORDER BY j.id
        )sql",
                       {batch});
        while (row(s)) {
            out << sqlite3_column_string(s.get(), 0) << '\n';
        }
    }

    // Release the read cursor before revalidating OCR for each reviewer.
    std::vector<Json> review_candidates(const Str &batch) {
        require_batch(batch);
        auto s = query(R"sql(
            SELECT json_object('job_id',j.id,'run_id',j.run_id,
                'config',json_remove(config,'$.key_env','$.timeout','$.retries'),
                'kind',payload->'$.prompt.kind','status',coalesce(r.status,'pending'),
                'eligible',coalesce(r.status IN ('valid','review')
                    AND json_extract(result,'$.validation.structural_valid')=1
                    AND (json_array_length(result,'$.extraction.concepts')>0
                         OR json_array_length(result,'$.extraction.arguments')>0),0))
            FROM kg_jobs_v1 j LEFT JOIN kg_runs_v1 r ON r.id=j.run_id
            WHERE batch=? ORDER BY j.id
        )sql",
                       {batch});
        std::vector<Json> rows;
        while (row(s)) {
            rows.push_back(Json::parse(sqlite3_column_string(s.get(), 0)));
        }
        return rows;
    }

    void evaluation_rows(const Str &batch,
                         const std::function<void(const Json &)> &consume) {
        require_batch(batch);
        auto s = query(R"sql(
          SELECT json_object(
            'origin',payload->'$.origin',
            'judgment_validation',CASE WHEN json_extract(payload,'$.prompt.kind')='kg-judge-v1'
                THEN result->'$.validation' END,
            'config',json_remove(config,'$.key_env','$.timeout','$.retries'),
            'provider',payload->'$.request.provider','url',payload->'$.request.url',
            'prompt',payload->'$.prompt','cached',cached,
            'status',coalesce(r.status,'pending'),
            'elapsed_ms',result->'$.elapsed_ms','usage',result->'$.usage',
            'structural_valid',result->'$.validation.structural_valid',
            'matches',result->'$.validation.evidence_matches',
            'concepts',result->'$.extraction.concepts')
          FROM kg_jobs_v1 j LEFT JOIN kg_runs_v1 r ON r.id=j.run_id
          WHERE batch=? ORDER BY j.id
        )sql",
                       {batch});
        while (row(s)) {
            consume(Json::parse(sqlite3_column_string(s.get(), 0)));
        }
    }

    void finish(std::int64_t id, const Json &result) {
        update("UPDATE kg_runs_v1 SET "
               "status=?,result=?,finished_at=CURRENT_TIMESTAMP "
               "WHERE id=? AND status='running'",
               {result.at("status").get<Str>(), result.dump(),
                std::to_string(id)});
    }
    void fail(std::int64_t id) {
        update("UPDATE kg_runs_v1 SET "
               "status='failed',finished_at=CURRENT_TIMESTAMP "
               "WHERE id=? AND status='running'",
               {std::to_string(id)});
    }
    Json record(std::int64_t id) {
        auto s = query(
            "SELECT mode,request_sha256,prompt,request,result FROM kg_runs_v1 "
            "WHERE id=? AND result IS NOT NULL",
            {std::to_string(id)});
        if (!row(s)) {
            throw std::invalid_argument(
                "Execução sem resultado ou inexistente");
        }
        auto field = [&](int i) { return sqlite3_column_string(s.get(), i); };
        return {{"run_id", id},
                {"mode", field(0)},
                {"request_sha256", field(1)},
                {"prompt", Json::parse(field(2))},
                {"request", Json::parse(field(3))},
                {"result", Json::parse(field(4))}};
    }

    void judgments(std::ostream &out, std::int64_t source) {
        auto s = query(R"sql(
            SELECT json_object('run_id',id,'source_run_id',prompt->'$.source_run_id',
                'mode',mode,'status',status,'started_at',started_at,
                'provider',request->'$.provider','model',request->'$.body.model',
                'validation',result->'$.validation','usage',result->'$.usage',
                'elapsed_ms',result->'$.elapsed_ms')
            FROM kg_runs_v1
            WHERE json_extract(prompt,'$.kind')='kg-judge-v1'
              AND json_extract(prompt,'$.source_run_id')=CAST(? AS INTEGER)
            ORDER BY id
        )sql",
                       {std::to_string(source)});
        while (row(s)) {
            out << sqlite3_column_string(s.get(), 0) << '\n';
        }
    }

    void compare(std::ostream &out, const Str &volume, int page) {
        auto s = query(R"sql(
            SELECT json_object(
                'run_id',id,'mode',mode,'status',status,
                'started_at',started_at,'finished_at',finished_at,
                'volume',json_extract(prompt,'$.volume'),'page',json_extract(prompt,'$.page'),
                'source_sha256',json_extract(prompt,'$.source_sha256'),
                'request_sha256',request_sha256,
                'provider',json_extract(request,'$.provider'),'model',json_extract(request,'$.body.model'),
                'arm',json_extract(prompt,'$.arm'),'structured',prompt->'$.structured',
                'elapsed_ms',result->'$.elapsed_ms','usage',result->'$.usage',
                'concepts',json_array_length(result,'$.extraction.concepts'),
                'arguments',json_array_length(result,'$.extraction.arguments'),
                'evidence_counts',result->'$.validation.evidence_counts')
            FROM kg_runs_v1
            WHERE json_extract(prompt,'$.volume')=? AND json_extract(prompt,'$.page')=CAST(? AS INTEGER)
            ORDER BY id
        )sql",
                       {volume, std::to_string(page)});
        while (row(s)) {
            out << sqlite3_column_string(s.get(), 0) << '\n';
        }
    }
};
} // namespace pdfocr::ocr::kg
