#!/usr/bin/env -S cxx_execute --package=cpprequests --package=sqlite3cpp --package=openssl

import std;
import cpprequests;
import argparse;
import pdfocr.ocr.jev_cli;
import pdfocr.ocr.jev_batch;
import sqlite3;
import leptonica;
import pdfocr.ocr.jev_storage;
import pdfocr.ocr.jev;

namespace jev = pdfocr::ocr::jev;

void check(bool ok) {
    if (!ok) {
        throw std::runtime_error("falha na regressão JEV");
    }
}

template <class F> void rejects(F action) {
    try {
        action();
    } catch (const std::runtime_error &) {
        return;
    }
    throw std::runtime_error("entrada inválida aceita");
}

std::string answer(std::string_view d, std::string_view r, std::string_view m) {
    return std::format(
        R"({{"answers":{{"destroyed":{{"type":"noul","noul":{}}},"recoverable":{{"type":"noul","noul":{}}},"multiple":{{"type":"noul","noul":{}}}}}}})",
        d, r, m);
}

struct DestroyPix {
    void operator()(Pix *p) const { pixDestroy(&p); }
};
using TestPix = std::unique_ptr<Pix, DestroyPix>;

std::string fixture(int width, int height, bool jpeg = false) {
    TestPix pix(pixCreate(width, height, 8));
    check(bool(pix));
    unsigned char *data = nullptr;
    std::size_t size = 0;
    const auto rc =
        pixWriteMem(&data, &size, pix.get(), jpeg ? IFF_JFIF_JPEG : IFF_PNG);
    std::unique_ptr<unsigned char, void (*)(void *)> buffer(data, lept_free);
    check(!rc && size && buffer);
    return {reinterpret_cast<const char *>(buffer.get()), size};
}

void images() {
    auto src = fixture(73, 37);
    auto padded = jev::prepare_image(src);
    check(padded.width == 280 && padded.height == 280);
    TestPix pix(
        pixReadMem(reinterpret_cast<const unsigned char *>(padded.bytes.data()),
                   padded.bytes.size()));
    check(pix && pixGetWidth(pix.get()) == 280 &&
          pixGetHeight(pix.get()) == 280);
    for (int y = 0; y < 280; ++y) {
        for (int x = 0; x < 280; ++x) {
            unsigned int value{};
            check(!pixGetPixel(pix.get(), x, y, &value));
            bool inside = x >= 103 && x < 176 && y >= 121 && y < 158;
            check(value == (inside ? 0u : 255u));
        }
    }
    auto wide = jev::prepare_image(fixture(1946, 51));
    check(wide.width == 1568 && wide.height == 280);
    auto tall = jev::prepare_image(fixture(1000, 2000));
    check(tall.width == 784 && tall.height == 1568);
    for (bool jpeg : {false, true}) {
        auto valid = fixture(280, 1568, jpeg);
        check(jev::prepare_image(valid).bytes == valid);
    }
}

void storage() {
    auto db = sqlite3_open(":memory:");
    check(
        sqlite3_exec(
            db,
            "CREATE TABLE lines(id INTEGER PRIMARY KEY,status TEXT,updated_at "
            "TEXT); INSERT INTO lines VALUES(1,'processing',NULL)") ==
        SQLITE_OK);
    auto *raw = db.get();
    jev::Store store(std::move(db));
    store.initialize();
    store.initialize();
    auto count = [raw](const char *sql) {
        auto stmt = sqlite3_prepare_v2(raw, std::string_view(sql));
        check(sqlite3_step(stmt) == SQLITE_ROW);
        return sqlite3_column_int(stmt, 0);
    };
    jev::Attempt attempt{1, "offline", "audit", "pending", "crop"};
    auto result = jev::classify(answer("0.987654321", "0.012345678", "0"));
    check(!store.record(attempt, "fixture", result));
    attempt.mode = "apply";
    check(!store.record(attempt, "fixture", std::nullopt, "transport"));
    rejects(
        [&] { store.record(attempt, "fixture", jev::Assessment{1.01, 0, 0}); });
    check(count("SELECT count(*) FROM lines WHERE status='processing'") == 1);
    check(store.record(attempt, "fixture", result));
    rejects([&] { store.record(attempt, "fixture", result); });
    check(count("SELECT count(*) FROM lines WHERE status='skipped'") == 1);
    check(
        count("SELECT count(*) FROM jev_evaluations WHERE transport_version=2 "
              "AND preprocessing_version=2 AND questionnaire_version=1") == 3);
    check(
        count("SELECT count(*) FROM jev_evaluations WHERE "
              "destroyed_probability=0.987654321 AND "
              "recoverable_probability=0.012345678 AND multiple_probability=0 "
              "AND would_skip=1 AND applied=(mode='apply')") == 2);
    check(count("SELECT count(*) FROM jev_evaluations WHERE "
                "error_code='transport' AND destroyed_probability IS NULL AND "
                "would_skip IS NULL AND applied=0") == 1);
    check(sqlite3_exec(raw, "DELETE FROM lines", nullptr, nullptr, nullptr) ==
          SQLITE_OK);
    check(count("SELECT count(*) FROM jev_evaluations") == 0);
}

