#!/usr/bin/env -S cxx_execute

import std;
import pdfocr.ocr.tsv;

using pdfocr::ocr::read_tsv_lossless;

int main() {
    const std::string rows =
        "1\t7\t0\t0\t0\t0\t0\t0\t100\t100\t-1\t\r\n"
        "2\t7\t1\t0\t0\t0\t10\t10\t80\t60\t-1\t\r\n"
        "3\t7\t1\t1\t0\t0\t10\t10\t80\t20\t-1\t\r\n"
        "4\t7\t1\t1\t1\t0\t10\t10\t80\t20\t-1\t\r\n"
        "5\t7\t1\t1\t1\t1\t10\t10\t25\t20\t88.25\tλόγος\tא\r\n"
        "3\t7\t1\t2\t0\t0\t10\t40\t80\t20\t-1\t\r\n"
        "4\t7\t1\t2\t1\t0\t10\t40\t80\t20\t-1\t\r\n"
        "5\t7\t1\t2\t1\t1\t10\t40\t25\t20\t90.5\t";
    const std::string headed =
        "level\tpage_num\tblock_num\tpar_num\tline_num\tword_num\tleft\t"
        "top\twidth\theight\tconf\ttext\r\n" + rows;
    for (const auto *input : {&rows, &headed}) {
        const auto nodes = read_tsv_lossless(*input, 100, 100);
        if (nodes.size() != 8 || nodes.front().parent_row || nodes.front().page_num != 7 ||
            nodes[4].parent_row != 4 || nodes[4].confidence != 88.25 ||
            nodes[4].text != "λόγος\tא" || nodes[5].parent_row != 2 ||
            nodes[7].parent_row != 7 || !nodes[7].text.empty()) {
            throw std::runtime_error("TSV válido interpretado incorretamente");
        }
    }

    const std::string root = rows.substr(0, rows.find('\n') + 1);
    for (const auto &bad : {std::string{}, root + root,
                            root + "3\t7\t1\t1\t0\t0\t0\t0\t1\t1\t-1\t",
                            root + "2\t8\t1\t0\t0\t0\t0\t0\t1\t1\t-1\t",
                            root + "2\t7\t1\t0\t0\t0\t100\t0\t1\t1\t-1\t",
                            root + "2\t7\t1\t0\t0\t0\t0\t0\t1\t1\tnan\t",
                            root + "2\t7\t1\t0\t0\t0\t0\t0\t1\t1\t-1"}) {
        try {
            read_tsv_lossless(bad, 100, 100);
        } catch (const std::runtime_error &error) {
            if (std::string_view(error.what()).starts_with("TSV linha ")) {
                continue;
            }
            throw;
        }
        throw std::runtime_error("TSV inválido aceito");
    }
}
