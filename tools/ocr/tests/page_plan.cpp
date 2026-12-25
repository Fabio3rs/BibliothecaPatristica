#!/usr/bin/env -S cxx_execute

import std;
import openai;
import pdfocr.ocr.page_plan;
import pdfocr.ocr.columns;
import pdfocr.ocr.regions;

using namespace pdfocr::ocr;
using Json = openai::Json;

PagePlan sample(const char *path, bool columns = true) {
    std::ifstream input(path);
    const std::string tsv{std::istreambuf_iterator<char>(input), {}};
    int n = 0;
    for (auto row : std::views::split(tsv, '\n')) {
        if (std::string_view(row).starts_with("4\t")) {
            ++n;
        }
    }
    return plan_page(
        tsv, 2480, 3509,
        Json::array({Json::array({1, n, Json::array({"lat", "grc"})})}),
        columns);
}

int main() {
    constexpr auto path = "tests/fixtures/ocr_diff_v2/PG001_638_migne_raw.tsv";
    const auto plan = sample(path);
    std::set<int> words;
    std::map<int, int> fragments;
    for (const auto &t : plan.targets) {
        const auto &line = plan.geometry.blocks[t.block].lines[t.line];
        if (t.split) {
            ++fragments[line.source_line];
        }
        if (line.source_line == 23 && t.original_id != 4) {
            throw std::runtime_error("ID da classificação incorreto");
        }
        for (auto id : line.source_words) {
            if (!words.insert(id).second) {
                throw std::runtime_error("Palavra duplicada");
            }
        }
    }
    if (words.size() != 939 || fragments[23] != 3 || fragments[296] != 3 ||
        fragments[562] != 3) {
        throw std::runtime_error(std::format(
            "PG001:638 palavras={} fragmentos={},{},{}", words.size(),
            fragments[23], fragments[296], fragments[562]));
    }
    for (const auto &r : plan.regions) {
        for (int i = r.first; i <= r.last; ++i) {
            const auto &t = plan.targets[i - 1];
            if ((t.split && r.first != r.last) ||
                t.block + 1 != std::size_t(r.block) || r.profile != "migne") {
                throw std::runtime_error("Região cruza bloco ou fragmento");
            }
        }
    }
    const auto two =
        sample("tests/fixtures/migne_hints/PG001_129_migne_raw.tsv");
    const auto three =
        sample("tests/fixtures/migne_hints/PG001_018_migne_raw.tsv");
    if (!std::ranges::contains(two.geometry.blocks, ColumnZone::left,
                               &EditorialBlock::zone) ||
        !std::ranges::contains(two.geometry.blocks, ColumnZone::right,
                               &EditorialBlock::zone) ||
        !three.geometry.multiple_gutters ||
        !std::ranges::is_sorted(three.targets, {}, &PageTarget::original_id) ||
        !std::ranges::is_sorted(sample(path, false).targets, {},
                                &PageTarget::original_id)) {
        throw std::runtime_error("Ordem das colunas incorreta");
    }
}
