export module pdfocr.ocr.region_store;

import std;
import sqlite3;
import openai;
import pdfocr.ocr.cache_digest;
import pdfocr.ocr.layout;
import pdfocr.ocr.language_prompt;

namespace pdfocr::ocr {

export struct ClassificationMissing : std::runtime_error {
    using std::runtime_error::runtime_error;
};

export struct RegionClassification {
    openai::Json ranges;
    std::string key;
    std::string metadata;
};

export RegionClassification cached_classification(const std::filesystem::path &path,
                                                   const std::string &digest,
                                                   const Layout &layout, int width, int height) {
    const auto db = sqlite3_open_v2(path.string(), SQLITE_OPEN_READONLY);
    auto q = sqlite3_prepare_v2(db, R"(
        SELECT cache_key, metadata, ranges, json_extract(metadata,'$.prompt_sha256')
        FROM language_cache_v1 WHERE json_extract(metadata,'$.png_sha256')=?1
        ORDER BY saved_utc DESC, cache_key
    )");
    if (const int rc = sqlite3_bind_text(q, 1, digest); rc != SQLITE_OK) {
        throw sqlite3_error(rc, db.get());
    }
    std::vector<std::string> prompts;
    for (auto version : {PromptVersion::current, PromptVersion::schema_example,
                         PromptVersion::original}) {
        prompts.push_back(sha256_hex(make_prompt(width, height, layout, version)));
    }
    while (true) {
        const int rc = sqlite3_step(q);
        if (rc == SQLITE_DONE) {
            throw ClassificationMissing("Sem classificação compatível com o PNG e o layout");
        }
        if (rc != SQLITE_ROW) {
            throw sqlite3_error(rc, db.get());
        }
        if (std::ranges::contains(prompts, sqlite3_column_string_view(q, 3))) {
            return {openai::Json::parse(sqlite3_column_string_view(q, 2)),
                    std::string(sqlite3_column_string_view(q, 0)),
                    std::string(sqlite3_column_string_view(q, 1))};
        }
    }
}

// Keep the exact geometry and detector metadata even after a cache refresh.
export std::int64_t store_regions(const std::filesystem::path &path,
                                 const std::string &digest, const Layout &layout,
                                 const RegionClassification &source, std::string_view engine,
                                 const openai::Json &records) {
    if (!records.is_array() || records.empty()) {
        throw std::invalid_argument("Página sem regiões");
    }
    auto db = sqlite3_open(path.string());
    auto check = [&](int rc, int expected = SQLITE_OK) {
        if (rc != expected) {
            throw sqlite3_error(rc, db.get());
        }
    };
    check(sqlite3_busy_timeout(db, 5000));
    check(sqlite3_exec(db, R"(
        PRAGMA foreign_keys=ON;
        BEGIN IMMEDIATE;
        CREATE TABLE IF NOT EXISTS regional_runs_v1(
            run_id INTEGER PRIMARY KEY, image_path TEXT NOT NULL,
            png_sha256 TEXT NOT NULL, layout_sha256 TEXT NOT NULL,
            geometry TEXT NOT NULL, classification_key TEXT, metadata TEXT,
            ranges TEXT NOT NULL, tesseract_version TEXT NOT NULL,
            saved_utc TEXT NOT NULL DEFAULT CURRENT_TIMESTAMP
        ) STRICT;
        CREATE INDEX IF NOT EXISTS regional_runs_png_v1 ON regional_runs_v1(png_sha256, run_id);
        CREATE TABLE IF NOT EXISTS regional_blocks_v1(
            run_id INTEGER NOT NULL REFERENCES regional_runs_v1,
            first_line INTEGER NOT NULL, last_line INTEGER NOT NULL, block INTEGER NOT NULL,
            bbox TEXT NOT NULL, ranges TEXT NOT NULL, psm INTEGER,
            variant TEXT NOT NULL, profile TEXT, status TEXT NOT NULL,
            text TEXT, error TEXT, tsv TEXT,
            PRIMARY KEY(run_id, first_line, variant)
        ) STRICT;
    )"));
    // Connection close rolls back the entire page if any statement fails.
    auto run = sqlite3_prepare_v2(db, R"(
        INSERT INTO regional_runs_v1(png_sha256,layout_sha256,geometry,classification_key,
                                     metadata,ranges,tesseract_version,image_path)
        VALUES(?1,?2,?3,nullif(?4,''),nullif(?5,''),?6,?7,?8) RETURNING run_id
    )");
    check(sqlite3_bind_text(run, 1, digest));
    check(sqlite3_bind_text(run, 2, sha256_hex(layout.table)));
    check(sqlite3_bind_text(run, 3, layout.table));
    check(sqlite3_bind_text(run, 4, source.key));
    check(sqlite3_bind_text(run, 5, source.metadata));
    check(sqlite3_bind_text(run, 6, source.ranges.dump()));
    check(sqlite3_bind_text(run, 7, engine));
    check(sqlite3_bind_text(run, 8, records.at(0).at("image").get<std::string>()));
    check(sqlite3_step(run), SQLITE_ROW);
    const auto id = sqlite3_column_int64(run, 0);
    check(sqlite3_step(run), SQLITE_DONE);
    auto blocks = sqlite3_prepare_v2(db, R"(
        INSERT INTO regional_blocks_v1(run_id,first_line,last_line,block,bbox,ranges,psm,
                                       variant,profile,status,text,error,tsv)
        SELECT ?1, r.value->>'first_line', r.value->>'last_line', r.value->>'block',
               r.value->'bbox', r.value->'ranges', r.value->>'psm', o.key,
               o.value->>'profile', o.value->>'status', o.value->>'text',
               o.value->>'error', o.value->>'tsv'
        FROM json_each(?2) r, json_each(r.value) o WHERE o.key IN ('ocr','baseline')
    )");
    check(sqlite3_bind_int64(blocks, 1, id));
    check(sqlite3_bind_text(blocks, 2, records.dump()));
    check(sqlite3_step(blocks), SQLITE_DONE);
    check(sqlite3_exec(db, "COMMIT"));
    return id;
}

}
