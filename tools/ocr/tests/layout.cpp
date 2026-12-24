#!/usr/bin/env -S cxx_execute

import std;
import pdfocr.ocr.layout;

int main() {
    const std::string rows =
        "1\t1\t0\t0\t0\t0\t0\t0\t100\t100\t-1\t\n"
        "4\t1\t1\t1\t1\t0\t10\t20\t40\t10\t-1\t\n"
        "5\t1\t1\t1\t1\t1\t10\t20\t20\t10\t90\tλόγος\n";
    std::istringstream raw(rows);
    std::istringstream headed(
        "level\tpage_num\tblock_num\tpar_num\tline_num\tword_num\t"
        "left\ttop\twidth\theight\tconf\ttext\n" + rows);
    const auto layout = pdfocr::ocr::read_layout(raw, 100, 100);
    const auto reference = pdfocr::ocr::read_layout(headed, 100, 100);
    if (layout.count != 1 || reference.count != 1 ||
        !layout.table.ends_with("L1 B1 10 20 40 10 50 0\n") ||
        layout.table != reference.table) {
        return 1;
    }

    std::istringstream invalid(rows);
    try {
        pdfocr::ocr::read_layout(invalid, 99, 100);
    } catch (const std::runtime_error &) {
        return 0;
    }
    return 1;
}
