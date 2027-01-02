#!/usr/bin/env -S cxx_execute --package=openssl

import std;
import openai;
import pdfocr.ocr.page;
import pdfocr.ocr.volume_retry;
import pdfocr.ocr.volume;
import pdfocr.ocr.retry_engine;
import pdfocr.ocr.editorial_pass;

using namespace pdfocr::ocr;
using Json = openai::Json;

int main() {
    const std::string tsv = "1\t1\t0\t0\t0\t0\t0\t0\t100\t100\t-1\t\n"
                            "2\t1\t1\t0\t0\t0\t10\t10\t60\t40\t-1\t\n"
                            "3\t1\t1\t1\t0\t0\t10\t10\t60\t40\t-1\t\n"
                            "4\t1\t1\t1\t1\t0\t10\t10\t60\t15\t-1\t\n"
                            "5\t1\t1\t1\t1\t1\t10\t10\t60\t15\t90\told\n"
                            "4\t1\t1\t1\t2\t0\t10\t30\t60\t15\t-1\t\n"
                            "5\t1\t1\t1\t2\t1\t10\t30\t60\t15\t90\told\n";
    auto plan = plan_page(tsv, 100, 100,
                          Json::parse(R"([[1,1,["lat"]],[2,2,["grc"]]])"));
    auto page = reconstruct_page(plan, [](Box, const std::string &, bool, std::string *) {
        return std::string{};
    });
    const std::array<std::size_t, 2> positions{0, 1};
    const auto original = page_text(page);
    Json row = {{"decision", "suggest"}, {"source", "icu"}, {"psm", 6},
                {"bbox_xywh", {0, 0, 100, 100}},
                {"candidate", {{"confidence", 70}, {"support", 0.5}, {"words", 2},
                               {"profile", "fra"}, {"text", "old\nold"}}}};
    auto rejected = [&](Json candidate, std::string evidence) {
        if (volume::apply_candidate(page, candidate, positions, evidence) ||
            page_text(page) != original || page.readings.at(0).profile != "migne") {
            throw std::runtime_error("Alteração indevida de grupo");
        }
    };
    if (!retry::covered("fra", "migne", "Latin") ||
        !retry::covered("migne+syr", "syr", "Syriac") ||
        retry::covered("fra", "migne", "Greek") || retry::covered("migne", "syr", "Syriac")) {
        throw std::runtime_error("Seleção incorreta de perfil OSD");
    }
    if (!volume::confidence(page).at("mean").is_null()) {
        throw std::runtime_error("Confiança sem palavras");
    }
    auto drop = row;
    drop["source"] = "osd_rescan";
    drop["gain"] = -1;
    rejected(drop, tsv);
    drop["gain"] = 12;
    drop["candidate"]["confidence"] = 69;
    rejected(drop, tsv);
    auto weak = row;
    weak["source"] = "osd";
    rejected(weak, tsv);
    weak = row;
    weak["candidate"]["confidence"] = 69;
    rejected(weak, tsv);
    weak = row;
    weak["candidate"]["support"] = 0.49;
    rejected(weak, tsv);
    rejected(row, tsv.substr(0, tsv.rfind("4\t1\t1\t1\t2")));
    auto script = row;
    script["expected_script"] = "Syriac";
    script["original"] = {{"script", "Latin"}, {"letters", 40}, {"support", 0.0}};
    script["gain"] = 15;
    script["coverage"] = 0.8;
    const std::string word = "ܩܘܪܝܠܘܣܩܘܪܝܠܘܣܐ";
    script["candidate"] = {{"confidence", 50}, {"support", 0.16}, {"words", 2}, {"profile", "syr"},
                           {"script", "Syriac"}, {"letters", 30}, {"script_letters", 30},
                           {"text", word + "\n" + word}};
    auto syr_tsv = tsv;
    syr_tsv.replace(syr_tsv.find("old"), 3, word);
    syr_tsv.replace(syr_tsv.find("old"), 3, word);
    for (const auto &key : {"coverage", "gain"}) {
        weak = script;
        weak[key] = 0;
        rejected(weak, syr_tsv);
    }
    weak = script;
    weak["candidate"]["script_letters"] = 26;
    rejected(weak, syr_tsv);
    weak = script;
    weak["original"]["letters"] = 41;
    rejected(weak, syr_tsv);
    weak = script;
    weak["original"]["support"] = 0.16;
    rejected(weak, syr_tsv);
    weak = script;
    weak["candidate"]["profile"] = "ara";
    weak["candidate"]["script"] = "Arabic";
    weak["expected_script"] = "Arabic";
    rejected(weak, syr_tsv);
    weak = script;
    weak["source"] = "osd";
    rejected(weak, syr_tsv);
    rejected(script, syr_tsv.substr(0, syr_tsv.rfind("4\t1\t1\t1\t2")));
    auto draft = page;
    if (!volume::apply_candidate(draft, script, positions, syr_tsv) ||
        page_text(draft) != word + "\n" + word + "\n" || draft.readings.at(1).profile != "syr" ||
        draft.readings.at(1).words.at(0).box.top != 30) {
        throw std::runtime_error("Falha na troca por escrita");
    }
    if (!volume::apply_candidate(page, row, positions, tsv) ||
        page_text(page) != "old\nold\n" || page.readings.at(1).profile != "fra" ||
        page.readings.at(1).words.at(0).box.top != 30) {
        throw std::runtime_error("Falha na troca do grupo");
    }
    const auto untouched = page_text(page);
    const auto skipped = split::apply(page, Json::object(), "<pagina><bloco>latin</bloco></pagina>",
        []() -> std::string_view { throw std::runtime_error("OCR indevido"); });
    if (skipped.at("status") != "no_match" || untouched != page_text(page)) {
        throw std::runtime_error("Página sem par editorial foi alterada");
    }

    // A published heading must keep the new type even when the old alignment
    // would group the two lines together.
    namespace fs = std::filesystem;
    auto root = fs::temp_directory_path() / std::format("pdfocr-editorial-{}", std::random_device{}());
    if (!fs::create_directory(root)) {
        throw std::runtime_error("Falha ao criar diretório de teste");
    }
    auto dest = root / "variant";
    page.geometry.blocks.front().tipo = "cabecalho";
    page.geometry.blocks.front().editorial_status = "split_header";
    Json fingerprint = {{"editorial_split", {{"version", 2}}}};
    Json trial = {{"status", "split"}, {"source_id", 1},
                  {"header", {{"selected", {{"profile", "fra"}, {"score", 0.9}}}}},
                  {"body", {{"changed", false}}}};
    auto result = volume::publish_page(dest, {{"editorial", "available"}}, fingerprint, page,
                                       "", nullptr, trial);
    Json cached = Json::object();
    if (result.at("status") != "review" || !volume::cached_result(dest, fingerprint, cached) ||
        cached.at("editorial_split").at("header_profile") != "fra" ||
        cached.at("editorial_split").contains("header") || !cached.at("reused").get<bool>()) {
        throw std::runtime_error("Resumo editorial inconsistente");
    }
    std::ifstream file(dest / "page.json");
    auto payload = Json::parse(file);
    file.close();
    if (payload.at("editorial_split") != trial || payload.at("blocks")[0].at("tipo") != "cabecalho" ||
        payload.at("text") != Json(untouched)) {
        throw std::runtime_error("Auditoria editorial inconsistente");
    }
    fs::remove(dest / "page.json");
    fs::remove(dest / "draft.xml");
    fs::remove(dest);
    fs::remove(root);
    std::println("volume_retry OK");
}
