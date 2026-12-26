#!/usr/bin/env -S cxx_execute

import std;
import nlohmann_json;
import pdfocr.ocr.kg_contract;
import pdfocr.ocr.kg_evidence;
import pdfocr.ocr.kg_validation;

namespace {
using namespace pdfocr::ocr::kg;
using Json = nlohmann::json;
void check(bool ok, std::string_view label) {
    if (!ok) {
        throw std::runtime_error(std::string(label));
    }
}
void match_tests() {
    const std::string original =
        "Ἐν ἀρχῇ 𝛂 α\u0313\u0301. Deus ⁹⁷ est. Ver-\nbum erat. Idem. Idem.";
    auto payload = parse_json(
        R"({"ocr":{"blocks":[{"id":"b1"},{"id":"b2","text":"Aliud testimonium."}]},
        "v2":{"segments":[{"id":"s1","summary":"Um resumo."}]}})");
    payload["ocr"]["blocks"][0]["text"] = original;
    EvidenceIndex index(payload);
    auto find = [&](std::string quote) {
        return index.match({"e", Source::ocr_block, "b1", quote});
    };
    auto m = find("Ἐν ἀρχῇ");
    check(m["method"] == "exact" && m["accepted"] == true, "exata");
    m = find("𝛂 ἄ");
    check(m["method"] == "normalized", "grego NFC");
    const auto &s = m.at("candidates")[0].at("segments")[0];
    auto a = s.at("start_byte").get<std::size_t>(),
         b = s.at("end_byte").get<std::size_t>();
    check(original.substr(a, b - a) == "𝛂 α\u0313\u0301" &&
              s.at("matched_quote") == original.substr(a, b - a),
          "bytes NFD");
    check(find("α")["method"] == "not_found", "não cortar grafema");
    check(find("Verbum erat.")["method"] == "normalized", "hífen");
    check(find("Deus est.")["method"] == "note_marker", "nota");
    check(find("Idem.")["method"] == "ambiguous", "repetida");
    check(find("Idem.")["position_resolved"] == false, "posição ambígua");
    check(find("Aliud testimonium.")["locator_mismatch"] == true,
          "bloco divergente");
    check(find("Aliud testimonium.")["accepted"] == false,
          "revisar mudança de bloco");
    check(find("Um resumo.")["method"] == "not_found", "escopo OCR");
    check(index.match({"e", Source::summary_segment, "s1",
                       "Um resumo."})["accepted"] == true,
          "resumo");
    check(find("D\x01"
               "eus")["method"] == "invalid_unicode",
          "controle");
    check(find("falso")["accepted"] == false, "ausente");

    std::ifstream f("tests/fixtures/kg_discontinuous_quotes.json");
    Json fixture;
    f >> fixture;
    EvidenceIndex historic(fixture);
    for (const auto &item : fixture.at("cases")) {
        auto hit = historic.match({"e", Source::ocr_block, "b2",
                                   item.at("quote").get<std::string>()});
        check(hit["accepted"] == false, "revisão de omissão");
        if (item.at("run_id") == 1738) {
            check(hit["method"] == "not_found", "fragmento inventado");
        } else {
            check(hit["method"] == "segmented", "omissões históricas");
            check(hit.at("candidates")[0].at("segments").size() >= 2,
                  "intervalos distintos");
        }
    }
    const EvidenceIndex sample(parse_json(
        R"({"blocks":[{"id":"b","text":"Filius aeternus creator est. Aliud. Opera vero peribunt in tempore."}]})"));
    for (std::string mark : {"...", "…", "[...]", "[ … ]", "(...)"}) {
        auto hit = sample.match({"e", Source::ocr_block, "b",
                                 "Filius aeternus creator est " + mark +
                                     " Opera vero peribunt in tempore"});
        check(hit.at("method") == "segmented", mark);
    }
    check(sample.match({"e", Source::ocr_block, "b",
                        "Opera vero [...] Filius aeternus"})["method"] ==
              "not_found",
          "ordem");
    auto typo = sample.match(
        {"e", Source::ocr_block, "b", "Filius aeterxus creator est."});
    check(typo["method"] == "fuzzy" && typo["accepted"] == false,
          "aproximação exige revisão");
}
void validation_tests() {
    const EvidenceIndex index(
        parse_json(R"({"blocks":[{"id":"b1","text":"λόγος"}]})"));
    const auto root = parse_json(R"({"schema_version":"kg-navigation-v1",
        "concepts":[{"id":"c","label":"Verbo","meaning":"Palavra","salience":"primary","evidence_ids":["e"]}],
        "arguments":[{"id":"a","text":"Texto","concept_ids":["c"],"evidence_ids":["e"]}],
        "evidence":[{"id":"e","source":"ocr_block","locator":"b1","quote":"λόγος"}],
        "warnings":[{"code":"OTHER","message":"Teste"}]})");
    check(serialize(extraction(root)) == root, "round trip");
    check(validate(index, root)["valid"] == true, "válida");
    check(validate(index, root, true)["valid"] == false, "modo");
    check(validate(index, root, false, true)["valid"] == false,
          "saída truncada");
    for (const auto &[key, value] : std::vector<std::pair<std::string, Json>>{
             {"/concepts/0/label", "　"},
             {"/concepts/0/meaning", nullptr},
             {"/concepts/0/salience", "bad"},
             {"/concepts/0/evidence_ids", Json::array()},
             {"/arguments/0/concept_ids", Json::array({"c", "c"})},
             {"/evidence/0/source", "summary"},
             {"/warnings/0/code", "invalid"},
             {"/schema_version", "v0"},
             {"/extra", true},
             {"/warnings", nullptr}}) {
        auto obj = root;
        obj[Json::json_pointer(key)] = value;
        check(validate(index, obj)["schema_valid"] == false, key);
    }
    for (auto pointer : {"/arguments/0/id", "/arguments/0/concept_ids/0",
                         "/concepts/0/evidence_ids/0"}) {
        auto obj = root;
        obj[Json::json_pointer(pointer)] = "e";
        if (std::string_view(pointer).contains("evidence_ids")) {
            obj["concepts"][0]["evidence_ids"][0] = "missing";
        }
        check(validate(index, obj)["structural_valid"] == false, pointer);
    }
    auto dirty = root;
    dirty["arguments"][0]["text"] = std::string("a\0b", 3);
    check(validate(index, dirty)["valid"] == false, "NUL");
    for (auto raw :
         {R"({"k":1,"k":2})", R"({"k":)", R"({"k":{"a":1,"a":1}})"}) {
        bool rejected = false;
        try {
            parse_json(raw);
        } catch (const std::exception &) {
            rejected = true;
        }
        check(rejected, "JSON inválido");
    }
}
} // namespace
int main() {
    try {
        match_tests();
        validation_tests();
        std::println("kg-validate OK");
    } catch (const std::exception &e) {
        std::println(stderr, "{}", e.what());
        return 1;
    }
}