void retries() {
    using namespace std::chrono_literals;
    for (int status : {408, 409, 429, 500, 502, 503, 504}) {
        check(jev::retryable_status(status));
    }
    for (int status : {200, 400, 401, 402, 403, 404, 413, 422}) {
        check(!jev::retryable_status(status));
    }
    HttpResponse response;
    response.status = 429;
    check(jev::retry_delay(response, 0) == 1s &&
          jev::retry_delay(response, 1) == 2s);
    response.headers["retry-after"] = "bad";
    check(jev::retry_delay(response, 2) == 4s);
    response.headers["retry-after"] = "7";
    check(jev::retry_delay(response, 0) == 7s);
    response.headers["retry-after"] = "Wed, 21 Oct 2015 07:28:00 GMT";
    check(jev::retry_delay(response, 3) <= 1s);
    response.headers["retry-after"] = "0";
    jev::RetryPolicy retry;
    int attempts = 0;
    auto recovered = retry.request([&] {
        if (++attempts == 3) {
            response.status = 200;
        }
        return response;
    });
    check(attempts == 3 && recovered.status == 200);
    attempts = 0;
    response.status = 503;
    auto exhausted = jev::RetryPolicy(1).request([&] {
        ++attempts;
        return response;
    });
    check(attempts == 2 && exhausted.status == 503);
    attempts = 0;
    jev::RetryPolicy(0).request([&] {
        ++attempts;
        return response;
    });
    check(attempts == 1);
    response.status = 400;
    retry.request([&] {
        ++attempts;
        return response;
    });
    check(attempts == 2);
    response.status = 429;
    response.headers["retry-after"] = "301";
    rejects([&] { retry.request([&] { return response; }); });
}

