export module pdfocr.ocr.page_plan;

import std;
import openai;
import pdfocr.ocr.layout;
import pdfocr.ocr.columns;
import pdfocr.ocr.tsv;
import pdfocr.ocr.language_ranges;
import pdfocr.ocr.regions;

namespace pdfocr::ocr {

export struct PageTarget {
    std::size_t block, line;
    int original_id;
    std::vector<std::string> languages;
    bool split;
};

export struct PagePlan {
    ColumnLayout geometry;
    std::vector<PageTarget> targets;
    std::vector<Region> regions;
};

namespace {
ColumnLayout original_order(std::span<const TsvNode> nodes, int width,
                            int height) {
    ColumnLayout page{width, height};
    for (const auto &node : nodes) {
        if (node.level == 4) {
            const auto block = *nodes[*node.parent_row - 1].parent_row;
            const Box box{node.left, node.top, node.width, node.height};
            if (page.blocks.empty() ||
                page.blocks.back().source_block != block) {
                const auto &parent = nodes[block - 1];
                page.blocks.push_back(
                    {ColumnZone::common,
                     block,
                     {parent.left, parent.top, parent.width, parent.height},
                     {}});
            }
            page.blocks.back().lines.push_back({box, node.row_no, {}, {}});
        } else if (node.level == 5) {
            page.blocks.back().lines.back().source_words.push_back(node.row_no);
        }
    }
    return page;
}
} // namespace

// The ordinal of each level-4 node is the detector ID, independent of column
// order.
export PagePlan plan_page(std::string_view tsv, int width, int height,
                          const openai::Json &classification,
                          bool columns = true) {
    const auto nodes = read_tsv_lossless(tsv, width, height);
    std::map<int, int> ids;
    int count = 0;
    for (const auto &node : nodes) {
        if (node.level == 4) {
            ids.emplace(node.row_no, ++count);
        }
    }
    const auto ranges = validate_language_ranges(classification.dump(), count);
    std::vector<std::vector<std::string>> labels(count + 1);
    for (const auto &range : ranges) {
        for (int id = range[0].get<int>(); id <= range[1].get<int>(); ++id) {
            labels[id] = range[2].get<std::vector<std::string>>();
        }
    }

    ColumnLayout geometry{width, height};
    if (columns) {
        geometry = repair_columns(nodes, width, height, true);
    }
    // Marginal notes must not interrupt a single column sorted by baseline.
    if (!columns ||
        !std::ranges::any_of(geometry.blocks, [](const auto &block) {
            return block.zone == ColumnZone::left ||
                   block.zone == ColumnZone::right;
        })) {
        const bool multiple = geometry.multiple_gutters;
        geometry = original_order(nodes, width, height);
        geometry.multiple_gutters = multiple;
    }
    std::map<int, int> occurrences;
    std::set<int> seen_words;
    for (const auto &block : geometry.blocks) {
        for (const auto &line : block.lines) {
            ++occurrences[line.source_line];
            for (const int word : line.source_words) {
                if (!seen_words.insert(word).second) {
                    throw std::runtime_error(
                        "Palavra de origem duplicada na reconstrução");
                }
            }
        }
    }
    for (const auto &node : nodes) {
        if (node.level == 5 && !seen_words.contains(node.row_no)) {
            throw std::runtime_error(
                "Palavra de origem perdida na reconstrução");
        }
    }
    Layout derived;
    auto projected = openai::Json::array();
    std::vector<PageTarget> targets;
    for (std::size_t b = 0; b < geometry.blocks.size(); ++b) {
        auto &block = geometry.blocks[b];
        for (std::size_t l = 0; l < block.lines.size(); ++l) {
            auto &line = block.lines[l];
            line.text.clear();
            const int id = ids.at(line.source_line);
            const bool split = occurrences.at(line.source_line) > 1;
            targets.push_back({b, l, id, labels[id], split});
            derived.lines.push_back({static_cast<int>(b + 1), line.box, split});
            ++derived.count;
            projected.push_back({derived.count, derived.count, labels[id]});
        }
    }
    return {std::move(geometry), std::move(targets),
            plan_regions(derived, projected, true, true)};
}
} // namespace pdfocr::ocr
