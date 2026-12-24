export module pdfocr.ocr.storage;

import std;
import sqlite3;
import pdfocr.ocr.cache_digest;
import pdfocr.ocr.columns;
import pdfocr.ocr.tsv;

namespace pdfocr::ocr {

export struct TsvImport {
    std::string_view volume;
    int physical_page;
    std::string_view raster_sha256;
    int width, height;
    std::string_view profile;
    int psm;
    std::string_view config_json;
};

export struct StoredTsv {
    std::int64_t page, raster, run;
    std::size_t rows;
};

export struct StoredLayout {
    StoredTsv source;
    std::int64_t revision;
    ColumnLayout geometry;
};

export class OcrStorage {
    sqlite3_db_ptr db;

    void check(int rc, int expected = SQLITE_OK) const {
        if (rc != expected) {
            throw sqlite3_error(rc, db.get());
        }
    }

    void done(const sqlite3_stmt_ptr &stmt) const {
        check(sqlite3_step(stmt), SQLITE_DONE);
    }

    std::int64_t id(const sqlite3_stmt_ptr &stmt) const {
        check(sqlite3_step(stmt), SQLITE_ROW);
        const auto value = sqlite3_column_int64(stmt, 0);
        done(stmt);
        return value;
    }

  public:
    explicit OcrStorage(std::string_view path) : db(sqlite3_open_v2(path, SQLITE_OPEN_READWRITE)) {
        check(sqlite3_busy_timeout(db, 5000));
        check(sqlite3_exec(db, "PRAGMA foreign_keys=ON"));
        auto version = sqlite3_prepare_v2(db, "PRAGMA user_version");
        if (id(version) != 1) {
            throw std::runtime_error("Esperado o esquema OCR de blocos v1");
        }
    }

  private:
    StoredTsv insert_tsv(const TsvImport &input, std::string_view bytes) {
        const auto nodes = read_tsv_lossless(bytes, input.width, input.height);
        if (input.volume.empty() || input.profile.empty() || input.raster_sha256.size() != 64 ||
            input.raster_sha256.find_first_not_of("0123456789abcdef") != std::string_view::npos) {
            throw std::invalid_argument("Volume, perfil ou SHA-256 do raster inválido");
        }

        auto page_insert = sqlite3_prepare_v2(db, R"(
            INSERT INTO page(volume, physical_no) VALUES(?1, ?2)
            ON CONFLICT(volume, physical_no) DO NOTHING
        )");
        check(sqlite3_bind_text(page_insert, 1, input.volume));
        check(sqlite3_bind_int(page_insert, 2, input.physical_page));
        done(page_insert);

        auto page_query = sqlite3_prepare_v2(db,
            "SELECT p FROM page WHERE volume=?1 AND physical_no=?2");
        check(sqlite3_bind_text(page_query, 1, input.volume));
        check(sqlite3_bind_int(page_query, 2, input.physical_page));
        const auto page = id(page_query);

        auto raster_insert = sqlite3_prepare_v2(db, R"(
            INSERT INTO raster(p, r, sha256, width, height)
            SELECT ?1, (SELECT coalesce(max(r),0)+1 FROM raster WHERE p=?1), ?2, ?3, ?4
            WHERE NOT EXISTS (
                SELECT 1 FROM raster WHERE p=?1 AND sha256=?2 AND width=?3 AND height=?4
                    AND parent_r IS NULL AND transform_ref IS NULL
            )
        )");
        check(sqlite3_bind_int64(raster_insert, 1, page));
        check(sqlite3_bind_text(raster_insert, 2, input.raster_sha256));
        check(sqlite3_bind_int(raster_insert, 3, input.width));
        check(sqlite3_bind_int(raster_insert, 4, input.height));
        done(raster_insert);

        auto raster_query = sqlite3_prepare_v2(db, R"(
            SELECT r FROM raster WHERE p=?1 AND sha256=?2 AND width=?3 AND height=?4
                AND parent_r IS NULL AND transform_ref IS NULL ORDER BY r LIMIT 1
        )");
        check(sqlite3_bind_int64(raster_query, 1, page));
        check(sqlite3_bind_text(raster_query, 2, input.raster_sha256));
        check(sqlite3_bind_int(raster_query, 3, input.width));
        check(sqlite3_bind_int(raster_query, 4, input.height));
        const auto raster = id(raster_query);

        auto run_insert = sqlite3_prepare_v2(db, R"(
            INSERT INTO tess_run(p, r, run, profile, psm, config_json, mapping, tsv)
            VALUES(?1, ?2, (SELECT coalesce(max(run),0)+1 FROM tess_run WHERE p=?1 AND r=?2),
                   ?3, ?4, ?5, 'identity', ?6)
            RETURNING run
        )");
        check(sqlite3_bind_int64(run_insert, 1, page));
        check(sqlite3_bind_int64(run_insert, 2, raster));
        check(sqlite3_bind_text(run_insert, 3, input.profile));
        check(sqlite3_bind_int(run_insert, 4, input.psm));
        check(sqlite3_bind_text(run_insert, 5, input.config_json));
        check(sqlite3_bind_blob(run_insert, 6, std::span(bytes.data(), bytes.size())));
        const auto run = id(run_insert);

        auto insert = sqlite3_prepare_v2(db, R"(
            INSERT INTO tsv_node(p,r,run,row_no,parent_row,level,page_num,block_num,par_num,
                                 line_num,word_num,"left",top,width,height,conf,text)
            VALUES(?1,?2,?3,?4,?5,?6,?7,?8,?9,?10,?11,?12,?13,?14,?15,?16,?17)
        )");
        check(sqlite3_bind_int64(insert, 1, page));
        check(sqlite3_bind_int64(insert, 2, raster));
        check(sqlite3_bind_int64(insert, 3, run));
        for (const auto &node : nodes) {
            check(sqlite3_bind_int(insert, 4, node.row_no));
            check(node.parent_row ? sqlite3_bind_int(insert, 5, *node.parent_row)
                                  : sqlite3_bind_null(insert, 5));
            const std::array fields{node.level, node.page_num, node.block_num, node.par_num,
                                    node.line_num, node.word_num, node.left, node.top,
                                    node.width, node.height};
            int parameter = 6;
            for (int field : fields) {
                check(sqlite3_bind_int(insert, parameter++, field));
            }
            check(sqlite3_bind_double(insert, 16, node.confidence));
            check(sqlite3_bind_text(insert, 17, node.text));
            done(insert);
            check(sqlite3_reset(insert));
        }
        return {page, raster, run, nodes.size()};
    }

