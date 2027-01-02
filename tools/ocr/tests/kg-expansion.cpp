#!/usr/bin/env -S cxx_execute --package=openssl --package=tiktokencxx --package=libpcre2-8

import std;
import nlohmann_json;
import pdfocr.ocr.kg_contract;
import pdfocr.ocr.kg_spans;
import pdfocr.ocr.kg_store;
import pdfocr.ocr.kg_work;
import pdfocr.ocr.kg_provider;
import pdfocr.ocr.kg_expansion;

namespace {
using namespace pdfocr::ocr::kg;
using J = nlohmann::json;
using S = std::string;
namespace fs = std::filesystem;
void check(bool ok, const S &label) {
    if (!ok) {
        throw std::runtime_error(label);
    }
}
void reject(auto fn) {
    try {
        fn();
    } catch (const std::invalid_argument &) {
        return;
    }
    throw std::runtime_error("Aceitou entrada inválida");
}
struct Fixture {
    fs::path path = fs::temp_directory_path() /
                    std::format("kg-expansion-{}", std::random_device{}());
    Fixture() { check(fs::create_directory(path), "Diretório"); }
    ~Fixture() {
        std::error_code ec;
        fs::remove_all(path, ec);
    }
};
int calls = 0;
J fake(const ProviderConfig &, const J &req, const ChatDecoder &decode) {
    ++calls;
    auto answer = parse_json(
        R"({"schema_version":"kg-work-v1","concepts":[{"id":"c","label":"Tema","meaning":"Sentido","salience":"primary","evidence_ids":["e"]}],"arguments":[{"id":"a","text":"Tese","speaker":"unknown","stance":"uncertain","concept_ids":["c"],"evidence_ids":["e"]}],"evidence":[{"id":"e","source":"ocr_block","locator":"","quote":"contra contra"}],"warnings":[]})");
    answer["evidence"][0]["locator"] = "PG001:p1:b1@0";
    if (calls == 3) {
        answer["warnings"].push_back(
            {{"code", "COVERAGE_LIMIT"}, {"message", "Parcial"}});
    }
    J env;
    auto &choice = env["choices"][0];
    choice["finish_reason"] = calls != 2 ? "stop" : "length";
    choice["message"]["content"] =
        calls != 2 ? answer.dump() : "{\"concepts\":[";
    env["usage"] = {{"prompt_tokens", 10000},
                    {"completion_tokens", calls == 1 ? 500 : 128000}};
    if (calls == 1) {
        env["usage"]["completion_tokens_details"]["reasoning_tokens"] = 200;
    }
    return decode(req, env.dump());
}
} // namespace
int main() try {
    Fixture fixture;
    S xml = "<pagina><bloco>contra contra";
    for (int i = 0; i < 490; ++i) {
        xml += " a";
    }
    xml += "</bloco></pagina>";
    auto block = work_blocks(xml).at(0);
    block["start_byte"] = 0u;
    block["end_byte"] = block.at("text").get<S>().size();
    block.erase("text");
    block["section"] = "s1";
    auto manifest = parse_json(
        R"({"schema_version":"kg-work-manifest-v1","basis":"kg-ocr-model-text-1","volume":"PG001","work_key":"demo","spans":[]})");
    for (unsigned p = 1; p <= 66; ++p) {
        block["page"] = p;
        manifest["spans"].push_back(block);
    }
    ExpansionRun o;
    auto run = [&] {
        return run_expansion(
            manifest, [&](std::size_t) { return xml; }, o, fake);
    };
    o.start_span = 66;
    reject(run);
    o.start_span = 0;
    o.execute = true;
    reject(run);
    o.database = (fixture.path / "test.db").string();
    o.limit = 1;
    auto one = run();
    const auto &first = one.at("samples").at(0);
    check(calls == 1 && first.at("status") == "valid" &&
              first.at("reasoning_tokens") == 200 &&
              first.at("arguments") == 1 && first.at("visible_tokens") > 0 &&
              one.at("largest_valid_target_with_25pct_margin") == 8000,
          "Primeira execução");
    o.limit = 0;
    auto two = run();
    const auto &second = two.at("samples").at(1);
    check(calls == 2 && two.at("cached") == 1 &&
              second.at("truncated") == true &&
              second.at("visible_bytes") == 13 &&
              second.at("reasoning_tokens").is_null() &&
              second.at("cap_fraction") == 1 && two.at("stopped") == true,
          "Truncamento");
    o.execute = false;
    auto replay = run();
    check(calls == 2 && replay.at("cached") == 2 &&
              replay.at("selected") == 0 &&
              replay.at("samples").at(2).at("status") == "pending",
          "Cache");
    check(replay.at("usage").at("completion_tokens") == 128500,
          "Consumo agregado");
    o.provider.model = "resume-fixture";
    auto clip = manifest;
    clip["spans"].get_ref<J::array_t &>().resize(
        first.at("end_span_exclusive").get<std::size_t>());
    auto pending = prepare_work(
        o.provider, clip, [&](std::size_t) { return xml; }, "all", false,
        "execute");
    {
        RunStore db(o.database, true);
        check(db.reserve(pending, "", false, 0), "Reserva");
    }
    o.execute = true;
    o.resume = pending.at("run_id").get<std::int64_t>();
    auto resumed = run();
    check(calls == 3 &&
              resumed.at("samples").at(0).at("coverage_limit") == true &&
              resumed.at("largest_valid_target_with_25pct_margin").is_null(),
          "Retomada com omissão");
    reject(run);
    std::println("kg-expansion OK");
} catch (const std::exception &e) {
    std::println(stderr, "kg-expansion test: {}", e.what());
    return 1;
}
