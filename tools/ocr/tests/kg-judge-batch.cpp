#!/usr/bin/env -S cxx_execute --package=openssl

import std;
import nlohmann_json;
import pdfocr.ocr.cache_digest;
import pdfocr.ocr.kg_provider;
import pdfocr.ocr.kg_judge;
import pdfocr.ocr.kg_store;
import pdfocr.ocr.kg_batch;
import pdfocr.ocr.kg_evaluation;

namespace {
using Json = nlohmann::json;
using namespace pdfocr::ocr;
using namespace pdfocr::ocr::kg;

void check(bool ok, std::string_view what) {
    if (!ok) {
        throw std::runtime_error(std::string(what));
    }
}

std::string envelope(const Json &content) {
    return Json{{"done", true},
                {"eval_count", 12},
                {"message", {{"content", content.dump()}}}}
        .dump();
}

void populate(RunStore &db) {
    const auto candidate = Json::parse(R"({
        "schema_version":"kg-navigation-v1",
        "concepts":[{"id":"c","label":"Verbo","meaning":"Palavra","salience":"primary","evidence_ids":["e"]}],
        "arguments":[{"id":"a","text":"O texto menciona o Verbo","concept_ids":["c"],"evidence_ids":["e"]}],
        "evidence":[{"id":"e","source":"ocr_block","locator":"b1","quote":"λόγος"}],
        "warnings":[]})");
    Json req = Json::parse(
        R"({"provider":"ollama","url":"local","body":{"model":"extractor","messages":[{},{}]}})");
    req["body"]["messages"][1]["content"] =
        R"({"ocr":{"blocks":[{"id":"b1","text":"Verbum (λόγος) erat."}]}})";
    db.enqueue("pages", [&](const JobSink &sink) {
        for (int page : {1, 2}) {
            Json prompt = {{"source_sha256", sha256_hex("source")},
                           {"arm", "english"},
                           {"page", page},
                           {"volume", "PG026"},
                           {"algorithm", "test"},
                           {"structured", true}};
            sink({{"model", "extractor"}, {"key_env", "PRIVATE_KEY"}},
                 {{"request", req},
                  {"prompt", prompt},
                  {"mode", "execute"},
                  {"request_sha256", sha256_hex(req.dump())}});
        }
    });
    const auto job = db.claim("pages");
    db.finish(job->at("run_id").get<std::int64_t>(),
              evaluate_provider(req, envelope(candidate)));
}

void verify() {
    RunStore db(":memory:", true);
    populate(db);
    Json plan = Json::parse(
        R"({"source_batch":"pages","judges":[{"model":"approve"},{"model":"critical"},{"model":"invalid"}]})");
    auto schedule = [&](const JobSink &sink) {
        plan_judgments(db, plan, sink);
    };
    db.enqueue("reviews", schedule);
    Json answer = Json::parse(R"({
        "schema_version":"kg-judge-v1",
        "items":[
            {"id":"c","support":"supported","relevance":"central","evidence_ids":["e"],"reason":"Verbum."},
            {"id":"a","support":"supported","relevance":"secondary","evidence_ids":["e"],"reason":"Consta no bloco."}],
        "links":[{"argument_id":"a","concept_id":"c","support":"supported","reason":"Refere-se ao Verbo."}]})");
    std::atomic<int> calls = 0;
    BatchSender send = [&](const ProviderConfig &config, const Json &request) {
        ++calls;
        auto body = answer;
        if (config.model == "critical") {
            body["links"][0]["support"] = "contradicted";
        } else if (config.model == "invalid") {
            body["items"].clear();
        }
        return evaluate_judgment(request, envelope(body));
    };
    std::ostringstream output;
    check(run_batch(db, "reviews", 2, 1, output, send) == 0 && calls == 1,
          "limite");
    check(run_batch(db, "reviews", 2, 0, output, send) == 1 && calls == 3,
          "retomada");
    db.enqueue("copy", schedule);
    check(run_batch(db, "copy", 2, 0, output, send) == 1 && calls == 3,
          "cache");
    check(!output.str().contains("PRIVATE_KEY"), "metadados privados");
    for (const std::string batch : {"reviews", "copy"}) {
        Evaluation eval;
        db.evaluation_rows(batch, [&](const Json &row) { eval.add(row); });
        std::ostringstream text;
        eval.write(text, batch);
        std::istringstream rows(text.str());
        std::string line;
        int count = 0;
        while (std::getline(rows, line)) {
            ++count;
            const auto row = Json::parse(line);
            check(row.at("configuration").at("arm") == "english" &&
                      row.at("configuration").at("model") == "extractor",
                  "origem");
            check(row.at("completion_tokens").at("samples") ==
                      (batch == "copy" ? 0 : 1),
                  "tokens");
            const auto &model = row.at("judge").at("model");
            if (model == "invalid") {
                check(row.at("eligible_judgments") == 0 &&
                          row.at("approved_fraction").is_null(),
                      "parecer incompleto");
            } else {
                check(row.at("eligible_judgments") == 1 &&
                          row.at("approved") == int(model == "approve"),
                      "aprovação");
                check(row.at("items").at("total") == 2 &&
                          row.at("links").at("supported_fraction") ==
                              int(model == "approve"),
                      "vínculos");
            }
        }
        check(count == 3, "quantidade de revisores");
    }
    plan["source_batch"] = "reviews";
    try {
        db.enqueue("invalid", schedule);
    } catch (const std::invalid_argument &) {
        return;
    }
    throw std::runtime_error("Lote de pareceres aceito como origem");
}
} // namespace
int main() try {
    verify();
    std::println("kg-judge-batch OK");
    return 0;
} catch (const std::exception &e) {
    std::println(stderr, "kg-judge-batch: {}", e.what());
    return 1;
}