    void bind_source(const sqlite3_stmt_ptr &stmt, const StoredTsv &source) const {
        check(sqlite3_bind_int64(stmt, 1, source.page));
        check(sqlite3_bind_int64(stmt, 2, source.raster));
        check(sqlite3_bind_int64(stmt, 3, source.run));
    }

    void bind_box(const sqlite3_stmt_ptr &stmt, int start, int x, int y, int w, int h) const {
        check(sqlite3_bind_int(stmt, start, x));
        check(sqlite3_bind_int(stmt, start + 1, y));
        check(sqlite3_bind_int(stmt, start + 2, w));
        check(sqlite3_bind_int(stmt, start + 3, h));
    }

    std::int64_t insert_layout(const StoredTsv &source, std::string_view bytes,
                               const ColumnLayout &geometry) {
        if (geometry.blocks.empty()) {
            throw std::runtime_error("TSV sem linhas utilizáveis para uma revisão de layout");
        }
        std::string review;
        for (int row : geometry.review_lines) {
            if (!review.empty()) {
                review += ',';
            }
            review += std::to_string(row);
        }
        const auto recipe = std::format(
            R"({{"algorithm":"tsv-columns-v1","multiple_gutters":{},"review_rows":[{}]}})",
            geometry.multiple_gutters, review);
        const auto digest = sha256_hex(std::format("{}:{}x{}:{}", recipe,
                                                    geometry.width, geometry.height, bytes));
        auto existing = sqlite3_prepare_v2(db, R"(
            SELECT v FROM layout WHERE p=?1 AND r=?2 AND source_run=?3 AND digest=?4
            ORDER BY v LIMIT 1
        )");
        bind_source(existing, source);
        check(sqlite3_bind_text(existing, 4, digest));
        const int found = sqlite3_step(existing);
        if (found == SQLITE_ROW) {
            const auto revision = sqlite3_column_int64(existing, 0);
            done(existing);
            return revision;
        }
        check(found, SQLITE_DONE);

        auto layout = sqlite3_prepare_v2(db, R"(
            INSERT INTO layout(p,r,v,source_run,recipe,digest)
            VALUES(?1,?2,(SELECT coalesce(max(v),0)+1 FROM layout WHERE p=?1 AND r=?2),?3,?4,?5)
            RETURNING v
        )");
        bind_source(layout, source);
        check(sqlite3_bind_text(layout, 4, recipe));
        check(sqlite3_bind_text(layout, 5, digest));
        const auto revision = id(layout);
        auto block = sqlite3_prepare_v2(db, R"(
            INSERT INTO block(p,r,v,b,reading_order,zone,kind,script,x,y,w,h)
            VALUES(?1,?2,?3,?4,?4,?5,'outro','desconhecido',?6,?7,?8,?9)
        )");
        auto line = sqlite3_prepare_v2(db, R"(
            INSERT INTO line(p,r,v,l,b,pos,x,y,w,h,origin) VALUES(?1,?2,?3,?4,?5,?6,?7,?8,?9,?10,?11)
        )");
        auto link = sqlite3_prepare_v2(db, R"(
            INSERT INTO line_source(p,r,v,l,run,row_no) VALUES(?1,?2,?3,?4,?5,?6)
        )");
        for (const auto *statement : {&block, &line, &link}) {
            check(sqlite3_bind_int64(*statement, 1, source.page));
            check(sqlite3_bind_int64(*statement, 2, source.raster));
            check(sqlite3_bind_int64(*statement, 3, revision));
        }
        check(sqlite3_bind_int64(link, 5, source.run));
        std::map<int, int> derived;
        for (const auto &item : geometry.blocks) {
            for (const auto &row : item.lines) {
                ++derived[row.source_line];
            }
        }

        std::int64_t block_id = 0;
        std::int64_t line_id = 0;
        for (const auto &item : geometry.blocks) {
            constexpr std::array zones{"common", "left", "right", "gutter"};
            check(sqlite3_bind_int64(block, 4, ++block_id));
            check(sqlite3_bind_text(block, 5, zones.at(static_cast<std::size_t>(item.zone))));
            bind_box(block, 6, item.box.left, item.box.top, item.box.width, item.box.height);
            done(block);
            check(sqlite3_reset(block));

            std::int64_t position = 0;
            for (const auto &row : item.lines) {
                check(sqlite3_bind_int64(line, 4, ++line_id));
                check(sqlite3_bind_int64(line, 5, block_id));
                check(sqlite3_bind_int64(line, 6, ++position));
                bind_box(line, 7, row.box.left, row.box.top, row.box.width, row.box.height);
                check(sqlite3_bind_text(line, 11, derived.at(row.source_line) > 1 ? "split" : "raw"));
                done(line);
                check(sqlite3_reset(line));

                check(sqlite3_bind_int64(link, 4, line_id));
                check(sqlite3_bind_int(link, 6, row.source_line));
                done(link);
                check(sqlite3_reset(link));
                for (int word : row.source_words) {
                    check(sqlite3_bind_int(link, 6, word));
                    done(link);
                    check(sqlite3_reset(link));
                }
            }
        }
        return revision;
    }

