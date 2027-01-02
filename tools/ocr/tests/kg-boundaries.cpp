#!/usr/bin/env -S cxx_execute --package=openssl

import std;
import sqlite3;
import nlohmann_json;
import pdfocr.ocr.kg_summaries;
import pdfocr.ocr.kg_boundaries;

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
                   std::format("kg-boundaries-{}", std::random_device{}());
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
    Fixture f;
    const std::string db = (f.dir / "test.db").string();
    auto con = sqlite3_open_v2(db, SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE);
    const auto sql = [&](const std::string &statement) {
        int rc = sqlite3_exec(con, statement);
        if (rc != SQLITE_OK) {
            throw sqlite3_error(rc, con.get());
        }
    };
    const std::string prefix = "Λόγος.\n  ";
    const std::string xml =
        "<pagina><bloco tipo=\"cabecalho\">Liber fidei</bloco><bloco "
        "tipo=\"titulo\">LIBER FIDEI</bloco><bloco tipo=\"texto_principal\">" +
        prefix +
        "(a) EXEMPLUM FIDEI.\nTestis</bloco><bloco "
        "tipo=\"rodape\">123</bloco></pagina>";
    const auto file = f.dir / "PL001/text/p-001.txt";
    std::ofstream(file) << xml;
    std::ofstream(f.dir / "PL001/text/p-002.txt") << xml;
    sql(R"sql(
CREATE TABLE works(volume_id,work_key,title_raw,author_raw,start_file,end_file,work_order);
INSERT INTO works VALUES('PL001','w','Liber fidei','A','p-001.txt',null,1),('PL001','next','Alia','B','p-002.txt',null,2);
CREATE TABLE resumo_generations(documento,pagina_num INTEGER,run_id INTEGER,id,is_current,status,primary_page_kind,context_reset,context_reset_confidence,segments_json,validation_issues_json,source_conflicts_json,contributors_json,static_analysis_json,ocr_result_id,output_hash,source_hash,tainted_by_page);
INSERT INTO resumo_generations VALUES('PL001',1,7,1,0,'metadata_pending','body',0,0,'[{"kind":"work_start","work_key":"w"}]','["review"]','[]','[]','{}',12,'out','src',null);
CREATE TABLE ocr_results(id INTEGER,volume_id,page_num INTEGER,text_content);
)sql");
    sql("INSERT INTO ocr_results VALUES(12,'PL001',1,'" + xml + "')");
    SummarySources sources(db, db, db);
    auto report = [&](int run = 0) {
        return boundary_report(sources, "PL001", "w", f.dir.string(), run);
    };
    const auto result = report();
    const auto &spans = result.at("manifest").at("spans");
    check(result.at("end_method") == "next_start" && result.at("last") == 1,
          "próximo início");
    check(spans.size() == 3 && spans.at(0).at("block_id") == "b2",
          "título e exclusões");
    check(spans.at(1).at("end_byte") == prefix.size() &&
              spans.at(2).at("start_byte") == prefix.size() &&
              spans.at(2).at("section") == "s2",
          "fronteira UTF-8");
    check(report(8).at("manifest").is_null(), "run ausente");
    std::ofstream(file) << xml << "\n";
    check(report(7).at("pages").at(0).at("summary").at("ocr_match") ==
                  "mismatch" &&
              report().at("manifest").is_null(),
          "OCR divergente");
    std::ofstream(file) << xml;
    sql("UPDATE resumo_generations SET tainted_by_page=1");
    check(report().at("manifest").is_null(), "resumo contaminado");
    sql("UPDATE resumo_generations SET "
        "tainted_by_page=null,segments_json='[]'");
    check(report().at("manifest").is_null(), "título sem confirmação");
    std::println("kg-boundaries OK");
} catch (const std::exception &e) {
    std::println(stderr, "kg-boundaries test: {}", e.what());
    return 1;
}
