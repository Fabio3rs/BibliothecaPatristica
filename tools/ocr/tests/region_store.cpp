#!/usr/bin/env -S cxx_execute --package=openssl

import std;
import openai;
import sqlite3;
import pdfocr.ocr.layout;
import pdfocr.ocr.region_store;

using namespace pdfocr::ocr;

int main() {
    namespace fs = std::filesystem;
    using Json = openai::Json;
    const auto path = fs::temp_directory_path() /
                      std::format("pdfocr-regions-{}.db", std::random_device{}());
    if (fs::exists(path)) {
        throw std::runtime_error("Arquivo temporário já existe");
    }
    const auto records = Json::parse(R"([
        {"image":"a.png","block":1,"first_line":1,"last_line":1,"bbox":[1,2,3,4],
         "ranges":[[1,1,["grc"]]],"psm":7,
         "ocr":{"profile":"migne","status":"ok","text":"λόγος","tsv":"1\t2\t\n"},
         "baseline":{"profile":"lat+grc","status":"error","error":"indisponível"}},
        {"image":"a.png","block":1,"first_line":2,"last_line":2,"bbox":[1,7,3,4],
         "ranges":[[2,2,["und"]]],"ocr":{"status":"uncertain"}}
    ])");
    const RegionClassification source{Json::parse(R"([[1,1,["grc"]],[2,2,["und"]]])"), {}, {}};
    const Layout layout{.count = 2};
    auto save = [&](const Json &rows) {
        return store_regions(path, "digest", layout, source, "test", rows);
    };
    const auto first = save(records);
    auto changed = records;
    changed[0]["ocr"]["text"] = "novo";
    if (save(changed) == first) {
        throw std::runtime_error("Revisão sobrescrita");
    }
    changed.push_back(records[0]);
    bool rejected = false;
    try {
        save(changed);
    } catch (const std::exception &) {
        rejected = true;
    }
    auto db = sqlite3_open_v2(path.string(), SQLITE_OPEN_READONLY);
    auto q = sqlite3_prepare_v2(db, R"(
        SELECT (SELECT count(*) FROM regional_runs_v1)=2 AND count(*)=6
           AND sum(status='uncertain' AND text IS NULL)=2
           AND sum(variant='baseline' AND error='indisponível')=2
           AND sum(run_id=1 AND text='λόγος' AND tsv='1'||char(9)||'2'||char(9,10))=1
           AND sum(run_id=2 AND text='novo')=1
        FROM regional_blocks_v1
    )");
    if (!rejected || sqlite3_step(q) != SQLITE_ROW || sqlite3_column_int64(q, 0) != 1) {
        throw std::runtime_error("Falha no histórico ou rollback de OCR regional");
    }
    fs::remove(path);
}
