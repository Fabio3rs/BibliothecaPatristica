export module pdfocr.ocr.jev_storage;

import std;
import sqlite3;
import pdfocr.ocr.jev;
import pdfocr.ocr.cache_digest;

namespace pdfocr::ocr::jev {
export struct Votes {
    int models{}, strongest{}, variants{};
};

export struct Candidate {
    std::int64_t id;
    Votes votes;
};

export struct Line {
    std::int64_t id;
    std::string status, image;
    std::optional<Votes> votes;
};

export struct Attempt {
    std::int64_t line_id;
    std::string_view run_id, mode, prior_status, image_source;
};

export class Store {
    sqlite3_db_ptr db;

    void check(int rc, int expected = SQLITE_OK) const {
        if (rc != expected) {
            throw sqlite3_error(rc, db.get());
        }
    }

  public:
    explicit Store(sqlite3_db_ptr connection) : db(std::move(connection)) {
        check(sqlite3_busy_timeout(db, 120000));
        check(sqlite3_exec(db, "PRAGMA foreign_keys=ON"));
    }
    explicit Store(std::string_view path)
        : Store(sqlite3_open_v2(path, SQLITE_OPEN_READWRITE)) {}

    void initialize() {
        auto root = std::filesystem::path(__FILE__).parent_path() / "../../..";
        auto migrate = [&](const char *name) {
            std::ifstream file(root / name);
            std::string sql(std::istreambuf_iterator<char>{file}, {});
            if (sql.empty() || file.bad()) {
                throw std::runtime_error(std::format("Erro lendo {}", name));
            }
            check(sqlite3_exec(db, sql.c_str()));
        };
        sqlite3_transaction tx(db.get(), sqlite3_transaction_mode::immediate);
        check(sqlite3_exec(db,
                           "SELECT id, status, updated_at FROM lines LIMIT 0"));
        migrate("ocr-jev-v1.sql");
        auto upgrade = [&](const char *name, const char *query, int expected) {
            auto columns = sqlite3_prepare_v2(db, query);
            check(sqlite3_step(columns), SQLITE_ROW);
            const int count = sqlite3_column_int(columns, 0);
            check(sqlite3_step(columns), SQLITE_DONE);
            if (count == 0) {
                migrate(name);
            } else if (count != expected) {
                throw std::runtime_error("Migração JEV incompleta");
            }
        };
        upgrade("ocr-jev-v2.sql",
                "SELECT count(*) FROM pragma_table_info('jev_evaluations') "
                "WHERE name IN ('transport_version','preprocessing_version')",
                2);
        upgrade("ocr-jev-v3.sql",
                "SELECT count(*) FROM pragma_table_info('jev_evaluations') "
                "WHERE name IN "
                "('source_width','source_height','sent_width','sent_height','"
                "source_sha256')",
                5);
        tx.commit();
    }

    void validate(const Attempt &a) const {
        if ((a.mode != "apply" && a.mode != "audit") ||
            (a.image_source != "crop" && a.image_source != "line_image") ||
            a.run_id.empty() || a.prior_status.empty()) {
            throw std::runtime_error("Parâmetros JEV inválidos");
        }
        check(sqlite3_exec(db, "SELECT "
                               "line_id,transport_version,preprocessing_"
                               "version,source_sha256 FROM "
                               "jev_evaluations LIMIT 0"));
        auto stmt = sqlite3_prepare_v2(
            db, "SELECT 1 FROM lines WHERE id=? AND status='processing'");
        check(sqlite3_bind_int64(stmt, 1, a.line_id));
        if (sqlite3_step(stmt) != SQLITE_ROW) {
            throw std::runtime_error("Linha JEV sem reserva");
        }
    }

  private:
    static constexpr std::string_view pending_filter = R"(
        l.status!='processing' AND NOT EXISTS (
            SELECT 1 FROM jev_evaluations e WHERE e.line_id=l.id
              AND e.model=?1 AND e.questionnaire_version=?2
              AND e.transport_version=?3 AND e.preprocessing_version=?4
              AND e.error_code IS NULL
        ))";

