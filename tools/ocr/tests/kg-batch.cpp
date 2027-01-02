#!/usr/bin/env -S cxx_execute --package=openssl

import std;
import nlohmann_json;
import pdfocr.ocr.cache_digest;
import pdfocr.ocr.kg_store;
import pdfocr.ocr.kg_provider;
import pdfocr.ocr.kg_batch;

namespace {
using namespace pdfocr::ocr;
using namespace pdfocr::ocr::kg;
using Json = nlohmann::json;

void check(bool ok) {
    if (!ok) {
        throw std::runtime_error("Falha na regressão do lote KG");
    }
}

void generate(const JobSink &sink) {
    for (int i = 0; i < 5; ++i) {
        Json req = {{"provider", "ollama"},
                    {"body", {{"model", "demo"}}},
                    {"index", i}};
        sink({{"model", "demo"}}, {{"mode", "execute"},
                                   {"request", req},
                                   {"request_sha256", sha256_hex(req.dump())},
                                   {"prompt", {{"page", i}}}});
    }
}

void verify() {
    RunStore db(":memory:", true);
    try {
        db.enqueue("demo", [](const JobSink &sink) {
            generate(sink);
            throw std::invalid_argument("Página inválida");
        });
        check(false);
    } catch (const std::invalid_argument &) {
    }
    db.enqueue("demo", generate);
    std::ostringstream output;
    std::atomic<int> calls = 0;
    std::binary_semaphore second(0);
    BatchSender send = [&](const ProviderConfig &, const Json &req) {
        const int call = ++calls;
        if (call == 1) {
            check(second.try_acquire_for(std::chrono::seconds(3)));
        } else if (call == 2) {
            second.release();
        }
        if (req.at("index") == 1 && calls <= 2) {
            throw std::runtime_error("Falha simulada");
        }
        const bool ok = req.at("index") != 3;
        return Json{{"status", ok ? "valid" : "review"}, {"valid", ok}};
    };
    check(run_batch(db, "demo", 2, 2, output, send) == 2 && calls == 2);
    db.requeue("demo", 0);
    check(run_batch(db, "demo", 2, 0, output, send) == 1 && calls == 6);
    check(run_batch(db, "demo", 1, 0, output, send) == 0 && calls == 6);
    db.enqueue("copy", generate);
    check(run_batch(db, "copy", 3, 0, output, send) == 1 && calls == 6);
    std::istringstream rows(output.str());
    std::string line;
    int cached = 0, lines = 0;
    while (std::getline(rows, line)) {
        ++lines;
        cached += Json::parse(line).at("cached").get<bool>();
    }
    check(lines == 11 && cached == 5);

    RunStore recovery(":memory:", true);
    recovery.enqueue("demo", generate);
    auto lost = recovery.claim("demo");
    check(lost && lost->at("run_id") == 1);
    recovery.requeue("demo", 1);
    check(run_batch(recovery, "demo", 1, 1, output, send) == 0 && calls == 7);
    check(recovery.record(2).at("prompt").at("page") == 0);
}
} // namespace
int main() try {
    verify();
    std::println("kg-batch OK");
    return 0;
} catch (const std::exception &e) {
    std::println(stderr, "kg-batch: {}", e.what());
    return 1;
}
