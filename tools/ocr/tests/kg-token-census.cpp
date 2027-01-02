#!/usr/bin/env -S cxx_execute --package=openssl --package=tiktokencxx --package=libpcre2-8

import std;
import sqlite3;
import nlohmann_json;
import pdfocr.ocr.kg_token_census;
import pdfocr.ocr.kg_summaries;
import pdfocr.ocr.kg_volume;
import pdfocr.ocr.kg_spans;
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
                    std::format("kg-token-census-{}", std::random_device{}());
    Fixture() { check(fs::create_directory(path), "Diretório"); }
    ~Fixture() {
        std::error_code ec;
        fs::remove_all(path, ec);
    }
};
} // namespace
int main() try {
    Fixture f;
    auto root = f.path / "corpus";
    auto dir = root / "PL001" / "text";
    fs::create_directories(dir);
    fs::create_directories(root / "PG007.01" / "text");
    fs::create_directories(root / "PL115-1" / "text");
    fs::create_directories(root / "PO002");
    S xml =
        R"(<pagina><bloco script="latino" idioma="la">pax</bloco><bloco script="grego">Λόγος</bloco></pagina>)";
    std::ofstream(dir / "p-001.txt") << xml;
    std::ofstream(dir / "p-002.txt") << "<pagina/>";
    std::ofstream(dir / "p-004.txt") << "<pagina>";
    std::ofstream(dir / "other.txt") << "<pagina>fides</pagina>";
    std::ofstream(root / "PG007.01/text/a-1.txt")
        << "<pagina>pax & fides</pagina>";
    std::ofstream(root / "PL115-1/text/a-1.txt") << xml;
    std::ofstream(root / "PL115-1/text/b-1.txt") << xml;
    CensusOptions o{.corpus = root.string(),
                    .database = (f.path / "cache.db").string(),
                    .index = (f.path / "index.db").string(),
                    .all = true};
    {
        auto db = sqlite3_open_v2(o.index,
                                  SQLITE_OPEN_READWRITE | SQLITE_OPEN_CREATE);
        check(sqlite3_exec(db, R"sql(
        CREATE TABLE works(volume_id,work_key,title_raw,author_raw,work_order,start_file,end_file);
        INSERT INTO works VALUES('PL001','a','A','H',1,'p-001.txt','p-002.txt'),
        ('PL001','b','B','H',2,'p-002.txt','p-004.txt'),('PL001','c','C','H',3,null,null);
        )sql") == SQLITE_OK,
              "índice");
    }
    auto run = [&] { return token_census(o); };
    auto initial = run();
    auto totals = initial.at("totals");
    check(initial.at("volumes").size() == 3 &&
              initial.at("without_text_directory").size() == 1 &&
              totals.at("files") == 7 && totals.at("empty") == 1 &&
              totals.at("invalid") == 1 && totals.at("ambiguous_files") == 3 &&
              totals.at("html_verified") == 1 && totals.at("cached") == 0,
          "Inventário");
    check(run().at("totals").at("cached") == 7, "Retomada");
    o.volume = "PL001";
    reject(run);
    o.all = false;
    summaries::Reader query(o.database);
    auto sql = [&](const S &s) { return query.rows(s, {}).at(0); };
    check(sql("SELECT json_array(tokens,status) FROM census_pages WHERE "
              "volume='PL001' AND page=1") == J::array({6, "ok"}),
          "Separadores");
    check(sql("SELECT json_array(script,language,tokens) FROM census_blocks "
              "WHERE volume='PL001' AND page=1 AND block_id='b1'") ==
              J::array({"latino", "la", 2}),
          "Metadados");
    check(sql("SELECT json_array(basis,tokens) FROM census_works WHERE "
              "work_key='b'") == J::array({"incomplete", nullptr}),
          "Lacuna");
    auto block = work_blocks(xml).at(0);
    block.erase("text");
    block["page"] = 1;
    block["section"] = "s1";
    J m = {{"schema_version", "kg-work-manifest-v1"},
           {"basis", "kg-ocr-model-text-1"},
           {"work_key", "a"},
           {"volume", "PL001"},
           {"spans", J::array({block})}};
    J bounds = {{"schema_version", "kg-boundaries-v2"}, {"volume", "PL001"}};
    bounds["works"].push_back({{"work_key", "a"},
                               {"status", "candidate"},
                               {"blockers", J::array()},
                               {"manifest", m}});
    o.boundaries = (f.path / "bounds.json").string();
    std::ofstream(o.boundaries) << bounds.dump();
    run();
    check(sql("SELECT json_array(basis,tokens) FROM census_works WHERE "
              "work_key='a'") == J::array({"candidate_spans", 2}),
          "Manifesto");
    std::ofstream(dir / "p-001.txt") << "<pagina>amor</pagina>";
    reject(run);
    check(sql("SELECT json_array(tokens) FROM census_pages WHERE "
              "volume='PL001' AND page=1") == J::array({6}),
          "Rollback");
    o.boundaries.clear();
    fs::remove(dir / "other.txt");
    auto updated = run().at("volumes").at(0);
    check(updated.at("removed") == 1 && updated.at("cached") == 2 &&
              updated.at("internal_gaps") == 1,
          "Alteração e remoção");
    S words;
    for (int i = 0; i < 5500; ++i) {
        words += " a";
    }
    std::ofstream(dir / "p-001.txt")
        << "<pagina><bloco>" << words << "</bloco><bloco>" << words
        << "</bloco></pagina>";
    auto sim = run().at("totals").at("physical_calls");
    check(sim.at("8000") == 2 && sim.at("10000") == 2 && sim.at("12000") == 1 &&
              sim.at("elastic") == 1,
          "Elasticidade");
    std::println("kg-token-census OK");
} catch (const std::exception &e) {
    std::println(stderr, "kg-token-census test: {}", e.what());
    return 1;
}
