#!/usr/bin/env -S cxx_execute --package=openssl

import std;
import openai;
import pdfocr.ocr.page;
import pdfocr.ocr.xml;
import pdfocr.ocr.editorial;
import pdfocr.ocr.editorial_plan;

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
    // PO010-104: a thin dash was sent to the multilingual PSM 7 path.
    for (const Box box : {Box{10, 10, 34, 2}, Box{10, 10, 1, 15}}) {
        auto tiny = plan_page(tsv, 100, 100, Json::parse(
            R"([[1,1,["fra","syr","lat"]],[2,2,["fra"]]])"));
        tiny.regions.at(0).box = box;
        tiny.geometry.blocks.at(0).lines.at(0).box = box;
        int attempted = 0;
        const auto result = reconstruct_page(std::move(tiny),
            [&](Box, const std::string &, bool, std::string *) {
                ++attempted;
                return std::string{};
            });
        if (attempted != 1 || result.readings.at(0).status != "too_small" ||
            result.readings.at(1).status != "empty" || !result.needs_review() ||
            result.readings.at(0).ocr_box->height != box.height) {
            throw std::runtime_error("Recorte mínimo não foi isolado para revisão");
        }
    }
    int calls = 0;
    std::string first = "A&B", second = "λόγος";
    int confidence = 50;
    auto read = [&](Box box, const std::string &profile, bool single,
                    std::string *out) {
        ++calls;
        if (profile != "migne" || (single && box.top != 30)) {
            throw std::runtime_error("Perfil ou recorte incorreto");
        }
        const auto &text = single ? second : first;
        *out = std::format("1\t1\t0\t0\t0\t0\t10\t{0}\t60\t{1}\t-1\t\n"
                           "2\t1\t1\t0\t0\t0\t10\t{0}\t60\t15\t-1\t\n"
                           "3\t1\t1\t1\t0\t0\t10\t{0}\t60\t15\t-1\t\n"
                           "4\t1\t1\t1\t1\t0\t10\t{0}\t60\t15\t-1\t\n"
                           "5\t1\t1\t1\t1\t1\t10\t{0}\t60\t15\t{3}\t{2}\n",
                           box.top, box.height, text, confidence);
        return text;
    };
    auto page = reconstruct_page(plan, read);
    const auto json = Json::parse(page_json(page));
    if (calls != 2 || page.needs_review() ||
        page.geometry.blocks[0].script != "desconhecido" ||
        page_text(page) != "A&B\nλόγος\n" || page.readings[1].psm != 7 ||
        page.readings[1].words.at(0).box.top != 30 ||
        !json["blocks"][0]["lines"][0]["low_confidence"].get<bool>() ||
        !write_page_xml(page.geometry).contains("A&amp;B\nλόγος")) {
        throw std::runtime_error("Falha no alinhamento ou na serialização");
    }
    auto check_script = [&](std::string a, std::string b,
                            std::string expected) {
        first = std::move(a);
        second = std::move(b);
        const auto sample = reconstruct_page(plan, read);
        if (sample.needs_review() ||
            sample.geometry.blocks[0].script != expected ||
            Json::parse(page_json(sample))["blocks"][0]["script"] != expected ||
            !write_page_xml(sample.geometry)
                 .contains("script=\"" + expected + "\"")) {
            throw std::runtime_error("Escrita incorreta, esperada " + expected);
        }
    };
    confidence = 60;
    check_script("LIVRE", "761", "latino");
    check_script("ἀρχή", "λόγος", "grego");
    check_script("λόγος", "verbum", "misto");
    check_script("école", "Α", "latino");
    check_script("123", "?!", "desconhecido");
    check_script("ለዓለም", "።", "ethiopico");
    check_script("ⲗⲟⲅⲟⲥ", ".", "copta");
    check_script("ܫܠܡܐ", ".", "siriaco");
    check_script("слово", ".", "cirilico");
    check_script("Հայ", ".", "armenio");
    check_script("كتاب", ".", "arabe");
    check_script("שלום", ".", "hebraico");
    check_script("ქართული", ".", "desconhecido");
    first = "Gloria in excelsis";
    second = "et in terra pax";
    auto sample = reconstruct_page(plan, read);
    const std::string original = page_text(sample);
    const std::string body =
        R"(<bloco tipo="texto_principal" bbox="0,450,900,920">GLORIA in excelsis et in terra pax</bloco>)";
    apply_editorial(sample.geometry, "<pagina tipo=\"texto\">" + body + "</pagina>");
    const auto &block = sample.geometry.blocks.front();
    if (sample.needs_review() || block.tipo != "texto_principal" ||
        !block.proximity || *block.proximity >= 1.0 ||
        page_text(sample) != original || block.script != "latino" ||
        !write_page_xml(sample.geometry).contains("tipo=\"texto_principal\"") ||
        Json::parse(page_json(sample))["blocks"][0]["editorial"]["source_block"] != 1) {
        throw std::runtime_error("Falha na transferência editorial com caixa deslocada");
    }
    for (const auto &reference : {
             std::string(R"(<bloco tipo="nota" bbox="0,0,1000,1000">Lorem ipsum dolor sit amet</bloco>)"),
             body + R"(<bloco tipo="nota" bbox="0,450,900,920">Gloria in excelsis et in terra pax</bloco>)",
             std::string(R"(<bloco tipo="nota">Gloria in excelsis</bloco><bloco tipo="rodape">et in terra pax</bloco>)")}) {
        apply_editorial(sample.geometry, "<pagina>" + reference + "</pagina>");
        if (block.tipo != "outro" || !sample.needs_review() || page_text(sample) != original) {
            throw std::runtime_error("Tipo editorial indevido");
        }
    }
    if (block.editorial_status != "mixed") {
        throw std::runtime_error("Conflito entre linhas não detectado");
    }
    try {
        apply_editorial(sample.geometry, "<pagina>");
        throw std::runtime_error("XML inválido aceito");
    } catch (const std::invalid_argument &) {
    }
    first = "Gloria in excelsis";
    second = "Ἐν ἀρχῇ ἦν ὁ λόγος";
    auto split = reconstruct_page(plan, read);
    const auto before = page_text(split);
    apply_editorial_lines(split,
        R"(<pagina><bloco tipo="texto_principal">Laus Deo. Gloria in excellsis et in terra pax</bloco>)"
        R"(<bloco tipo="rodape">Ἐν ἀρχῇ ἦν ὁ λόγος</bloco></pagina>)");
    const auto &parts = split.geometry.blocks;
    if (parts.size() != 2 || parts[0].tipo != "texto_principal" || parts[1].tipo != "rodape" ||
        parts[0].script != "latino" || parts[1].script != "grego" ||
        split.needs_review() || page_text(split) != before ||
        parts[0].box.height != 15 || parts[1].box.top != 30 ||
        split.readings[1].target.block != 1 || split.readings[1].target.line != 0 ||
        split.line(split.readings[1].target).text != second ||
        Json::parse(page_json(split))["blocks"][1]["lines"][0]["candidate_block"] != 2 ||
        !write_page_xml(split.geometry).contains("tipo=\"rodape\"")) {
        throw std::runtime_error("Falha ao separar e realinhar leituras editoriais");
    }
    second = "xyz";
    auto uncertain = reconstruct_page(plan, read);
    apply_editorial_lines(uncertain, "<pagina>" + body + "</pagina>");
    if (!uncertain.needs_review() || uncertain.geometry.blocks.size() != 1 ||
        uncertain.geometry.blocks[0].tipo != "outro" ||
        !uncertain.geometry.blocks[0].lines[0].aligned ||
        uncertain.geometry.blocks[0].lines[1].aligned) {
        throw std::runtime_error("Linha curta causou corte ou classificação sem apoio");
    }
    // A weak middle line has six out of ten matching letters. Its text
    // must occur between the two anchors, not elsewhere in the reference.
    for (bool inside : {true, false}) {
        auto sequence = reconstruct_page(plan, read);
        auto &lines = sequence.geometry.blocks.front().lines;
        lines[0].text = "Gloria in excelsis";
        lines[1].text = "abcdefzzzz";
        auto last = lines.back();
        last.text = "et in terra pax";
        lines.push_back(last);
        auto reading = sequence.readings.back();
        reading.target.line = 2;
        sequence.readings.push_back(reading);
        const std::string middle = "abcdefghij";
        const auto ref = std::string("<pagina><bloco tipo=\"texto_principal\">") +
                         (inside ? "" : middle) + "Gloria in excelsis" +
                         (inside ? middle : "oooooooooo") + "et in terra pax</bloco></pagina>";
        auto independent = sequence;
        apply_editorial_lines(independent, ref);
        if (independent.geometry.blocks[0].lines[1].aligned) {
            throw std::runtime_error("Linha fraca aceita sem contexto");
        }
        apply_editorial_lines(sequence, ref, true);
        const auto &result = sequence.geometry.blocks.at(0).lines.at(1);
        if (result.contextual != inside || result.aligned != inside ||
            (inside && (!result.reference_span || result.reference_span->first != 16)) ||
            page_text(sequence) != page_text(independent)) {
            throw std::runtime_error("Falha na validação entre âncoras");
        }
    }
    first = "η ανθρωπινη φυσις";
    second = "εν αρχη ην ο λογος";
    auto greek = reconstruct_page(plan, read);
    const auto untouched = page_text(greek);
    apply_editorial_lines(greek,
        R"(<pagina><bloco tipo="texto_principal">ἡ ἀνθρωπίνη φύσις Ἐν ἀρχῇ ἦν ὁ λόγος</bloco></pagina>)",
        true, true);
    if (page_text(greek) != untouched || greek.needs_review() ||
        greek.geometry.blocks[0].text_support != 1.0 ||
        !Json::parse(page_json(greek)).at("editorial_greek_fold").get<bool>()) {
        throw std::runtime_error("Normalização grega modificou a transcrição ou perdeu a referência");
    }
    auto inspection = reconstruct_page(plan, read);
    const std::string editorial =
        R"(<pagina><bloco tipo="texto_principal" bbox="0,0,50,50">ἡ ἀνθρωπίνη φύσις extra Ἐν ἀρχῇ ἦν ὁ λόγος</bloco><bloco tipo="nota">zzzz</bloco></pagina>)";
    apply_editorial_lines(inspection, editorial, true, true);
    const auto report = editorial_plan(inspection, editorial);
    const auto &observed = report.at("blocks").at(0);
    if (report["summary"]["outside_llm"] != 2 || report["summary"]["unanchored_blocks"] != 1 ||
        observed["regions"][0]["box"] != Json::array({10, 10, 70, 45}) ||
        observed["uncovered"] != Json::array({Json::array({15, 20})}) ||
        !report["retry_candidates"].empty()) {
        throw std::runtime_error("Erro na cobertura da região editorial");
    }
    inspection.geometry.blocks[0].zone = ColumnZone::left;
    auto right = inspection.geometry.blocks[0];
    right.zone = ColumnZone::right;
    inspection.geometry.blocks.push_back(right);
    for (int i = 0; i < 2; ++i) {
        auto copy = inspection.readings.at(i);
        copy.target.block = 1;
        inspection.readings.push_back(copy);
    }
    const auto zones = editorial_plan(inspection, editorial);
    if (zones["summary"]["regions"] != 2) {
        throw std::runtime_error("Regiões de colunas diferentes foram fundidas");
    }
    inspection.geometry.blocks[1].lines[0].candidate_block = 2;
    inspection.geometry.blocks[1].lines[1].aligned = false;
    inspection.readings[2].words.front().confidence = 25;
    const auto conflicts = editorial_plan(inspection, editorial);
    const auto &area = conflicts["blocks"][0]["regions"][0];
    if (area["foreign"] != Json::array({2}) || area["unresolved"] != Json::array({3}) ||
        conflicts["retry_candidates"].size() != 2) {
        throw std::runtime_error("Linhas em conflito não encaminhadas para inspeção");
    }
    auto missing = plan_page(tsv, 100, 100,
                             Json::parse(R"([[1,1,["und"]],[2,2,["hye"]]])"));
    auto incomplete = reconstruct_page(
        std::move(missing),
        [](Box, const std::string &, bool, std::string *) -> std::string {
            throw std::runtime_error("modelo ausente");
        });
    if (!incomplete.needs_review() ||
        incomplete.readings[0].status != "uncertain" ||
        incomplete.readings[1].profile != "hye-calfa-n" ||
        incomplete.readings[1].status != "error" ||
        page_text(incomplete).contains("old")) {
        throw std::runtime_error("Falha no tratamento de lacunas");
    }
}
