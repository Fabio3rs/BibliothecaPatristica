#!/usr/bin/env -S cxx_execute --package=openssl --package=tiktokencxx --package=libpcre2-8

import std;
import nlohmann_json;
import pdfocr.ocr.kg_contract;
import pdfocr.ocr.kg_provider;
import pdfocr.ocr.kg_work;
import pdfocr.ocr.kg_spans;
import pdfocr.ocr.kg_mix;

namespace {
using namespace pdfocr::ocr::kg;
using J = nlohmann::json;
using S = std::string;
void check(bool ok, const S &name) {
    if (!ok) {
        throw std::runtime_error(name);
    }
}
void reject(const std::function<void()> &fn, const S &name) {
    try {
        fn();
    } catch (const std::invalid_argument &) {
        return;
    }
    throw std::runtime_error(name);
}
} // namespace

int main() try {
    const S xml =
        R"xml(<pagina><bloco>Epistola ad Lucam (circa an. 359).</bloco><bloco>Ἀρχή. Roma.</bloco><bloco>Finis.</bloco></pagina>)xml";
    auto read = [&](std::size_t) { return xml; };
    auto manifest = parse_json(
        R"({"schema_version":"kg-work-manifest-v1","basis":"kg-ocr-model-text-1","volume":"PG001","work_key":"demo","spans":[]})");
    int i = 0;
    for (auto block : work_blocks(xml)) {
        block.erase("text");
        block["page"] = 1u;
        block["section"] = "s" + std::to_string(++i);
        manifest["spans"].push_back(block);
    }
    auto catalog =
        parse_json(R"({"work_key":"demo","volume":"PG001","author":null})");
    auto hints = parse_json(
        R"({"work_key":"demo","sections":{"s1":{"who":"ad Lucam"},"s2":{"where":"Roma"}}})");
    auto run = [&](int window) {
        return plan_mixes(manifest, read, catalog, hints, window, 100, 10, 200,
                          500);
    };
    auto plans = run(8000);
    const auto &strategies = plans.at("strategies");
    auto grouped = strategies.at("grouped").at("calls").at(0);
    auto combined = grouped.at("manifest");
    check(combined.at("spans") == manifest.at("spans") &&
              grouped.at("sections").size() == 3,
          "Agrupamento e ordem");
    check(strategies.at("whole").at("calls")[0].at("manifest") == manifest,
          "Controle original");
    check(strategies.at("context").at("count") == 3 &&
              strategies.at("isolated").at("count") == 3,
          "Individuais");
    const auto &cues = combined.at("reading_context").at("sections");
    check(cues.at("s1").size() == 2 && cues.at("s3").empty(),
          "Data e ausência de dados");
    ProviderConfig config{.provider = "openai", .model = "gpt-5.4"};
    auto request = prepare_work(config, combined, read, "s2", true, "dry_run");
    auto user = parse_json(request.at("request")
                               .at("body")
                               .at("messages")[1]
                               .at("content")
                               .get<S>());
    check(user.at("blocks").size() == 1 &&
              user.at("reading_context").at("sections").size() == 1 &&
              !user.dump().contains("Lucam"),
          "Contexto isolado");
    auto bad = combined;
    bad["reading_context"]["sections"]["s2"][0]["quote"] = "Lucam";
    reject([&] { prepare_work(config, bad, read, "all", false, "dry_run"); },
           "Pista de outra seção");
    auto tight = run(grouped.at("message_tokens").get<int>() + 109);
    check(tight.at("strategies").at("grouped").at("count") == 3 &&
              tight.at("strategies")
                  .at("whole_context")
                  .at("calls")[0]
                  .at("manifest")
                  .is_null(),
          "Limite e desagrupamento");
    hints["sections"]["s1"]["who"] = "Paulus";
    reject([&] { run(8000); }, "Pessoa sem apoio literal");
    std::println("kg-mix OK");
} catch (const std::exception &e) {
    std::println(stderr, "kg-mix test: {}", e.what());
    return 1;
}