  public:
    // Importa uma execução com caixas no raster completo.
    StoredTsv import_tsv(const TsvImport &input, std::string_view bytes) {
        sqlite3_transaction transaction(db, sqlite3_transaction_mode::immediate);
        const auto source = insert_tsv(input, bytes);
        transaction.commit();
        return source;
    }

    StoredLayout import_tsv_with_layout(const TsvImport &input, std::string_view bytes) {
        auto geometry = repair_columns(bytes, input.width, input.height);
        sqlite3_transaction transaction(db, sqlite3_transaction_mode::immediate);
        const auto source = insert_tsv(input, bytes);
        const auto revision = insert_layout(source, bytes, geometry);
        transaction.commit();
        return {source, revision, std::move(geometry)};
    }

    StoredLayout derive_layout(StoredTsv source) {
        auto query = sqlite3_prepare_v2(db, R"(
            SELECT width,height,tsv,
                   (SELECT count(*) FROM tsv_node n WHERE (n.p,n.r,n.run)=(t.p,t.r,t.run))
            FROM tess_run t JOIN raster USING(p,r)
            WHERE p=?1 AND r=?2 AND run=?3 AND mapping='identity'
        )");
        bind_source(query, source);
        const auto status = sqlite3_step(query);
        if (status == SQLITE_DONE) {
            throw std::runtime_error("Execução TSV com caixas no raster completo não encontrada");
        }
        check(status, SQLITE_ROW);
        const auto width = sqlite3_column_int(query, 0);
        const auto height = sqlite3_column_int(query, 1);
        const auto blob = sqlite3_column_blob_view(query, 2);
        if (!blob || blob->empty()) {
            throw std::runtime_error("Execução sem bytes TSV");
        }
        const std::string bytes(reinterpret_cast<const char *>(blob->data()), blob->size());
        source.rows = static_cast<std::size_t>(sqlite3_column_int64(query, 3));
        done(query);

        auto geometry = repair_columns(bytes, width, height);
        sqlite3_transaction transaction(db, sqlite3_transaction_mode::immediate);
        const auto revision = insert_layout(source, bytes, geometry);
        transaction.commit();
        return {source, revision, std::move(geometry)};
    }
};

}
