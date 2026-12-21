#!/usr/bin/env -S cxx_execute

import std;
import pdfocr.ocr.columns;
import pdfocr.ocr.xml;

namespace {
using namespace pdfocr::ocr;

constexpr std::string_view scaffold =
    "1\t1\t0\t0\t0\t0\t0\t0\t1000\t300\t-1\t\n"
    "2\t1\t1\t0\t0\t0\t0\t0\t1000\t300\t-1\t\n"
    "3\t1\t1\t1\t0\t0\t0\t0\t1000\t300\t-1\t\n";

struct Word {
    int x, width;
    std::string_view text;
};

void line(std::string &tsv, int n, int y, std::initializer_list<Word> words) {
    const int left = std::ranges::min(words, {}, &Word::x).x;
    int right = left;
    for (const auto &word : words) {
        right = std::max(right, word.x + word.width);
    }
    tsv += std::format("4\t1\t1\t1\t{}\t0\t{}\t{}\t{}\t20\t-1\t\n",
                       n, left, y, right - left);
    int word_no = 0;
    for (const auto &word : words) {
        tsv += std::format("5\t1\t1\t1\t{}\t{}\t{}\t{}\t{}\t20\t90\t{}\n",
                           n, ++word_no, word.x, y, word.width, word.text);
    }
}

void require(bool condition, const char *message) {
    if (!condition) {
        throw std::runtime_error(message);
    }
}

ColumnLayout read_facsimile(const char *path) {
    std::ifstream in(path, std::ios::binary);
    require(in.is_open(), "TSV de controle ausente");
    const std::string tsv{std::istreambuf_iterator<char>(in), {}};
    return repair_columns(tsv, 2480, 3509);
}

void check_facsimiles() {
    const auto page = read_facsimile("tests/fixtures/ocr_diff_v2/PG001_638_migne_raw.tsv");
    const std::array merged{23, 296, 562};
    std::set<int> words;
    std::map<int, std::set<ColumnZone>> repaired;
    bool seen_body = false;
    for (const auto &block : page.blocks) {
        seen_body |= block.zone == ColumnZone::left || block.zone == ColumnZone::right;
        for (const auto &item : block.lines) {
            if (item.text == "1375" || item.text == "1246") {
                require(!seen_body, "Numeração do cabeçalho deslocada para o corpo");
            }
            if (std::ranges::contains(merged, item.source_line)) {
                repaired[item.source_line].insert(block.zone);
            }
            for (int word : item.source_words) {
                require(words.insert(word).second, "Palavra duplicada em PG001:638");
            }
        }
    }
    require(words.size() == 939, "Palavra perdida em PG001:638");
    const std::set zones{ColumnZone::left, ColumnZone::right, ColumnZone::gutter};
    for (int row : merged) {
        require(repaired[row] == zones, "Linha fundida de PG001:638 não foi separada");
    }

    const auto two = read_facsimile("tests/fixtures/migne_hints/PG001_129_migne_raw.tsv");
    require(!two.multiple_gutters &&
                std::ranges::contains(two.blocks, ColumnZone::left, &EditorialBlock::zone) &&
                std::ranges::contains(two.blocks, ColumnZone::right, &EditorialBlock::zone),
            "PG001:129 deveria produzir duas colunas");
    const auto three = read_facsimile("tests/fixtures/migne_hints/PG001_018_migne_raw.tsv");
    require(three.multiple_gutters, "PG001:18 requer revisão de múltiplas colunas");
    int previous = 0;
    for (const auto &block : three.blocks) {
        require(block.zone == ColumnZone::common, "PG001:18 recebeu colunas especulativas");
        for (const auto &row : block.lines) {
            require(row.source_line > previous, "PG001:18 perdeu a ordem do TSV");
            previous = row.source_line;
        }
    }
}
}

int main() try {
    std::string tsv(scaffold);
    line(tsv, 1, 30, {{200, 120, "Título"}, {340, 310, "&"}, {680, 120, "comum"}});
    line(tsv, 2, 70, {{80, 290, "left1"}, {650, 300, "right1"}});
    line(tsv, 3, 100, {{80, 290, "left2"}, {650, 300, "right2"}});
    line(tsv, 4, 130, {{250, 120, "λόγος"}, {80, 120, "ἄλλος"},
                      {650, 120, "<texto>"}, {810, 110, "&amp;"}});
    line(tsv, 5, 160, {{80, 300, "left4"}});
    line(tsv, 6, 161, {{650, 300, "right4"}});
    line(tsv, 7, 192, {{480, 40, "A"}});
    line(tsv, 8, 220, {{80, 290, "left5"}, {650, 300, "right5"}});
    line(tsv, 9, 270, {{200, 115, "Nota"}, {325, 350, "em"}, {685, 110, "comum"}});

    const auto page = repair_columns(tsv, 1000, 300);
    if (page.blocks.size() != 5) {
        for (const auto &block : page.blocks) {
            std::println(stderr, "zona {}: {}", static_cast<int>(block.zone), block.lines.front().text);
        }
    }
    require(page.blocks.size() == 5, "Esperados título, duas colunas, margem e nota");
    const auto &title = page.blocks[0];
    const auto &left = page.blocks[1];
    const auto &right = page.blocks[2];
    require(title.zone == ColumnZone::common && title.lines.size() == 1 &&
                title.lines[0].text == "Título & comum", "Título transversal foi separado");
    require(left.zone == ColumnZone::left && right.zone == ColumnZone::right &&
                left.lines.size() == 5 && right.lines.size() == 5, "Ordem das colunas incorreta");
    require(left.lines[2].source_line == right.lines[2].source_line &&
                left.lines[2].source_words.size() == 2 && right.lines[2].source_words.size() == 2 &&
                left.lines[2].text == "λόγος ἄλλος" && right.lines[2].text == "<texto> &amp;",
            "Desdobramento, proveniência ou ordem lógica incorretos");
    require(left.lines[2].box.left == 80 && left.lines[2].box.width == 290 &&
                right.lines[2].box.left == 650 && right.lines[2].box.width == 270,
            "Caixas derivadas incorretas");
    std::set<int> words;
    for (const auto &block : page.blocks) {
        for (const auto &item : block.lines) {
            for (int word : item.source_words) {
                require(words.insert(word).second, "Palavra física atribuída duas vezes");
            }
        }
    }
    require(words.size() == 19, "Palavra física perdida");
    require(!page.review_lines.empty(), "Palavra transversal deveria estar sinalizada");

    const auto xml = write_page_xml(page);
    require(xml.contains("<pagina estado=\"com_texto\">") &&
                xml.contains("bbox=\"200,100,800,167\"") &&
                xml.contains("Título &amp; comum") && xml.contains("&lt;texto&gt; &amp;amp;") &&
                xml.contains("left1\nleft2\nλόγος ἄλλος\nleft4\nleft5"),
            "Serialização XML perdeu conteúdo, coordenadas ou escape");

    std::string isolated(scaffold);
    line(isolated, 1, 30, {{100, 200, "Antes"}, {650, 200, "depois"}});
    const auto single = repair_columns(isolated, 1000, 300);
    require(single.blocks.size() == 1 && single.blocks[0].zone == ColumnZone::common,
            "Uma única lacuna não sustenta a separação");

    check_facsimiles();

    const auto empty = repair_columns(scaffold, 1000, 300);
    try {
        write_page_xml(empty);
    } catch (const std::runtime_error &) {
        return 0;
    }
    throw std::runtime_error("TSV sem texto foi publicado como XML");
} catch (const std::exception &error) {
    std::println(stderr, "{}", error.what());
    return 1;
}
