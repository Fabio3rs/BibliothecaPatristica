#!/usr/bin/env -S cxx_execute --package=openssl --package=tiktokencxx --package=libpcre2-8

import std;
import sqlite3;
import nlohmann_json;
import pdfocr.ocr.kg_summaries;
import pdfocr.ocr.kg_volume;
import pdfocr.ocr.kg_spans;

namespace {
using namespace pdfocr::ocr::kg;
namespace fs = std::filesystem;
void check(bool condition, const std::string &name) {
    if (!condition) {
        throw std::runtime_error(name);
    }
}
struct Fixture {
    fs::path dir = fs::temp_directory_path() /
                   std::format("kg-volume-{}", std::random_device{}());
    Fixture() {
        check(fs::create_directory(dir), "Diretório");
        fs::create_directories(dir / "PL001/text");
    }
    ~Fixture() {
        std::error_code ec;
        fs::remove_all(dir, ec);
    }
};
} // namespace

int main() try {
    // Python tiktoken 0.8.0, o200k_base, encode_ordinary.
    check(count_kg_tokens({}).empty(), "Lote vazio");
    const auto counts = count_kg_tokens(
        {"", "pax", "Ἐν ἀρχῇ ἦν ὁ Λόγος.", "æ œ e\u0301\n\n\t\r\n 1234567",
         "<|endoftext|>", std::string("a\0b", 3), "\n\n", "pax\n\nΛόγος"});
    check(counts == std::vector<std::size_t>{0, 2, 19, 10, 7, 3, 1, 6},
          "Contagem o200k_base");
    bool invalid_utf8 = false;
    try {
        count_kg_tokens({"\xc3\x28"});
    } catch (const std::invalid_argument &) {
        invalid_utf8 = true;
    }
    check(invalid_utf8, "UTF-8 inválido");
    Fixture f;
    const std::string db = (f.dir / "test.db").string();
    auto con = sqlite3_open_v2(db, SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE);
    const auto sql = [&](const std::string &statement) {
        int rc = sqlite3_exec(con, statement);
        if (rc != SQLITE_OK) {
            throw sqlite3_error(rc, con.get());
        }
    };
    const std::string xml =
        "<pagina><bloco tipo=\"titulo\">LIBER FIDEI</bloco><bloco "
        "tipo=\"texto_principal\">Λόγος &c. &amp; pax</bloco></pagina>";
    bool recovered = false;
    auto blocks = work_blocks(xml, true, &recovered);
    check(recovered && blocks.size() == 2, "HTML");
    auto fixed = xml;
    fixed.replace(fixed.find("&c."), 1, "&amp;");
    check(blocks == work_blocks(fixed, true, &recovered) && !recovered,
          "Blocos, hashes e offsets UTF-8");
    for (const auto &invalid :
         {"<pagina><bloco>pax & fides</pagina>",
          "<!DOCTYPE pagina><pagina>&</pagina>", "<pagina>&copy;</pagina>"}) {
        bool rejected = false;
        try {
            work_blocks(invalid);
        } catch (const std::invalid_argument &) {
            rejected = true;
        }
        check(rejected, "XML corrompido");
    }
    std::ofstream(f.dir / "PL001/text/p-001.txt") << xml;
    std::ofstream(f.dir / "PL001/text/p-002.txt") << "<pagina>";
    sql(R"sql(
CREATE TABLE works(volume_id,work_key,title_raw,author_raw,start_file,end_file,work_order);
INSERT INTO works VALUES('PL001','w','Liber fidei','A','p-001.txt',null,1),('PL001','next','Alia','B','p-002.txt',null,2);
CREATE TABLE resumo_generations(documento,pagina_num INTEGER,run_id INTEGER,id,is_current,status,primary_page_kind,context_reset,context_reset_confidence,segments_json,validation_issues_json,source_conflicts_json,contributors_json,static_analysis_json,ocr_result_id,output_hash,source_hash,tainted_by_page);
INSERT INTO resumo_generations VALUES('PL001',1,7,1,0,'metadata_pending','body',0,0,'[{"kind":"work_start","work_key":"w"}]','["review"]','[]','[]','{}',12,'out','src',null);
CREATE TABLE ocr_results(id INTEGER,volume_id,page_num INTEGER,text_content);
)sql");
    sql("INSERT INTO ocr_results VALUES(12,'PL001',1,'" + xml + "')");
    sql("INSERT INTO works "
        "VALUES('PL001','third','Alia','B','p-001.txt','p-001.txt',3),('PL001',"
        "'missing','Alia','C',null,null,4)");
    SummarySources sources(db, db, db);
    auto report =
        volume_report(sources, "PL001", f.dir.string(), 7, 102, 100, 1);
    const auto &rows = report.at("works");
    check(rows.size() == 4 && report.at("totals").at("candidates") == 1,
          "Inventário");
    check(rows[0].at("end_method") == "next_start" &&
              rows[0].at("html_verified_pages")[0] == 1 &&
              rows[0].at("manifest").at("spans").size() == 2,
          "Candidato");
    check(rows[0].at("candidate_tokens") == rows[0].at("interval_tokens") &&
              rows[0].at("fits_estimate") == false,
          "Janela");
    check(rows[1].at("interval_tokens").is_null() &&
              rows[1].at("fits_estimate").is_null(),
          "XML inválido");
    check(rows[2].at("shared_pages")[0] == 1 &&
              rows[2].at("status") == "blocked",
          "Sobreposição");
    check(rows[3].at("blockers")[0] == "missing_start", "Obra sem início");
    std::println("kg-volume OK");
} catch (const std::exception &e) {
    std::println(stderr, "kg-volume test: {}", e.what());
    return 1;
}