void batch() {
    auto db = sqlite3_open(":memory:");
    check(sqlite3_exec(db, R"(
      CREATE TABLE lines(id INTEGER PRIMARY KEY,status TEXT,updated_at TEXT,line_image BLOB);
      INSERT INTO lines VALUES (1,'inferred',NULL,x'410042'),(2,'pending',NULL,x'43'),
        (3,'pending',NULL,x'44'),(4,'pending',NULL,x'45'),(5,'processing',NULL,x'46'),
        (6,'pending',NULL,NULL),(7,'pending',NULL,x'');
    )") == SQLITE_OK);
    auto *raw = db.get();
    jev::Store store(std::move(db));
    store.initialize();
    check(store.read_line(1)->image == std::string("A\0B", 3));
    rejects([&] { store.read_line(6); });
    check(!store.read_line(8));
    auto img = fixture(906, 41);
    auto update =
        sqlite3_prepare_v2(raw, "UPDATE lines SET line_image=? WHERE id<=4");
    check(sqlite3_bind_blob(update, 1, std::span(img)) == SQLITE_OK);
    check(sqlite3_step(update) == SQLITE_DONE);
    std::set<std::int64_t> ids;
    auto report = [&](const jev::Line &line, const auto &, auto) {
        check(ids.insert(line.id).second);
    };
    std::atomic<int> calls = 0;
    auto send = [&](const jev::PreparedImage &image) {
        check(image.width == 906 && image.height == 280);
        ++calls;
        return jev::Assessment{1, 0, 0};
    };
    jev::Batch options{3, 4, "offline", {}, true};
    check(jev::run_batch(store, options, send, report));
    check(calls == 0 && ids.size() == 3);
    ids.clear();
    check(sqlite3_exec(raw, R"(
        CREATE TABLE line_versions(id INTEGER PRIMARY KEY, line_id INTEGER, model TEXT,
            text_hash TEXT, is_current INTEGER, updated_at TEXT);
        INSERT INTO line_versions VALUES
            (1,1,'a','x',1,'1'),(2,1,'b','x',1,'1'),
            (3,2,'a','x',1,'1'),(4,2,'b','y',1,'1'),
            (5,3,'a','x',1,'1'),(6,3,'b','y',1,'1'),(7,3,'c','z',1,'1'),
            (8,3,'c','x',1,'0'),(9,3,'d','y',0,'2'),
            (10,4,'a','x',1,'1'),
            (11,6,'a','x',1,'1'),(12,6,'b','y',1,'1'),(13,6,'c','z',1,'1'),(14,6,'d','w',1,'1');
    )",
                       nullptr, nullptr, nullptr) == SQLITE_OK);
    std::vector<std::int64_t> order;
    auto preview = [&](const jev::Line &line, const auto &, auto) {
        order.push_back(line.id);
        if (line.id == 3 && !options.by_id) {
            check(line.votes && line.votes->models == 3 &&
                  line.votes->strongest == 1 && line.votes->variants == 3);
        }
    };
    check(jev::run_batch(store, options, send, preview));
    check(calls == 0 && order == std::vector<std::int64_t>{3, 2, 1});
    order.clear();
    options.by_id = true;
    check(jev::run_batch(store, options, send, preview));
    check(order == std::vector<std::int64_t>{1, 2, 3});
    options.by_id = false;
    options.preview = false;
    options.jobs = 1;
    auto unauthorized = [](const jev::PreparedImage &) -> jev::Assessment {
        throw std::runtime_error("http_401");
    };
    check(!jev::run_batch(store, options, unauthorized, report));
    check(ids == std::set<std::int64_t>{3});
    ids.clear();
    auto fail = [](const jev::PreparedImage &) -> jev::Assessment {
        throw std::runtime_error("http_429");
    };
    check(!jev::run_batch(store, options, fail, report));
    check(ids == std::set<std::int64_t>{1, 2, 3});
    ids.clear();
    options.jobs = 4;
    check(jev::run_batch(store, options, send, report));
    check(calls == 3 && ids == std::set<std::int64_t>{1, 2, 3});
    check(jev::run_batch(store, options, send, report));
    check(jev::run_batch(store, options, send, report));
    check(calls == 4 && ids.size() == 4);
    auto sent = sqlite3_prepare_v2(
        raw, "SELECT count(*) FROM jev_evaluations WHERE source_width=906 AND "
             "source_height=41 AND sent_width=906 AND sent_height=280 AND "
             "source_sha256<>image_sha256");
    check(sqlite3_step(sent) == SQLITE_ROW && sqlite3_column_int(sent, 0) == 8);
    check(sqlite3_step(sent) == SQLITE_DONE);
    check(store.read_line(1)->status == "inferred" &&
          store.read_line(2)->status == "pending");
    check(sqlite3_exec(
              raw,
              "UPDATE jev_evaluations SET transport_version=1 WHERE line_id=2",
              nullptr, nullptr, nullptr) == SQLITE_OK);
    check(store.read_pending(0)->id == 2);
    check(sqlite3_exec(raw,
                       "UPDATE jev_evaluations SET preprocessing_version=1 "
                       "WHERE line_id=3",
                       nullptr, nullptr, nullptr) == SQLITE_OK);
    check(store.read_pending(2)->id == 3);
    check(sqlite3_exec(raw,
                       "UPDATE jev_evaluations SET questionnaire_version=0 "
                       "WHERE line_id=1",
                       nullptr, nullptr, nullptr) == SQLITE_OK);
    check(store.read_pending(0)->id == 1);
}

