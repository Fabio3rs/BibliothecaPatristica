#!/usr/bin/env -S cxx_execute --package=openssl --package=tiktokencxx --package=libpcre2-8

import std;
import nlohmann_json;
import pdfocr.ocr.kg_contract;
import pdfocr.ocr.kg_spans;
import pdfocr.ocr.kg_store;
import pdfocr.ocr.kg_work;
import pdfocr.ocr.kg_provider;
import pdfocr.ocr.kg_expansion;
import pdfocr.ocr.kg_scope;
import pdfocr.ocr.kg_scope_metrics;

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
                    std::format("kg-scope-{}", std::random_device{}());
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
    auto payload =
        parse_json(req.at("body").at("messages")[1].at("content").get<S>());
    auto target = payload.at("target");
    const auto &blocks = payload.at("blocks");
    auto it = std::ranges::find_if(blocks, [&](const J &b) {
        return target == "all" || b.at("section") == target;
    });
    check(it != blocks.end(), "Alvo ausente");
    answer["evidence"][0]["locator"] = it->at("id");
    J env;
    env["choices"][0]["finish_reason"] = "stop";
    env["choices"][0]["message"]["content"] = answer.dump();
    env["usage"] = {{"prompt_tokens", 12000},
                    {"prompt_tokens_details", {{"cached_tokens", 5000}}},
                    {"completion_tokens", 300}};
    if (target == "s2") {
        auto bad = answer;
        bad["evidence"][0]["locator"] = blocks.front().at("id");
        env["choices"][0]["message"]["content"] = bad.dump();
        check(decode(req, env.dump()).at("status") == "review",
              "Evidência apenas externa");
        env["choices"][0]["message"]["content"] = answer.dump();
    }
    return decode(req, env.dump());
}
void intervals() {
    J blocks = J::array({J{{"id", "b@3"}, {"text", "aébcdef"}}});
    J r;
    r["extraction"]["arguments"] = J::array();
    for (auto [start, end] : {std::pair{4, 7}, std::pair{6, 9}}) {
        r["validation"]["evidence_matches"].push_back(
            {{"accepted", true},
             {"method", "exact"},
             {"locator", "b@3"},
             {"evidence_id", std::to_string(start)},
             {"prepared_block",
              {{"locator", "b"}, {"start_byte", start}, {"end_byte", end}}}});
    }
    auto profile = scope_profile(blocks, r);
    check(profile.at("covered_bytes") == 5 &&
              profile.at("covered_codepoints") == 4 &&
              profile.at("longest_gap_bytes") == 2 &&
              profile.at("ranges").size() == 1,
          "União UTF-8");
    r["validation"]["evidence_matches"][0]["prepared_block"]["start_byte"] = 2;
    reject([&] { scope_profile(blocks, r); });
}
} // namespace
int main() try {
    intervals();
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
        return run_scope(
            manifest, [&](std::size_t) { return xml; }, o, 2000, fake);
    };
    o.start_span = 50;
    reject(run);
    o.start_span = 0;
    o.database = (fixture.path / "test.db").string();
    o.execute = true;
    o.limit = 2;
    auto first = run();
    check(calls == 2 &&
              first.at("cases").at("B1").at("cached_tokens") == 5000 &&
              compare_scope(first).at("pairs").size() == 1,
          "Limite");
    o.limit = 0;
    auto result = run();
    auto pairs = compare_scope(result).at("pairs");
    check(calls == 13 && result.at("cached") == 2 && pairs.size() == 12,
          "Cache");
    check(pairs[0].at("retention") == 1 && pairs[0].at("jaccard") == 1 &&
              pairs[0].at("meets_experimental_thresholds") == true,
          "Pares iguais");
    check(pairs[4].at("other") == "C1" && pairs[4].at("retention") == 0,
          "Unidade sem evidência");
    auto &p = result["cases"]["B1"]["profiles"]["1"];
    p["ranges"] = J::array({J::array({1, 14})});
    check(compare_scope(result).at("pairs")[0].at("intersection_bytes") == 12,
          "Interseção parcial");
    p["covered_bytes"] = 1;
    reject([&] { compare_scope(result); });
    std::println("kg-scope OK");
} catch (const std::exception &e) {
    std::println(stderr, "kg-scope test: {}", e.what());
    return 1;
}
