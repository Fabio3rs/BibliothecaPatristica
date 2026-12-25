export module pdfocr.ocr.layout;

import std;

namespace pdfocr::ocr {
namespace {
void require(bool ok, std::string_view what) {
    if (!ok) {
        throw std::runtime_error(std::string(what));
    }
}
}

export struct Box {
    int left, top, width, height;
};

export struct LayoutLine {
    int block;
    Box box;
    bool isolated = false;
};

export struct Layout {
    int count = 0;
    std::string table = "line block left top width height occupancy max_gap\n";
    // Line ID L1 corresponds to lines[0].
    std::vector<LayoutLine> lines;
};

export Layout read_layout(std::istream &in, int image_width, int image_height) {
    std::string row;
    while (std::getline(in, row) && row.empty()) {
    }
    const bool header = row.starts_with("level\tpage_num\tblock_num");
    const bool tsv = !row.starts_with("line ");
    bool pending = !header && tsv && !row.empty();
    Layout result;
    int block = 0, x = 0, y = 0, w = 0, h = 0, occupancy = 0, gap = 0;
    int ink = 0, right = 0, par = 0, line = 0;
    bool active = false, seen_page = false;
    auto flush = [&] {
        if (!active) {
            return;
        }
        if (tsv) {
            occupancy = int(100LL * ink / w);
        }
        result.table +=
            std::format("L{} B{} {} {} {} {} {} {}\n", ++result.count, block, x,
                        y, w, h, occupancy, gap);
        result.lines.push_back({block, {x, y, w, h}});
        active = false;
    };
    while (pending || std::getline(in, row)) {
        pending = false;
        if (row.empty()) {
            continue;
        }
        std::istringstream fields(row);
        int b, l, t, width, height;
        if (tsv) {
            int level, p, para, ln, word;
            require(bool(fields >> level >> p >> b >> para >> ln >> word >> l >>
                         t >> width >> height),
                    "Registro TSV incompleto");
            require(p == 1 && level >= 1 && level <= 5,
                    "Esperado TSV de uma página");
            if (level != 5) {
                flush();
            }
            if (level == 1) {
                require(!seen_page && width == image_width &&
                            height == image_height,
                        "Dimensões do TSV incompatíveis com o PNG");
                seen_page = true;
            }
            require(seen_page, "TSV sem registro de página");
            if (level < 4) {
                continue;
            }
            if (level == 5) {
                require(active && b == block && para == par && ln == line,
                        "Palavra sem linha correspondente");
                // Mesma métrica do experimento para palavras da esquerda para a
                // direita.
                require(l >= 0 && width >= 0 && l <= image_width - width,
                        "Palavra fora da página");
                gap = std::max(gap, l - right);
                ink += std::max(0, l + width - std::max(l, right));
                right = std::max(right, l + width);
                continue;
            }
            par = para;
            line = ln;
            right = l;
            ink = gap = 0;
        } else {
            flush();
            char a, z;
            int id;
            require(bool(fields >> a >> id >> z >> b >> l >> t >> width >>
                         height >> occupancy >> gap) &&
                        a == 'L' && z == 'B' && id == result.count + 1 &&
                        occupancy >= 0 && occupancy <= 100 && gap >= 0,
                    "Layout inválido ou IDs fora de ordem");
        }
        require(b > 0 && l >= 0 && t >= 0 && width > 0 && height > 0 &&
                    l <= image_width - width && t <= image_height - height,
                "Linha fora da página");
        block = b;
        x = l;
        y = t;
        w = width;
        h = height;
        active = true;
    }
    flush();
    require(!in.bad() && result.count > 0, "Layout vazio ou erro de leitura");
    return result;
}
}
