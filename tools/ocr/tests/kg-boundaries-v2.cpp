#!/usr/bin/env -S cxx_execute --package=openssl --package=tiktokencxx --package=libpcre2-8

import std;
import sqlite3;
import nlohmann_json;
import pdfocr.ocr.kg_summaries;
import pdfocr.ocr.kg_boundaries_v2;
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
                   std::format("kg-boundaries-v2-{}", std::random_device{}());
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
    const std::string xml = R"xml(<pagina>
<bloco tipo="cabecalho">55 FIDES CHRISTI 56</bloco>
<bloco tipo="cabecalho">FIDES CHRISTI</bloco>
<bloco tipo="texto_principal">LIBER PRIMUS.
Λόγος, pax.
LIBER SECUNDUS.
Caritas est.</bloco>
<bloco tipo="rodape">HYMNUS FILIAE
Lucis largitor.</bloco>
</pagina>)xml";
    std::ofstream(f.dir / "PL001/text/p-001.txt") << xml;
    sql(R"sql(
CREATE TABLE works(volume_id,work_key,title_raw,author_raw,start_file,end_file,work_order);
INSERT INTO works VALUES('PL001','a','Christi fides','A','p-001.txt','p-001.txt',1),('PL001','b','Hymnus filiæ','B','p-001.txt','p-001.txt',2),('PL001','c','Missing','B',null,null,3);
CREATE TABLE index_sections(section_key,volume_id);
INSERT INTO index_sections VALUES('f','PL001'),('x','PL002');
CREATE TABLE index_entries(id,section_key,entry_raw,target_raw,target_file);
INSERT INTO index_entries VALUES(1,'x','Christi fides',null,'p-001.txt'),(2,'f','Fides Christl',null,'p-001.txt');
CREATE TABLE alphabetical_sections(section_key,volume_id);
INSERT INTO alphabetical_sections VALUES('f','PL001'),('x','PL002');
CREATE TABLE alphabetical_entries(entry_key,section_key,entry_raw);
INSERT INTO alphabetical_entries VALUES('a','f','Christi fides. 56'),('b','x','Hymnus filiae.');
CREATE TABLE resumo_generations(documento,pagina_num INTEGER,run_id INTEGER,id,is_current,status,primary_page_kind,context_reset,context_reset_confidence,segments_json,validation_issues_json,source_conflicts_json,contributors_json,static_analysis_json,ocr_result_id,output_hash,source_hash,tainted_by_page);
CREATE TABLE ocr_results(id INTEGER,volume_id,page_num INTEGER,text_content);
INSERT INTO resumo_generations VALUES('PL001',1,7,1,1,'valid','body',0,0,'[{"kind":"title_page","work_key":"a"},{"kind":"work_start","work_key":"b"}]','[]','[]','[]','{}',12,'out','src',null);
)sql");
    sql("INSERT INTO ocr_results VALUES(12,'PL001',1,'" + xml + "')");
    SummarySources sources(db, db, db);
    auto simulate = [&](int budget) {
        return boundaries_v2(sources, db, db, "PL001", f.dir.string(), 7,
                             budget + 100, 90, 10);
    };
    auto result = simulate(2000);
    const auto &rows = result.at("works");
    const auto &a = rows.at(0), &b = rows.at(1);
    check(a.at("index_link").at("id") == "2" &&
              a.at("alphabetical_mentions").size() == 1 &&
              b.at("alphabetical_mentions").empty(),
          "Vínculos por volume e tolerância OCR");
    check(a.at("start").at("block_id") == "b2" &&
              b.at("start").at("block_id") == "b4",
          "Cabeçalho e rodapé");
    check(a.at("until_work") == "b" &&
              a.at("start").at("summary_match") == true,
          "Página compartilhada");
    check(rows.at(2).at("status") == "blocked", "Sem início");
    const auto &spans = a.at("manifest").at("spans");
    check(spans.size() == 3 &&
              spans.at(1).at("end_byte") == spans.at(2).at("start_byte") &&
              spans.at(2).at("section") == "s2",
          "Corte UTF-8 sem lacuna");
    auto plan = a.at("plan");
    check(plan.at("calls").size() == 1 && plan.at("sections").size() == 2,
          "Agrupamento");
    int budget = plan.at("sections").at(0).at("tokens").get<int>();
    auto tight = simulate(budget);
    auto calls = tight.at("works").at(0).at("plan").at("calls");
    check(calls.size() == 2 && calls.at(0).at("span_end") == 2 &&
              calls.at(1).at("span_begin") == 2,
          "Corte por livro");
    auto blocked = simulate(1).at("works").at(0);
    check(blocked.at("manifest").is_null() &&
              blocked.at("blockers").at(0) == "oversized_span",
          "Bloco excedente");
    std::println("kg-boundaries-v2 OK");
} catch (const std::exception &e) {
    std::println(stderr, "kg-boundaries-v2 test: {}", e.what());
    return 1;
}
