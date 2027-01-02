#!/usr/bin/env -S cxx_execute --package=openssl

import std;
import nlohmann_json;
import pdfocr.ocr.cache_digest;
import pdfocr.ocr.kg_store;

namespace {
using Json = nlohmann::json;
using namespace pdfocr::ocr;

void check(bool ok) {
    if (!ok) {
        throw std::runtime_error("Falha na regressão do histórico KG");
    }
}
template <typename Action> void rejects(Action action) {
    try {
        action();
    } catch (const std::exception &) {
        return;
    }
    throw std::runtime_error("Operação inválida aceita");
}

void verify() {
    kg::RunStore db(":memory:", true);
    Json request = {{"body", {{"model", "mock"}}}, {"provider", "ollama"}};
    Json run = {{"prompt",
                 {{"volume", "PG026"},
                  {"page", 72},
                  {"arm", "english"},
                  {"structured", true}}},
                {"mode", "execute"},
                {"request", request},
                {"request_sha256", sha256_hex(request.dump())}};
    Json result = {
        {"status", "review"}, {"valid", false}, {"raw_response", "λόγος"}};
    Json replay = run;
    replay["mode"] = "replay";
    check(db.reserve(run, "", false, 0));
    rejects([&] { db.reserve(run, "", true, 0); });
    rejects([&] { db.reserve(replay, "raw:a", false, 1); });
    check(db.reserve(run, "", false, 1));
    check(run.at("run_id") == 2);
    rejects([&] { db.finish(1, result); });
    db.fail(2);
    check(db.reserve(run, "", false, 0));
    db.finish(3, result);
    check(!db.reserve(run, "", false, 0) && run.at("cached") == true &&
          run.at("result") == result);
    check(db.record(3).at("result") == result);
    rejects([&] { db.record(2); });
    check(db.reserve(replay, "raw:a", false, 0));
    db.finish(4, result);
    check(!db.reserve(replay, "raw:a", false, 0));
    check(db.reserve(replay, "raw:b", false, 0));
    db.finish(5, result);
    check(db.reserve(run, "", true, 0));
    db.finish(6, {{"status", "valid"}, {"valid", true}});
    check(!db.reserve(run, "", false, 0) && run.at("run_id") == 6);
    std::ostringstream rows;
    db.compare(rows, "PG026", 73);
    check(rows.str().empty());
    db.compare(rows, "PG026", 72);
    std::istringstream in(rows.str());
    for (const char *status :
         {"interrupted", "failed", "review", "review", "review", "valid"}) {
        std::string line;
        check(bool(std::getline(in, line)));
        const Json item = Json::parse(line);
        check(item.at("status") == status && item.at("structured") == true &&
              item.at("model") == "mock" && !item.contains("raw_response"));
    }
    check(in.peek() == std::char_traits<char>::eof());

    run["prompt"] = {{"kind", "kg-discovery-judge-v1"},
                     {"parent_sha256", "original"}, {"work", "PL010"}};
    check(db.reserve(run, "", false, 0));
    db.finish(7, {{"status", "valid"}, {"valid", true}});
    run["prompt"]["parent_sha256"] = "cached";
    check(db.reserve(run, "", false, 0));
    db.finish(8, result);
    run["prompt"].erase("parent_sha256");
    auto legacy = db.lookup_legacy_discovery_judge(run);
    check(legacy && legacy->at("run_id") == 7);
    run["prompt"]["work"] = "PL011";
    check(!db.lookup_legacy_discovery_judge(run));
    run["prompt"]["work"] = "PL010";
    run["request"]["body"]["model"] = "other";
    rejects([&] { db.lookup_legacy_discovery_judge(run); });
    run["request_sha256"] = sha256_hex(run["request"].dump());
    check(!db.lookup_legacy_discovery_judge(run));
}
} // namespace
int main() try {
    verify();
    std::println("kg-store OK");
    return 0;
} catch (const std::exception &e) {
    std::println(stderr, "kg-store: {}", e.what());
    return 1;
}
