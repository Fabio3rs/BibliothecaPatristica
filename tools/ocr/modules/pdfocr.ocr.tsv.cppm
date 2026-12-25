export module pdfocr.ocr.tsv;

import std;

namespace pdfocr::ocr {

export struct TsvNode {
    int row_no;
    std::optional<int> parent_row;
    int level;
    int page_num, block_num, par_num, line_num, word_num;
    int left, top, width, height;
    double confidence;
    std::string_view text;
};

namespace {
constexpr std::string_view header =
    "level\tpage_num\tblock_num\tpar_num\tline_num\tword_num\tleft\ttop\twidth\theight\tconf\ttext";

[[noreturn]] void invalid(int line, std::string_view reason) {
    throw std::runtime_error(std::format("TSV linha {}: {}", line, reason));
}

template <typename T>
T number(std::string_view field, int line, int column) {
    T value{};
    const auto end = field.data() + field.size();
    const auto [ptr, ec] = std::from_chars(field.data(), end, value);
    if (ec != std::errc{} || ptr != end) {
        invalid(line, std::format("valor inválido na coluna {}", column));
    }
    return value;
}
}

// As views dos campos de texto referenciam bytes.
export std::vector<TsvNode> read_tsv_lossless(std::string_view bytes,
                                              int input_width, int input_height,
                                              std::optional<std::array<int, 4>> roi = {}) {
    if (input_width <= 0 || input_height <= 0) {
        throw std::invalid_argument("Dimensões inválidas para o TSV");
    }

    const auto root = roi.value_or(std::array{0, 0, input_width, input_height});
    std::vector<TsvNode> nodes;
    std::array<std::size_t, 5> ancestors{};
    int line = 0;
    while (!bytes.empty()) {
        const auto newline = bytes.find('\n');
        auto row = bytes.substr(0, newline);
        bytes.remove_prefix(newline == std::string_view::npos ? bytes.size() : newline + 1);
        ++line;
        if (row.ends_with('\r')) {
            row.remove_suffix(1);
        }
        if (line == 1 && row == header) {
            continue;
        }

        std::array<int, 10> fields{};
        for (int index = 0; index < 10; ++index) {
            const auto tab = row.find('\t');
            if (tab == std::string_view::npos) {
                invalid(line, "esperados 12 campos");
            }
            fields[index] = number<int>(row.substr(0, tab), line, index + 1);
            row.remove_prefix(tab + 1);
        }
        const auto tab = row.find('\t');
        if (tab == std::string_view::npos) {
            invalid(line, "campo text ausente");
        }
        const auto conf = number<double>(row.substr(0, tab), line, 11);
        row.remove_prefix(tab + 1);

        const auto [level, page, block, par, line_num, word, left, top, width, height] = fields;
        if (level < 1 || level > 5 || page <= 0) {
            invalid(line, "nível ou página local inválidos");
        }
        for (int index = 2; index <= 5; ++index) {
            if (level >= index ? fields[index] <= 0 : fields[index] != 0) {
                invalid(line, "numeração incompatível com o nível");
            }
        }
        if (left < 0 || top < 0 || width < 0 || height < 0 ||
            left > input_width - width || top > input_height - height) {
            invalid(line, "caixa fora do raster");
        }
        if (!std::isfinite(conf) || conf < -1 || conf > 100) {
            invalid(line, "confiança fora do intervalo");
        }

        std::optional<int> parent_row;
        if (level == 1) {
            if (!nodes.empty() || std::array{left, top, width, height} != root) {
                invalid(line, "esperada uma única raiz com as dimensões do raster");
            }
        } else {
            const auto parent = ancestors[level - 2];
            if (parent == 0) {
                invalid(line, "ancestral imediato ausente");
            }
            const auto &node = nodes[parent - 1];
            if (page != node.page_num || (level >= 3 && block != node.block_num) ||
                (level >= 4 && par != node.par_num) ||
                (level >= 5 && line_num != node.line_num)) {
                invalid(line, "prefixo hierárquico incompatível com o ancestral");
            }
            parent_row = node.row_no;
        }

        nodes.push_back({static_cast<int>(nodes.size() + 1), parent_row, level,
                         page, block, par, line_num, word, left, top, width, height,
                         conf, row});
        ancestors[level - 1] = nodes.size();
        std::fill(ancestors.begin() + level, ancestors.end(), 0);
    }
    if (nodes.empty()) {
        invalid(line + 1, "raiz ausente");
    }
    return nodes;
}

}
