export module pdfocr.ocr.kg_summaries;
import std;
import sqlite3;
import nlohmann_json;

namespace pdfocr::ocr::kg {
namespace summaries {
using J = nlohmann::json;
using S = std::string;
export class Reader {
    sqlite3_db_ptr db;
    void check(int rc) {
        if (rc != SQLITE_OK) {
            throw sqlite3_error(rc, db.get());
        }
    }

  public:
    explicit Reader(const S &path)
        : db(sqlite3_open_v2(path, SQLITE_OPEN_READONLY)) {
        check(sqlite3_busy_timeout(db, 5000));
    }
    J rows(std::string_view sql, std::initializer_list<S> args) {
        auto stmt = sqlite3_prepare_v2(db, sql);
        int i = 0;
        for (const auto &arg : args) {
            check(sqlite3_bind_text(stmt, ++i, arg));
        }
        auto rows = J::array();
        for (;;) {
            int rc = sqlite3_step(stmt);
            if (rc == SQLITE_DONE) {
                return rows;
            }
            if (rc != SQLITE_ROW) {
                throw sqlite3_error(rc, db.get());
            }
            rows.push_back(J::parse(sqlite3_column_string(stmt.get(), 0)));
        }
    }
};
} // namespace summaries

export class ReferenceSources {
    summaries::Reader alpha, bible;

  public:
    ReferenceSources(const std::string &index, const std::string &verses)
        : alpha(index), bible(verses) {}
    nlohmann::json entries(const std::string &volume) {
        return alpha.rows(
            R"sql(SELECT json_object('id',e.entry_key,'text',e.entry_raw) FROM alphabetical_entries e JOIN alphabetical_sections s USING(section_key) WHERE s.volume_id=? ORDER BY e.entry_key)sql",
            {volume});
    }
    nlohmann::json verses(const std::string &version, const std::string &book) {
        return bible.rows(
            R"sql(SELECT json_object('chapter',chapter,'verse',verse,'text',text) FROM verses WHERE version=? AND book=? ORDER BY chapter,verse)sql",
            {version, book});
    }
};
export class SummarySources {
    summaries::Reader catalog, summaries_db, versions;

  public:
    SummarySources(const std::string &index, const std::string &db,
                   const std::string &history)
        : catalog(index), summaries_db(db), versions(history) {}
    nlohmann::json works(const std::string &volume) {
        return catalog.rows(R"sql(
SELECT json_object('work_key',work_key,'title',title_raw,'author',author_raw,
                   'start_file',start_file,'end_file',end_file)
FROM works WHERE volume_id=? ORDER BY work_order, work_key
)sql",
                            {volume});
    }
    nlohmann::json page(const std::string &volume, int number, std::int64_t run,
                        const std::string &xml) {
        using namespace summaries;
        auto rows =
            summaries_db.rows(R"sql(
SELECT json_object('id',id,'run',run_id,'current',is_current,'status',status,
    'kind',primary_page_kind,'reset',context_reset,'reset_confidence',context_reset_confidence,
    'segments',json(segments_json),'issues',json(validation_issues_json),
    'conflicts',json(source_conflicts_json),'contributors',json(contributors_json),
    'scripture',json_extract(static_analysis_json,'$.scripture_candidates'),'ocr_id',ocr_result_id,'output_hash',output_hash,'source_hash',source_hash)
FROM resumo_generations
WHERE documento=? AND pagina_num=? AND (CAST(? AS INTEGER)=0 OR run_id=?)
  AND status IN ('valid','metadata_pending') AND tainted_by_page IS NULL
ORDER BY is_current DESC, id DESC LIMIT 1
)sql",
                              {volume, std::to_string(number),
                               std::to_string(run), std::to_string(run)});
        if (rows.empty()) {
            return {{"ocr_match", "missing_summary"}};
        }
        auto row = std::move(rows.front());
        row["ocr_match"] = "unverified";
        if (!row.at("ocr_id").is_null()) {
            auto old = versions.rows(
                "SELECT json_quote(text_content) FROM ocr_results WHERE id=? "
                "AND volume_id=? AND page_num=?",
                {row.at("ocr_id").dump(), volume, std::to_string(number)});
            if (!old.empty()) {
                row["ocr_match"] = old.front() == xml ? "verified" : "mismatch";
            }
        }
        return row;
    }
};
} // namespace pdfocr::ocr::kg
