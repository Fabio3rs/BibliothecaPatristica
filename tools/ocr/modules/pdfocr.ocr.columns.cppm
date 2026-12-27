export module pdfocr.ocr.columns;

import std;
import pdfocr.ocr.layout;
import pdfocr.ocr.tsv;

namespace pdfocr::ocr {

export enum class ColumnZone { common, left, right, gutter };

export struct EditorialLine {
    Box box;
    int source_line;
    std::vector<int> source_words;
    std::string text;
    std::optional<double> alignment = std::nullopt;
    int candidate_block = 0;
    std::string candidate_type = {};
    std::optional<double> candidate_proximity = std::nullopt;
    bool aligned = false;
    bool contextual = false;
    std::optional<std::pair<std::size_t, std::size_t>> reference_span = std::nullopt;
};

export struct EditorialBlock {
    ColumnZone zone;
    int source_block;
    Box box;
    std::vector<EditorialLine> lines;
    std::string script = "desconhecido";
    std::string tipo = "outro";
    std::string editorial_status = "disabled";
    bool editorial_continuation = false;
    bool line_alignment = false;
    int editorial_source = 0;
    double text_support = 0;
    std::optional<double> proximity = std::nullopt;
};

export struct ColumnLayout {
    int width, height;
    std::vector<EditorialBlock> blocks;
    std::vector<int> review_lines;
    bool multiple_gutters = false;
};

namespace {
struct RawLine {
    const TsvNode *node;
    int block;
    std::vector<const TsvNode *> words;
};

int right(Box box) { return box.left + box.width; }
int bottom(Box box) { return box.top + box.height; }
int right(const TsvNode &node) { return node.left + node.width; }

Box bounds(Box a, Box b) {
    const int x = std::min(a.left, b.left);
    const int y = std::min(a.top, b.top);
    return {x, y, std::max(right(a), right(b)) - x, std::max(bottom(a), bottom(b)) - y};
}

Box box_of(const TsvNode &node) {
    return {node.left, node.top, node.width, node.height};
}

bool has_multiple_gutters(std::span<const TsvNode> nodes, int width, int line_height) {
    std::vector<Box> candidates;
    const auto overlap_required = 6LL * line_height;
    for (const auto &node : nodes) {
        if (node.level == 2 && node.width >= width / 8 && node.height >= overlap_required) {
            candidates.push_back(box_of(node));
        }
    }
    std::ranges::sort(candidates, {}, &Box::left);
    for (const auto left : candidates) {
        for (const auto middle : candidates) {
            if (middle.left - right(left) < line_height / 3 + 1) {
                continue;
            }
            const auto top = std::max(left.top, middle.top);
            const auto end = std::min(bottom(left), bottom(middle));
            if (end - top < overlap_required) {
                continue;
            }
            for (const auto rightmost : candidates) {
                if (rightmost.left - right(middle) >= line_height / 3 + 1 &&
                    std::min(end, bottom(rightmost)) - std::max(top, rightmost.top)
                        >= overlap_required) {
                    return true;
                }
            }
        }
    }
    return false;
}

int center_y(const RawLine &line) {
    return line.node->top + line.node->height / 2;
}

struct Sides {
    bool left = false;
    bool right = false;
    bool crosses = false;
};

Sides sides_at(const RawLine &line, int x, int min_extent, int min_gap,
               const TsvNode *gutter_word = nullptr) {
    int left_edge = x;
    int left_end = 0;
    int right_start = std::numeric_limits<int>::max();
    int right_edge = x;
    bool crosses = false;
    for (const auto *word : line.words) {
        if (word == gutter_word) {
            continue;
        }
        if (right(*word) <= x) {
            left_edge = std::min(left_edge, word->left);
            left_end = std::max(left_end, right(*word));
        } else if (word->left >= x) {
            right_start = std::min(right_start, word->left);
            right_edge = std::max(right_edge, right(*word));
        } else {
            crosses = true;
        }
    }
    const bool left = x - left_edge >= min_extent && left_end > left_edge;
    const bool right = right_edge - x >= min_extent && right_edge > right_start;
    if (left && right && right_start - left_end < min_gap) {
        crosses = true;
    }
    return {left, right, crosses};
}

const TsvNode *gutter_marker(const RawLine &line, int x, int height) {
    constexpr std::string_view labels = "ABCDabcd0123456789";
    const TsvNode *candidate = nullptr;
    for (const auto *word : line.words) {
        if (word->text.size() == 1 && labels.contains(word->text.front()) &&
            word->width <= height && std::abs(word->left + word->width / 2 - x) <= height) {
            if (candidate) {
                return nullptr;
            }
            candidate = word;
        }
    }
    return candidate;
}

std::vector<RawLine> collect_lines(std::span<const TsvNode> nodes) {
    std::vector<RawLine> lines;
    for (const auto &node : nodes) {
        if (node.level == 4) {
            const auto &paragraph = nodes[*node.parent_row - 1];
            lines.push_back({&node, *paragraph.parent_row, {}});
        } else if (node.level == 5) {
            lines.back().words.push_back(&node);
        }
    }
    std::ranges::stable_sort(lines, {}, center_y);
    return lines;
}

std::optional<int> separator(std::span<const RawLine> nearby, const RawLine &line,
                             int width, int height, bool conservative) {
    const int min_extent = std::max(1, width / 9);
    const int min_gap = std::max(1, height);
    const int step = std::max(1, width / 100);
    int best = 0;
    std::optional<int> position;
    for (int x = width / 2 - width / 5; x <= width / 2 + width / 5; x += step) {
        int left = 0;
        int right = 0;
        int paired = 0, crossing = 0;
        for (const auto &other : nearby) {
            if (&other == &line) {
                continue;
            }
            const auto vote = sides_at(other, x, min_extent, min_gap);
            if (vote.crosses) {
                ++crossing;
                continue;
            }
            left += vote.left;
            right += vote.right;
            paired += vote.left && vote.right;
        }
        // A few aligned word spaces in otherwise continuous text are not a gutter.
        if (std::min(left, right) < 2 || (conservative && crossing >= std::min(left, right))) {
            continue;
        }
        const int score = std::min(left, right) + paired;
        if (score > best || (score == best && position &&
                             std::abs(x - width / 2) < std::abs(*position - width / 2))) {
            best = score;
            position = x;
        }
    }
    return position;
}

bool body_started(std::span<const RawLine> earlier, int x, int min_extent, int min_gap) {
    bool left = false;
    bool right = false;
    for (const auto &line : earlier) {
        const auto sides = sides_at(line, x, min_extent, min_gap);
        if (!sides.crosses) {
            left |= sides.left;
            right |= sides.right;
        }
    }
    return left && right;
}

EditorialLine collect(const RawLine &line, ColumnZone zone, int x,
                      const TsvNode *gutter_word = nullptr) {
    EditorialLine result{box_of(*line.node), line.node->row_no, {}, {}};
    for (const auto *word : line.words) {
        if ((zone == ColumnZone::left && (word == gutter_word || right(*word) > x)) ||
            (zone == ColumnZone::right &&
             (word == gutter_word || word->left < x || right(*word) <= x)) ||
            (zone == ColumnZone::gutter && gutter_word && word != gutter_word)) {
            continue;
        }
        const auto box = box_of(*word);
        result.box = result.source_words.empty() ? box : bounds(result.box, box);
        result.source_words.push_back(word->row_no);
        if (!word->text.empty()) {
            if (!result.text.empty()) {
                result.text += ' ';
            }
            result.text += word->text;
        }
    }
    return result;
}

void append(std::vector<EditorialBlock> &blocks, const RawLine &raw,
            ColumnZone zone, EditorialLine line) {
    if (blocks.empty() || blocks.back().source_block != raw.block || blocks.back().zone != zone) {
        blocks.push_back({zone, raw.block, line.box, {}});
    }
    auto &block = blocks.back();
    block.box = bounds(block.box, line.box);
    block.lines.push_back(std::move(line));
}
}

// As caixas e a ordem dos nós pertencem ao mesmo TSV validado.
export ColumnLayout repair_columns(std::span<const TsvNode> nodes, int width, int height,
                                    bool conservative) {
    auto lines = collect_lines(nodes);
    ColumnLayout layout{width, height, {}, {}, false};
    std::vector<int> heights;
    for (const auto &line : lines) {
        if (!line.words.empty() && line.node->height > 0) {
            heights.push_back(line.node->height);
        }
    }
    if (heights.empty()) {
        return layout;
    }
    auto median = heights.begin() + heights.size() / 2;
    std::ranges::nth_element(heights, median);
    const int line_height = *median;
    if (has_multiple_gutters(nodes, width, line_height)) {
        layout.multiple_gutters = true;
        std::ranges::sort(lines, {}, [](const auto &line) { return line.node->row_no; });
        for (const auto &line : lines) {
            if (line.words.empty()) {
                layout.review_lines.push_back(line.node->row_no);
                continue;
            }
            append(layout.blocks, line, ColumnZone::common, collect(line, ColumnZone::common, 0));
        }
        return layout;
    }
    const int min_extent = std::max(1, width / 9);
    const auto radius = 8LL * line_height;
    std::vector<EditorialBlock> left, right_lane, narrow;
    const auto flush = [&] {
        for (auto *lane : {&left, &right_lane, &narrow}) {
            std::move(lane->begin(), lane->end(), std::back_inserter(layout.blocks));
            lane->clear();
        }
    };
    for (const auto &line : lines) {
        if (line.words.empty()) {
            layout.review_lines.push_back(line.node->row_no);
            continue;
        }
        const auto y = center_y(line);
        const auto first = std::ranges::lower_bound(lines, y - radius, {}, center_y);
        const auto last = std::ranges::upper_bound(lines, y + radius, {}, center_y);
        const auto x = separator(std::span(first, last), line, width, line_height, conservative);
        if (x) {
            const auto *marker = gutter_marker(line, *x, line_height);
            const auto sides = sides_at(line, *x, min_extent, line_height, marker);
            const auto earlier_end = std::ranges::lower_bound(lines, y, {}, center_y);
            if (line.node->width < min_extent &&
                !body_started(std::span(first, earlier_end), *x, min_extent, line_height)) {
                flush();
                append(layout.blocks, line, ColumnZone::common, collect(line, ColumnZone::common, 0));
                continue;
            }
            if (sides.left && sides.right && !sides.crosses) {
                append(left, line, ColumnZone::left, collect(line, ColumnZone::left, *x, marker));
                append(right_lane, line, ColumnZone::right,
                       collect(line, ColumnZone::right, *x, marker));
                if (marker) {
                    append(narrow, line, ColumnZone::gutter,
                           collect(line, ColumnZone::gutter, *x, marker));
                }
                continue;
            }
            if (marker && line.words.size() == 1) {
                append(narrow, line, ColumnZone::gutter, collect(line, ColumnZone::gutter, *x));
                continue;
            }
            if (std::ranges::all_of(line.words, [&](auto word) { return right(*word) <= *x; })) {
                append(left, line, ColumnZone::left, collect(line, ColumnZone::left, *x));
                continue;
            }
            if (std::ranges::all_of(line.words, [&](auto word) { return word->left >= *x; })) {
                append(right_lane, line, ColumnZone::right, collect(line, ColumnZone::right, *x));
                continue;
            }
            if (line.node->width < width / 4) {
                append(narrow, line, ColumnZone::gutter, collect(line, ColumnZone::gutter, *x));
                continue;
            }
            layout.review_lines.push_back(line.node->row_no);
        }
        flush();
        append(layout.blocks, line, ColumnZone::common, collect(line, ColumnZone::common, 0));
    }
    flush();
    return layout;
}

export ColumnLayout repair_columns(std::string_view tsv, int width, int height) {
    return repair_columns(read_tsv_lossless(tsv, width, height), width, height, false);
}
}
