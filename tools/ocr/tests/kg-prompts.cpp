#!/usr/bin/env -S cxx_execute --package=openssl

import std;
import nlohmann_json;
import pdfocr.ocr.cache_digest;
import pdfocr.ocr.kg_prompts;

namespace {
using Json = nlohmann::json;
using pdfocr::ocr::sha256_hex;
using pdfocr::ocr::kg::prompts;

void check(bool condition, std::string_view label) {
    if (!condition) {
        throw std::runtime_error(std::string(label));
    }
}

void reject(const Json &page, std::string_view label) {
    try {
        prompts(page.dump());
    } catch (const std::invalid_argument &) {
        return;
    }
    throw std::runtime_error(std::string(label));
}

void verify() {
    const std::string greek = "α\u0313\u0301 λόγος 𝛂.";
    const auto text = greek + " Verbum.";
    auto page = Json::parse(R"({
        "schema_version":"chunk-page-v1","offset_basis":"input_block_utf8_bytes",
        "algorithm_version":"test","options":{"mode":"structural"},
        "volume":"DEMO","page":1,
        "blocks":[{"id":"b1","type":"texto_principal","script_declared":"misto",
                   "script_observed":["Grek","Latn"]}],
        "units":[{"id":"u1","block_id":"b1","section":"57","kind":"numbered_paragraph"},
                 {"id":"u2","block_id":"b1","section":"58","kind":"numbered_paragraph"}]
    })");
    page["source_sha256"] = sha256_hex(text);
    auto &block = page["blocks"][0];
    block["text"] = text;
    block["text_sha256"] = sha256_hex(text);
    auto &units = page["units"];
    units[0]["spans"] = {{{"start_byte", 0}, {"end_byte", greek.size()}}};
    units[1]["spans"] = {
        {{"start_byte", greek.size()}, {"end_byte", text.size()}}};

    const auto compact = prompts(page.dump());
    const auto full = prompts(page.dump(), true);
    check(full.size() == 10 && compact.size() == full.size(), "matriz");
    std::set<std::string> users, systems, schemas;
    std::map<std::pair<std::string, bool>, std::string> variants;
    for (std::size_t i = 0; i < full.size(); ++i) {
        auto row = Json::parse(full[i]);
        const auto user = row.at("user_prompt").get<std::string>();
        const auto system = row.at("system_prompt").get<std::string>();
        const auto structured = row.at("structured").get<bool>();
        const auto arm = row.at("arm").get<std::string>();
        const auto payload = Json::parse(user);
        const auto &ocr = payload.at("ocr");
        check(ocr.at("blocks")[0].at("text") == text, "texto original");
        check(ocr.contains("structure") == structured, "controle estrutural");
        if (structured) {
            check(ocr.at("structure")[0].at("units")[0].at("starts_with") ==
                      greek,
                  "prefixo UTF-8");
        }
        check(row.at("user_sha256") == sha256_hex(user) &&
                  row.at("system_sha256") == sha256_hex(system),
              "hash");
        users.insert(user);
        systems.insert(system);
        schemas.insert(payload.at("response_schema").dump());
        variants[{arm, structured}] = system;
        row.erase("user_prompt");
        row.erase("system_prompt");
        check(row.dump() == compact[i], "manifesto");
    }
    check(users.size() == 2 && systems.size() == 10 && schemas.size() == 1,
          "isolamento");
    for (const bool structured : {false, true}) {
        auto english = variants.at({"english", structured});
        english.replace(english.find("into English"), 12,
                        "into Brazilian Portuguese");
        check(english == variants.at({"portuguese", structured}),
              "idioma intermediário");
        check(variants.at({"direct", structured}).find("ITEM-LEVEL") ==
                  std::string::npos,
              "controle");
        check(variants.at({"support", structured}).contains("ITEM-LEVEL"),
              "suporte");
        check(variants.at({"ordered", structured}).contains("source language"),
              "ordem");
    }
    auto broken = page;
    broken["blocks"][0]["text"] = "changed";
    reject(broken, "hash divergente");
    broken = page;
    broken["units"][0]["spans"][0]["end_byte"] = 1;
    broken["units"][1]["spans"][0]["start_byte"] = 1;
    reject(broken, "UTF-8 truncado");
    broken["units"][0]["spans"][0]["end_byte"] = 2;
    broken["units"][1]["spans"][0]["start_byte"] = 2;
    reject(broken, "acento separado da letra grega");
    broken = page;
    broken["units"][1]["spans"][0]["start_byte"] = greek.size() + 1;
    reject(broken, "lacuna");
    broken = page;
    broken["units"][1]["id"] = "u1";
    reject(broken, "ID duplicado");

    const std::string lead(46, 'a');
    const auto first = "\r\n" + lead + greek;
    block["text"] = first + " Verbum.";
    block["text_sha256"] = sha256_hex(first + " Verbum.");
    units[0]["spans"][0]["end_byte"] = first.size();
    units[1]["spans"][0]["start_byte"] = first.size();
    units[1]["spans"][0]["end_byte"] = first.size() + 8;
    const auto row = Json::parse(prompts(page.dump(), true).front());
    const auto input = Json::parse(row.at("user_prompt").get<std::string>());
    check(input.at("ocr").at("structure")[0].at("units")[0].at("starts_with") ==
              lead,
          "prefixo de 48 bytes corta um grafema");
}
} // namespace

int main() {
    try {
        verify();
        std::println("kg-prompts OK");
    } catch (const std::exception &e) {
        std::println(stderr, "{}", e.what());
        return 1;
    }
}
