#!/usr/bin/env -S cxx_execute --package=openssl

import std;
import nlohmann_json;
import pdfocr.ocr.kg_contract;
import pdfocr.ocr.kg_provider;
import pdfocr.ocr.kg_work;
import pdfocr.ocr.kg_spans;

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
    const S xml = "<pagina><bloco>Ἀρχή e\u0301 con-\n tra "
                  "contra</bloco><notas><bloco>nota "
                  "&amp; <i>nota</i></bloco></notas></pagina>";
    const auto blocks = work_blocks(xml);
    check(blocks.size() == 2 &&
              blocks[0]["text"] == "Ἀρχή e\u0301 contra contra" &&
              blocks[1]["text"] == "nota & nota",
          "XML");
    const auto read = [&](std::size_t) { return xml; };
    const auto text = blocks[0]["text"].get<S>();
    const auto split = text.find("contra");
    auto manifest = parse_json(
        R"({"schema_version":"kg-work-manifest-v1","basis":"kg-ocr-model-text-1","volume":"PG001","work_key":"demo","spans":[]})");
    for (const auto &section : {"s1", "s2"}) {
        auto span = blocks[0];
        span.erase("text");
        span["page"] = 1u;
        span["section"] = section;
        span["start_byte"] = S(section) == "s1" ? 0 : split;
        span["end_byte"] = S(section) == "s1" ? split : text.size();
        manifest["spans"].push_back(span);
    }
    auto invalid = [&](int index, const S &field, J value) {
        auto bad = manifest;
        bad["spans"][index][field] = value;
        reject([&] { delimit_work(bad, read); }, field);
    };
    invalid(0, "end_byte", 1u);
    invalid(0, "end_byte", text.find("e") + 1);
    invalid(0, "start_byte", -1);
    invalid(0, "end_byte", split + 1);
    invalid(1, "end_byte", text.size() + 1);
    invalid(0, "block_sha256", "alterado");
    invalid(0, "page", 2u);
    invalid(0, "block_id", "b9");
    const ProviderConfig config{.provider = "openai", .model = "fixture"};
    const auto request = [&](const S &section, bool isolated = false) {
        return prepare_work(config, manifest, read, section, isolated,
                            "dry_run")
            .at("request");
    };
    reject([&] { request("s3"); }, "seção inexistente");
    const auto req = request("s2");
    const auto user = [](const J &r) {
        return r.at("body").at("messages").at(1).at("content").get<S>();
    };
    const auto all = user(request("all"));
    check(all.substr(0, all.rfind("\"target\"")) ==
              user(req).substr(0, user(req).rfind("\"target\"")),
          "prefixo");
    check(!user(request("s2", true)).contains("Ἀρχή"), "seção isolada");
    auto answer = parse_json(
        R"({"schema_version":"kg-work-v1","concepts":[{"id":"c","label":"Tema","meaning":"Sentido","salience":"primary","evidence_ids":["e"]}],"arguments":[{"id":"a","text":"Tese","speaker":"unknown","stance":"uncertain","concept_ids":["c"],"evidence_ids":["e"]}],"evidence":[{"id":"e","source":"ocr_block","locator":"","quote":"contra contra"}],"warnings":[]})");
    auto &ev = answer["evidence"][0];
    ev["locator"] = std::format("PG001:p1:b1@{}", split);
    auto evaluate = [&](const S &reason = "stop") {
        J envelope;
        envelope["choices"][0]["finish_reason"] = reason;
        envelope["choices"][0]["message"]["content"] = answer.dump();
        return evaluate_work(req, envelope.dump());
    };
    const auto ok = evaluate();
    check(ok.at("valid") == true && ok.at("validation")
                                            .at("evidence_matches")[0]
                                            .at("prepared_block")
                                            .at("start_byte") == split,
          "offset");
    check(evaluate("length").at("valid") == false, "truncamento");
    ev["quote"] = "contra";
    check(evaluate().at("valid") == false, "citação ambígua");
    ev["quote"] = "CONTRA CONTRA";
    check(evaluate().at("valid") == false, "citação não literal");
    ev["quote"] = "Ἀρχή";
    ev["locator"] = "PG001:p1:b1@0";
    check(evaluate().at("validation").at("errors")[0] ==
              "missing_target_evidence:c",
          "contexto externo");
    answer["arguments"][0]["stance"] = "invented";
    check(evaluate().at("validation").at("schema_valid") == false,
          "posição inválida");
    std::println("kg-work OK");
} catch (const std::exception &e) {
    std::println(stderr, "kg-work test: {}", e.what());
    return 1;
}
