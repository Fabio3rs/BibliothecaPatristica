#!/usr/bin/env -S cxx_execute --package=openssl

import std;
import nlohmann_json;
import pdfocr.ocr.kg_evaluation;

namespace {
using Json = nlohmann::json;
using pdfocr::ocr::kg::Evaluation;

void check(bool ok) {
    if (!ok) {
        throw std::runtime_error("Falha na avaliação do lote");
    }
}

Json sample() {
    return Json::parse(R"({
        "config":{"model":"demo"},"provider":"ollama","url":"local",
        "status":"review","cached":0,"structural_valid":true,
        "elapsed_ms":100,"usage":{"prompt_tokens":42,"completion_tokens":0},
        "prompt":{"volume":"PG026","page":72,"algorithm":"test","arm":"direct","structured":true},
        "matches":[
            {"method":"exact","accepted":true,"source":"ocr_block","evidence_id":"a"},
            {"method":"ambiguous","accepted":false,"source":"ocr_block","evidence_id":"b"},
            {"method":"exact","accepted":true,"source":"summary_segment","evidence_id":"c"}],
        "concepts":[
            {"label":"Λόγος","evidence_ids":["a"]},
            {"label":"  ΛΟ\u0301ΓΟΣ ","evidence_ids":["a"]},
            {"label":"Vita","evidence_ids":["b"]},
            {"label":"Fides","evidence_ids":["c"]}]
    })");
}

void verify() {
    auto a = sample();
    a["prompt"]["source_sha256"] = std::string(64, 'a');
    auto b = a;
    b["prompt"]["arm"] = "english";
    b["concepts"] = Json::array({{{"label", "Vita"}, {"evidence_ids", {"a"}}}});
    b["cached"] = 1;
    auto ref = a.at("prompt");
    ref["labels"] = {"λόγος", "Fides"};
    std::istringstream reference(ref.dump());
    Evaluation ev;
    ev.load_reference(reference);
    ev.add(a);
    ev.add(b);
    a["prompt"]["page"] = 73;
    a["status"] = "truncated";
    a["elapsed_ms"] = 200;
    a["usage"] = nullptr;
    ev.add(a);
    b["prompt"]["page"] = 73;
    ev.add(b);
    std::ostringstream output;
    ev.write(output, "demo");
    std::istringstream rows(output.str());
    std::map<std::string, Json> groups;
    std::string line;
    while (std::getline(rows, line)) {
        auto item = Json::parse(line);
        groups[item.at("configuration").at("arm").get<std::string>()] = item;
    }
    check(groups.size() == 2);
    const auto &x = groups.at("direct");
    const auto &y = groups.at("english");
    check(x.at("eligible_pages") == 1 && x.at("statuses").at("truncated") == 1);
    check(x.at("concepts").at("redundancy") == 0.25 &&
          x.at("concepts").at("with_ocr") == 2);
    check(x.at("evidence").at("accepted") == 2 &&
          x.at("evidence").at("total") == 3);
    check(x.at("union_coverage").at("fraction") == 0.5 &&
          y.at("union_coverage").at("pages") == 1);
    check(x.at("reference_coverage").at("fraction") == 0.5 &&
          y.at("reference_coverage").at("hits") == 0);
    check(x.at("latency_ms").at("median") == 150 &&
          x.at("prompt_tokens").at("samples") == 1);
    check(x.at("completion_tokens").at("total") == 0 &&
          y.at("completion_tokens").at("total").is_null());
    check(y.at("latency_ms").at("median").is_null() && y.at("cached") == 2);
    Evaluation empty;
    empty.add(a);
    std::ostringstream pending;
    empty.write(pending, "demo");
    check(Json::parse(pending.str())
              .at("union_coverage")
              .at("fraction")
              .is_null());
    ref["source_sha256"] = std::string(64, 'b');
    std::istringstream mismatch(ref.dump());
    Evaluation wrong;
    wrong.load_reference(mismatch);
    b["prompt"]["page"] = 72;
    wrong.add(b);
    try {
        wrong.write(output, "demo");
    } catch (const std::invalid_argument &) {
        return;
    }
    throw std::runtime_error("Referência de outro OCR aceita");
}
} // namespace

int main() try {
    verify();
    std::println("kg-evaluation OK");
    return 0;
} catch (const std::exception &e) {
    std::println(stderr, "kg-evaluation: {}", e.what());
    return 1;
}
