export module pdfocr.ocr.language_cache;

import std;
import sqlite3;
import openai;

namespace pdfocr::ocr {

export class LanguageCache {
    sqlite3_db_ptr db;
    void check(int rc, int expected = SQLITE_OK) const {
        if (rc != expected) {
            throw sqlite3_error(rc, db.get());
        }
    }

    static std::optional<std::string>
    lookup_tsv(const sqlite3_db_ptr &connection, const std::string &key) {
        auto q = sqlite3_prepare_v2(
            connection, "SELECT tsv FROM ocr_cache_v1 WHERE cache_key=?1");
        if (const int rc = sqlite3_bind_text(q, 1, key); rc != SQLITE_OK) {
            throw sqlite3_error(rc, connection.get());
        }
        const int rc = sqlite3_step(q);
        if (rc == SQLITE_DONE) {
            return std::nullopt;
        }
        if (rc != SQLITE_ROW) {
            throw sqlite3_error(rc, connection.get());
        }
        return std::string(sqlite3_column_string_view(q, 0));
    }

  public:
    explicit LanguageCache(std::string_view path) : db(sqlite3_open(path)) {
        check(sqlite3_busy_timeout(db, 5000));
        check(sqlite3_exec(db, R"(CREATE TABLE IF NOT EXISTS language_cache_v1(
            cache_key TEXT PRIMARY KEY,
            metadata TEXT NOT NULL,
            ranges TEXT NOT NULL,
            raw_response TEXT NOT NULL,
            usage_json TEXT NOT NULL,
            client_ms INTEGER NOT NULL,
            saved_utc TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP
        ))"));
        check(sqlite3_exec(db, R"(
            CREATE TABLE IF NOT EXISTS language_pages(
                volume TEXT NOT NULL,
                page TEXT NOT NULL,
                image_path TEXT NOT NULL,
                png_sha256 TEXT NOT NULL,
                PRIMARY KEY(volume, page)
            );
            CREATE INDEX IF NOT EXISTS language_cache_png
                ON language_cache_v1(json_extract(metadata, '$.png_sha256'));
            CREATE VIEW IF NOT EXISTS language_results_by_page AS
                SELECT p.volume, p.page, p.image_path, c.*
                FROM language_pages AS p
                JOIN language_cache_v1 AS c
                    -- Remove a afinidade TEXT para usar o índice da expressão JSON.
                    ON json_extract(c.metadata, '$.png_sha256') = +p.png_sha256;
        )"));
    }
    bool index_page(const std::filesystem::path &image,
                    const std::string &png_sha256) const {
        const auto parent = image.parent_path();
        const auto volume = parent.parent_path().filename().string();
        const auto stem = image.stem().string();
        const auto prefix = volume + "-";
        if (parent.filename() != "images" || volume.empty() ||
            !stem.starts_with(prefix)) {
            return false;
        }
        const auto page = std::string_view(stem).substr(prefix.size());
        if (page.empty() ||
            page.find_first_not_of("0123456789") != std::string_view::npos) {
            return false;
        }
        auto q = sqlite3_prepare_v2(db, R"(
            INSERT INTO language_pages(volume,page,image_path,png_sha256)
            VALUES(?1,?2,?3,?4)
            ON CONFLICT(volume,page) DO UPDATE SET
                image_path=excluded.image_path, png_sha256=excluded.png_sha256
            WHERE image_path<>excluded.image_path OR png_sha256<>excluded.png_sha256
        )");
        check(sqlite3_bind_text(q, 1, volume));
        check(sqlite3_bind_text(q, 2, page));
        check(sqlite3_bind_text(q, 3, image.lexically_normal().string()));
        check(sqlite3_bind_text(q, 4, png_sha256));
        check(sqlite3_step(q), SQLITE_DONE);
        return true;
    }
    struct Response {
        std::string ranges;
        std::string raw;
        std::string model;
    };

    std::optional<Response> lookup(const std::string &key,
                                   const std::string &identity,
                                   const std::string &png_sha256) const {
        auto q = sqlite3_prepare_v2(db, R"(
            SELECT ranges, raw_response, COALESCE(json_extract(metadata, '$.model'), '')
            FROM language_cache_v1
            WHERE json_extract(metadata, '$.png_sha256') = ?2
              AND json_remove(metadata, '$.model', '$.think',
                              '$.options.max_tokens', '$.max_tokens') = ?3
            ORDER BY (cache_key = ?1) DESC,
                     COALESCE(json_extract(metadata, '$.think'), 0),
                     saved_utc DESC, cache_key
            LIMIT 1
        )");
        check(sqlite3_bind_text(q, 1, key));
        check(sqlite3_bind_text(q, 2, png_sha256));
        check(sqlite3_bind_text(q, 3, identity));
        int rc = sqlite3_step(q);
        if (rc == SQLITE_DONE) {
            return std::nullopt;
        }
        check(rc, SQLITE_ROW);
        return Response{std::string(sqlite3_column_string_view(q, 0)),
                        std::string(sqlite3_column_string_view(q, 1)),
                        std::string(sqlite3_column_string_view(q, 2))};
    }
    void save(const std::string &key, const std::string &meta,
              const openai::Json &ranges, const std::string &raw,
              const openai::Json &stats, long long ms) const {
        auto q =
            sqlite3_prepare_v2(db, R"(INSERT OR REPLACE INTO language_cache_v1
            (cache_key,metadata,ranges,raw_response,usage_json,client_ms)
            VALUES(?1,?2,?3,?4,?5,?6))");
        check(sqlite3_bind_text(q, 1, key));
        check(sqlite3_bind_text(q, 2, meta));
        check(sqlite3_bind_text(q, 3, ranges.dump()));
        check(sqlite3_bind_text(q, 4, raw));
        check(sqlite3_bind_text(q, 5, stats.dump()));
        check(sqlite3_bind_int64(q, 6, ms));
        check(sqlite3_step(q), SQLITE_DONE);
    }
    std::optional<std::string> lookup_tsv(const std::string &key) const {
        return lookup_tsv(db, key);
    }
    static std::optional<std::string>
    read_cached_tsv(const std::filesystem::path &path, const std::string &key) {
        return lookup_tsv(sqlite3_open_v2(path.string(), SQLITE_OPEN_READONLY),
                          key);
    }

    void save_tsv(const std::string &key, const std::string &tsv) const {
        auto q = sqlite3_prepare_v2(db, R"(INSERT OR REPLACE INTO ocr_cache_v1
            (cache_key,tsv) VALUES(?1,?2))");
        check(sqlite3_bind_text(q, 1, key));
        check(sqlite3_bind_text(q, 2, tsv));
        check(sqlite3_step(q), SQLITE_DONE);
    }
    void prepare_ocr_cache() const {
        check(sqlite3_exec(db, R"(CREATE TABLE IF NOT EXISTS ocr_cache_v1(
            cache_key TEXT PRIMARY KEY,
            tsv TEXT NOT NULL
        ))"));
    }
};

} // namespace pdfocr::ocr