void cli() {
    auto parse = [](std::initializer_list<std::string_view> args) {
        auto opts = argparse::parse<jev::Options>(args, {.completion = false});
        if (!opts) {
            throw std::invalid_argument(opts.error().to_string());
        }
        opts->validate();
        return std::move(*opts);
    };
    auto batch = parse({"jev.cpp", "--evaluate", "--pending", "--limit=20",
                        "--jobs", "3", "--dry-run"});
    check(batch.batch_limit() == 20 && **batch.jobs == 3 && batch.dry_run);
    check(parse({"jev.cpp", "--payload", "--line-id", "39980"}).selected_id() ==
          39980);
    auto worker = parse({"jev.cpp", "--evaluate", "--store", "ocr.db", "42",
                         "run-1", "apply", "pending", "crop"});
    check(**worker.id == 42 && **worker.mode == "apply" &&
          **worker.source == "crop");
    auto invalid = [&](std::initializer_list<std::string_view> args) {
        try {
            parse(args);
        } catch (const std::invalid_argument &) {
            return;
        }
        throw std::runtime_error("CLI aceitou argumentos inválidos");
    };
    check(*parse({"jev.cpp", "--evaluate", "--debug-response"}).debug_response);
    invalid(
        {"jev.cpp", "--evaluate", "--pending", "--all", "--debug-response"});
    invalid({"jev.cpp", "--evaluate", "--pending", "--limit", "2", "--order",
             "unknown"});
    invalid({"jev.cpp", "--evaluate", "--line-id", "1", "--order", "id"});
    check(
        **parse({"jev.cpp", "--evaluate", "--max-retries", "0"}).max_retries ==
        0);
    invalid({"jev.cpp", "--evaluate", "--max-retries", "11"});
    invalid({"jev.cpp", "--replay", "--max-retries", "1"});
    invalid({"jev.cpp", "--payload", "--evaluate"});
    invalid({"jev.cpp", "--evaluate", "--pending"});
    invalid({"jev.cpp", "--evaluate", "--pending", "--limit", "1", "--all"});
    invalid(
        {"jev.cpp", "--evaluate", "--pending", "--limit", "1", "--limit", "2"});
    invalid({"jev.cpp", "--evaluate", "--pending", "--all", "--jobs", "0"});
    invalid({"jev.cpp", "--evaluate", "--line-id", "1", "--line-id", "2"});
    invalid({"jev.cpp", "--evaluate", "--store", "ocr.db", "42"});
    invalid({"jev.cpp", "--replay", "--db", "ocr.db"});
}

int main() {
    retries();
    images();
    cli();
    batch();
    storage();
    const auto old =
        R"({"answers":{"destroyed":{"probability":1},"recoverable":{"probability":0},"multiple":{"probability":0}}})";
    rejects([&] { jev::classify(old); });
    check(jev::classify(old, true).skip());
    auto wrong = answer("1", "0", "0");
    wrong.replace(wrong.find("noul"), 4, "boolean");
    rejects([&] { jev::classify(wrong); });
    check(jev::classify(answer("0.98", "0.02", "0.02")).skip());
    for (auto body : {answer("0.97", "0", "0"), answer("1", "0.03", "0"),
                      answer("1", "0", "0.9")}) {
        check(!jev::classify(body).skip());
    }
    for (auto bad : {"true", "null", "-1", "1.001", "NaN", "\"1\"", "1e999"}) {
        rejects([&] { jev::classify(answer(bad, "0", "0")); });
    }
    for (auto bad :
         {"{}", "not json", R"({"answers":{}})", R"({"answers":42})"}) {
        rejects([&] { jev::classify(bad); });
    }
    auto good = answer("1", "0", "0");
    rejects([&] { jev::classify(good + " garbage"); });
    rejects([&] { jev::classify("{\"answers\":{}," + good.substr(1)); });
    rejects([] { jev::make_payload("bad"); });
    auto png = jev::make_payload(fixture(906, 41));
    auto jpg = jev::make_payload(fixture(280, 280, true));
    check(png.contains(R"("type":"noul")") && !png.contains("boolean"));
    check(png.contains("iVBOR") && png.contains(R"("format":"png")"));
    check(jpg.contains("/9j/") && jpg.contains(R"("format":"jpg")"));
    for (auto field :
         {"destroyed", "recoverable", "multiple", "[ocr-line-asset]"}) {
        check(png.contains(field));
    }
    std::println("JEV offline: ok");
}
