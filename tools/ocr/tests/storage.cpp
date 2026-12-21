#!/usr/bin/env -S cxx_execute --package=openssl

import std;
import sqlite3;
import pdfocr.ocr.storage;
import pdfocr.ocr.tesseract;

namespace fs = std::filesystem;
using namespace pdfocr::ocr;

struct TemporaryDirectory {
    fs::path path = fs::temp_directory_path() /
                    std::format("pdfocr-storage-{}", std::random_device{}());

    TemporaryDirectory() {
        if (!fs::create_directory(path)) {
            throw std::runtime_error("Diretório de teste já existe");
        }
    }

    ~TemporaryDirectory() {
        std::error_code error;
        fs::remove_all(path, error);
    }
};

std::string read_file(const fs::path &path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        throw std::runtime_error("Não foi possível abrir " + path.string());
    }
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

void require(bool condition, const char *message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

int main(int argc, char **argv) try {
    if (argc > 3) {
        throw std::invalid_argument("Uso: storage.cpp [imagem PG001-638.png [texto esperado]]");
    }
    const auto tsv = read_file("tests/fixtures/ocr_diff_v2/PG001_638_migne_raw.tsv");
    const auto schema = read_file("ocr-blocos-v1.sql");
    const TemporaryDirectory work;
    const auto path = (work.path / "blocks.db").string();
    const auto db = sqlite3_open(path);
    try {
        OcrStorage uninitialized(path);
        throw std::logic_error("Banco sem esquema aceito");
    } catch (const std::runtime_error &) {
    }
    require(sqlite3_exec(db, schema) == SQLITE_OK, "Falha ao criar esquema");

    OcrStorage storage(path);
    TsvImport input{"PG001", 638,
                    "504f7abd1986eea57e89cf388f55512fd5eb454468f1b7d18831b2c902e9ed26",
                    2480, 3509, "migne", 3, R"({"oem":1})"};
    const auto imported = storage.import_tsv(input, tsv);
    require(imported.rows == 1098, "Contagem total inesperada");

    {
        auto blob = sqlite3_prepare_v2(db, "SELECT tsv, typeof(tsv) FROM tess_run");
        require(sqlite3_step(blob) == SQLITE_ROW, "BLOB TSV ausente");
        const auto stored = sqlite3_column_blob_view(blob, 0);
        require(sqlite3_column_string_view(blob, 1) == "blob" && stored &&
                    std::ranges::equal(*stored,
                                       std::as_bytes(std::span(tsv.data(), tsv.size()))),
                "BLOB TSV difere da entrada");
    }
    {
        auto counts = sqlite3_prepare_v2(db,
            "SELECT level,count(*) FROM tsv_node GROUP BY level ORDER BY level");
        int level = 0;
        for (const auto expected : {1, 18, 23, 117, 939}) {
            ++level;
            require(sqlite3_step(counts) == SQLITE_ROW &&
                        sqlite3_column_int(counts, 0) == level &&
                        sqlite3_column_int(counts, 1) == expected,
                    "Contagem inesperada por nível");
        }
    }
    {
        auto parents = sqlite3_prepare_v2(db, R"(
            SELECT n.conf, n.text, w.conf, w.text
            FROM tsv_node AS w JOIN tsv_node AS n
              ON (n.p,n.r,n.run,n.row_no)=(w.p,w.r,w.run,w.parent_row)
            WHERE w.row_no=5 AND n.row_no=4
        )");
        require(sqlite3_step(parents) == SQLITE_ROW &&
                    sqlite3_column_double(parents, 0) == -1 &&
                    sqlite3_column_string_view(parents, 1).empty() &&
                    std::abs(sqlite3_column_double(parents, 2) - 82.778503) < 0.000001 &&
                    sqlite3_column_string_view(parents, 3) == "1375",
                "Pai, confiança ou texto divergente");
    }

    require(sqlite3_exec(db, R"(
        CREATE TRIGGER reject_word BEFORE INSERT ON tsv_node WHEN NEW.level=5
        BEGIN SELECT RAISE(ABORT,'fixture rejects word'); END
    )") == SQLITE_OK, "Falha ao instalar trigger de teste");
    input.physical_page = 639;
    try {
        storage.import_tsv(input, tsv);
        throw std::logic_error("Falha de inserção não propagada");
    } catch (const sqlite3_error &) {
    }
    {
        auto counts = sqlite3_prepare_v2(db, R"(
            SELECT (SELECT count(*) FROM page), (SELECT count(*) FROM raster),
                   (SELECT count(*) FROM tess_run), (SELECT count(*) FROM tsv_node)
        )");
        require(sqlite3_step(counts) == SQLITE_ROW && sqlite3_column_int(counts, 0) == 1 &&
                    sqlite3_column_int(counts, 1) == 1 && sqlite3_column_int(counts, 2) == 1 &&
                    sqlite3_column_int(counts, 3) == 1098, "Importação parcial após falha");
    }
    require(sqlite3_exec(db, "DROP TRIGGER reject_word") == SQLITE_OK, "Falha ao remover trigger");
    input.physical_page = 638;
    const auto repeat = storage.import_tsv(input, tsv);
    require(repeat.page == imported.page && repeat.raster == imported.raster &&
                repeat.run == imported.run + 1, "Reimportação não preservou página e raster");

    const auto layout = storage.derive_layout(imported);
    require(layout.revision == 1 && !layout.geometry.blocks.empty(), "Revisão não criada");
    require(storage.derive_layout(imported).revision == layout.revision,
            "A mesma execução gerou revisão duplicada");
    {
        auto sources = sqlite3_prepare_v2(db, R"(
            SELECT
                (SELECT count(*) FROM layout),
                (SELECT count(*) FROM block),
                (SELECT count(*) FROM tsv_node n WHERE n.run=1 AND n.level=5
                   AND NOT EXISTS (SELECT 1 FROM line_source s
                                   WHERE (s.p,s.r,s.run,s.row_no)=(n.p,n.r,n.run,n.row_no))),
                (SELECT count(*) FROM line_source s JOIN tsv_node n USING(p,r,run,row_no)
                   WHERE n.level=5 AND NOT EXISTS (
                     SELECT 1 FROM line_source parent
                     WHERE (parent.p,parent.r,parent.v,parent.l,parent.run,parent.row_no)=
                           (s.p,s.r,s.v,s.l,s.run,n.parent_row))),
                (SELECT count(*) FROM line_source s
                   WHERE s.run=1 AND s.row_no=23),
                (SELECT count(*) FROM line WHERE origin='split')
        )");
        require(sqlite3_step(sources) == SQLITE_ROW &&
                    sqlite3_column_int(sources, 0) == 1 &&
                    sqlite3_column_int64(sources, 1) == static_cast<std::int64_t>(layout.geometry.blocks.size()) &&
                    sqlite3_column_int(sources, 2) == 0 && sqlite3_column_int(sources, 3) == 0 &&
                    sqlite3_column_int(sources, 4) == 3 && sqlite3_column_int(sources, 5) == 9,
                "Ordem ou proveniência da revisão divergente");
    }
    require(sqlite3_exec(db, R"(
        CREATE TRIGGER reject_source BEFORE INSERT ON line_source
        BEGIN SELECT RAISE(ABORT,'fixture rejects layout source'); END
    )") == SQLITE_OK, "Falha ao instalar trigger de proveniência");
    input.physical_page = 639;
    try {
        storage.import_tsv_with_layout(input, tsv);
        throw std::logic_error("Falha da revisão não propagada");
    } catch (const sqlite3_error &) {
    }
    {
        auto counts = sqlite3_prepare_v2(db, R"(
            SELECT (SELECT count(*) FROM page), (SELECT count(*) FROM tess_run),
                   (SELECT count(*) FROM layout)
        )");
        require(sqlite3_step(counts) == SQLITE_ROW && sqlite3_column_int(counts, 0) == 1 &&
                    sqlite3_column_int(counts, 1) == 2 && sqlite3_column_int(counts, 2) == 1,
                "Falha de proveniência deixou importação parcial");
    }
    require(sqlite3_exec(db, "DROP TRIGGER reject_source") == SQLITE_OK, "Falha ao remover trigger");
    input.physical_page = 638;

    if (argc >= 2) {
        const auto raw = recognize_raw_file(argv[1], "migne");
        require(raw.text && !raw.text->empty(), "OCR direto não gerou texto");
        if (argc == 3) {
            require(*raw.text == read_file(argv[2]), "OCR direto diverge do texto de referência");
        }
        const auto recognized = storage.import_tsv(input, raw.tsv);
        require(recognized.rows > 1 && recognized.run == repeat.run + 1,
                "Falha ao armazenar TSV do OCR direto");
        std::println("OCR direto PG001:638: {} nós TSV", recognized.rows);
    }
    auto foreign_keys = sqlite3_prepare_v2(db, "PRAGMA foreign_key_check");
    require(sqlite3_step(foreign_keys) == SQLITE_DONE, "Chaves estrangeiras inválidas");
} catch (const std::exception &error) {
    std::println(stderr, "{}", error.what());
    return 1;
}