    void bind_versions(const sqlite3_stmt_ptr &stmt) const {
        check(sqlite3_bind_text(stmt, 1, model));
        check(sqlite3_bind_int(stmt, 2, questionnaire_version));
        check(sqlite3_bind_int(stmt, 3, transport_version));
        check(sqlite3_bind_int(stmt, 4, preprocessing_version));
    }

  public:
    // Uma consulta por lote, sem ler BLOBs nem manter uma transação durante
    // HTTP. Bancos mínimos sem histórico de modelos continuam na ordem dos IDs.
    std::optional<std::vector<Candidate>> rank_pending() const {
        auto table = sqlite3_prepare_v2(
            db, "SELECT 1 FROM sqlite_master WHERE name='line_versions'");
        const int found = sqlite3_step(table);
        if (found == SQLITE_DONE) {
            return std::nullopt;
        }
        check(found, SQLITE_ROW);
        auto stmt = sqlite3_prepare_v2(db, std::format(R"(
            WITH latest AS (
                SELECT line_id, text_hash, ROW_NUMBER() OVER (
                    PARTITION BY line_id, model ORDER BY updated_at DESC, id DESC
                ) AS position
                FROM line_versions NOT INDEXED
                WHERE is_current=1 AND model<>''
            ), votes AS (
                SELECT line_id, text_hash, COUNT(*) AS votes
                FROM latest WHERE position=1
                GROUP BY line_id, text_hash
            ), stats AS (
                SELECT line_id, SUM(votes) AS models, MAX(votes) AS strongest,
                       COUNT(*) AS variants
                FROM votes GROUP BY line_id
            )
            SELECT l.id, models, strongest, variants
            FROM lines l LEFT JOIN stats ON stats.line_id=l.id
            WHERE {}
            ORDER BY CASE WHEN models>=2 THEN 1.0*strongest/models ELSE 2 END,
                     models DESC, variants DESC, l.id
        )",
                                                       pending_filter));
        bind_versions(stmt);
        std::vector<Candidate> ranked;
        for (;;) {
            int rc = sqlite3_step(stmt);
            if (rc == SQLITE_DONE) {
                return ranked;
            }
            check(rc, SQLITE_ROW);
            ranked.push_back(
                {sqlite3_column_int64(stmt, 0),
                 {sqlite3_column_int(stmt, 1), sqlite3_column_int(stmt, 2),
                  sqlite3_column_int(stmt, 3)}});
        }
    }

    std::optional<Line> read_line(std::int64_t id) const {
        auto stmt = sqlite3_prepare_v2(
            db, "SELECT id,status,line_image FROM lines WHERE id=?1");
        check(sqlite3_bind_int64(stmt, 1, id));
        return decode_line(stmt);
    }

    // Reconfere a elegibilidade no momento de entregar a linha ao worker.
    std::optional<Line> read_pending(std::int64_t id,
                                     bool exact = false) const {
        auto stmt = sqlite3_prepare_v2(db, std::format(R"(
            SELECT id,status,line_image FROM lines l
            WHERE id {} ?5 AND length(line_image)>0 AND {}
            ORDER BY id LIMIT 1)",
                                                       exact ? "=" : ">",
                                                       pending_filter));
        bind_versions(stmt);
        check(sqlite3_bind_int64(stmt, 5, id));
        return decode_line(stmt);
    }

  private:
    std::optional<Line> decode_line(const sqlite3_stmt_ptr &stmt) const {
        int rc = sqlite3_step(stmt);
        if (rc == SQLITE_DONE) {
            return std::nullopt;
        }
        check(rc, SQLITE_ROW);
        auto blob = sqlite3_column_blob_view(stmt, 2);
        if (!blob || blob->empty()) {
            throw std::runtime_error("missing_line_image");
        }
        if (blob->size() > 16 * 1024 * 1024) {
            throw std::runtime_error("input_too_large");
        }
        return Line{sqlite3_column_int64(stmt, 0),
                    sqlite3_column_string(stmt.get(), 1),
                    std::string(reinterpret_cast<const char *>(blob->data()),
                                blob->size())};
    }

  public:
    void audit(const Line &line, std::string_view run,
               const std::optional<Assessment> &result,
               std::string_view error = {},
               const PreparedImage &prepared = {}) {
        sqlite3_transaction tx(db.get(), sqlite3_transaction_mode::immediate);
        auto current = read_line(line.id);
        if (!current || current->image != line.image) {
            throw std::runtime_error("line_image_changed");
        }
        insert({line.id, run, "audit", line.status, "line_image"}, line.image,
               result, error, false, prepared);
        tx.commit();
    }

    bool record(const Attempt &a, std::string_view image,
                const std::optional<Assessment> &result,
                std::string_view error = {},
                const PreparedImage &prepared = {}) {
        const bool applied = a.mode == "apply" && result && result->skip();

        sqlite3_transaction tx(db.get(), sqlite3_transaction_mode::immediate);
        validate(a);
        if (applied) {
            auto update = sqlite3_prepare_v2(
                db, "UPDATE lines SET status='skipped', "
                    "updated_at=CURRENT_TIMESTAMP WHERE id=?");
            check(sqlite3_bind_int64(update, 1, a.line_id));
            check(sqlite3_step(update), SQLITE_DONE);
        }
        insert(a, image, result, error, applied, prepared);
        tx.commit();
        return applied;
    }

  private:
    void insert(const Attempt &a, std::string_view image,
                const std::optional<Assessment> &result, std::string_view error,
                bool applied, const PreparedImage &prepared) {
        auto source_digest = sha256_hex(image);
        auto digest =
            prepared.bytes.empty() ? source_digest : sha256_hex(prepared.bytes);
        auto stmt = sqlite3_prepare_v2(db, R"(
            INSERT INTO jev_evaluations
                (line_id, run_id, model, questionnaire_version, mode, prior_status,
                 image_source, image_sha256, destroyed_probability, recoverable_probability,
                 multiple_probability, would_skip, applied, error_code, transport_version, preprocessing_version,
                 source_width,source_height,sent_width,sent_height,source_sha256)
            VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?))");
        check(sqlite3_bind_int64(stmt, 1, a.line_id));
        check(sqlite3_bind_text(stmt, 2, a.run_id));
        check(sqlite3_bind_text(stmt, 3, model));
        check(sqlite3_bind_int(stmt, 4, questionnaire_version));
        check(sqlite3_bind_text(stmt, 5, a.mode));
        check(sqlite3_bind_text(stmt, 6, a.prior_status));
        check(sqlite3_bind_text(stmt, 7, a.image_source));
        check(sqlite3_bind_text(stmt, 8, digest));
        if (result) {
            check(sqlite3_bind_double(stmt, 9, result->destroyed));
            check(sqlite3_bind_double(stmt, 10, result->recoverable));
            check(sqlite3_bind_double(stmt, 11, result->multiple));
            check(sqlite3_bind_int(stmt, 12, result->skip()));
        } else if (!error.empty()) {
            check(sqlite3_bind_text(stmt, 14, error));
        }
        check(sqlite3_bind_int(stmt, 13, applied));
        check(sqlite3_bind_int(stmt, 15, transport_version));
        check(sqlite3_bind_int(stmt, 16, preprocessing_version));
        if (!prepared.bytes.empty()) {
            check(sqlite3_bind_int(stmt, 17, prepared.source_width));
            check(sqlite3_bind_int(stmt, 18, prepared.source_height));
            check(sqlite3_bind_int(stmt, 19, prepared.width));
            check(sqlite3_bind_int(stmt, 20, prepared.height));
        }
        check(sqlite3_bind_text(stmt, 21, source_digest));
        check(sqlite3_step(stmt), SQLITE_DONE);
    }
};
} // namespace pdfocr::ocr::jev
