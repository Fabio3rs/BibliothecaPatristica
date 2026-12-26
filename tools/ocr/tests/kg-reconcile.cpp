#!/usr/bin/env -S cxx_execute --package=openssl

import std;
import nlohmann_json;
import pdfocr.ocr.cache_digest;
import pdfocr.ocr.kg_contract;
import pdfocr.ocr.kg_provider;
import pdfocr.ocr.kg_work;
import pdfocr.ocr.kg_spans;
import pdfocr.ocr.kg_reconcile;

namespace {
using namespace pdfocr::ocr::kg;
using J = nlohmann::json;
using S = std::string;
void check(bool ok, const S &name) {
    if (!ok) {
        throw std::runtime_error(name);
    }
}
void reject(const J &r) {
    try {
        reconcile_work(r);
    } catch (const std::invalid_argument &) {
        return;
    }
    throw std::runtime_error("Registro inválido aceito");
}
} // namespace

int main() try {
    const S xml =
        "<pagina><bloco>Fides vera. Deus est.</bloco><bloco>Verbum\n    "
        "æternum. Deus\n est.</bloco><bloco>Alius auctor.</bloco></pagina>";
    auto manifest = parse_json(
        R"({"schema_version":"kg-work-manifest-v1","basis":"kg-ocr-model-text-1","volume":"PG001","work_key":"demo","spans":[]})");
    auto blocks = work_blocks(xml);
    for (auto &block : blocks) {
        block["page"] = 1u;
        block["section"] = block.at("block_id") == "b3" ? "s2" : "s1";
        block.erase("text");
        manifest["spans"].push_back(block);
    }
    const ProviderConfig config{.provider = "openai", .model = "fixture"};
    auto record = prepare_work(
        config, manifest, [&](std::size_t) { return xml; }, "s1", false,
        "replay");
    record["run_id"] = 5;
    auto answer = parse_json(
        R"({"schema_version":"kg-work-v1","concepts":[{"id":"c","label":"Fé","meaning":"Sentido","salience":"primary","evidence_ids":["e"]}],"arguments":[],"evidence":[{"id":"e","source":"ocr_block","locator":"PG001:p1:b1@0","quote":"Verbum æternum"}],"warnings":[]})");
    auto run = [&](const S &quote, const S &locator = "PG001:p1:b1@0",
                   const S &reason = "stop") {
        answer["evidence"][0]["quote"] = quote;
        answer["evidence"][0]["locator"] = locator;
        J envelope;
        envelope["choices"][0]["message"]["content"] = answer.dump();
        envelope["choices"][0]["finish_reason"] = reason;
        record["result"] = evaluate_work(record.at("request"), envelope.dump());
        return record;
    };
    const auto input = run("Verbum æternum");
    const auto fixed = reconcile_work(input);
    check(fixed.at("validation").at("valid") == true &&
              fixed.at("changes")[0].at("action") == "locator_and_whitespace",
          "correção conjunta");
    check(input.at("result").at("extraction") == answer &&
              fixed.at("changes")[0].at("before") == answer.at("evidence")[0],
          "original");
    check(fixed.at("extraction").at("evidence")[0].at("quote") ==
              "Verbum\n    æternum",
          "literal");
    check(reconcile_work(run("Fides vera.", "PG001:p1:b2@0"))
                  .at("changes")[0]
                  .at("action") == "locator",
          "bloco");
    check(reconcile_work(run("Verbum æternum", "PG001:p1:b2@0"))
                  .at("changes")[0]
                  .at("action") == "whitespace",
          "espaços");
    check(reconcile_work(run("Fides vera.")).at("changes").empty(),
          "preservar exata");
    for (const auto &bad :
         {run("Alius auctor."), run("Deus est.", "PG001:p1:b3@0"),
          run("FIDES VERA."), run("Fides vera.", "PG001:p2:b1@0"),
          run("Inexistente")}) {
        const auto out = reconcile_work(bad);
        check(out.at("changes").empty() &&
                  out.at("validation").at("valid") == false &&
                  out.at("summary").at("pending") == J::array({"e"}),
              "revisão");
    }
    reject(run("Fides vera.", "PG001:p1:b1@0", "length"));
    auto invalid = input;
    invalid["request_sha256"] = "alterado";
    reject(invalid);
    invalid = input;
    invalid["result"]["extraction"]["evidence"][0]["quote"] = "alterado";
    reject(invalid);
    std::println("kg-reconcile OK");
} catch (const std::exception &e) {
    std::println(stderr, "kg-reconcile test: {}", e.what());
    return 1;
}
