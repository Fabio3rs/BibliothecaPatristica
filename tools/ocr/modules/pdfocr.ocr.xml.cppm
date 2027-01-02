export module pdfocr.ocr.xml;

import std;
import xml2;
import pdfocr.ocr.columns;

namespace pdfocr::ocr {

namespace {
struct DocFree {
    void operator()(xmlDoc *doc) const noexcept { xmlFreeDoc(doc); }
};

struct NodeFree {
    void operator()(xmlNode *node) const noexcept { xmlFreeNode(node); }
};

struct XmlFree {
    void operator()(xmlChar *text) const noexcept { xmlFree(text); }
};

const xmlChar *xml_chars(const char *str) {
    return reinterpret_cast<const xmlChar *>(str);
}

void require(bool ok) {
    if (!ok) {
        throw std::runtime_error("Falha ao gerar XML de OCR");
    }
}

int scale(int pixel, int extent, bool round_up = false) {
    const auto normalized = (1000LL * pixel + (round_up ? extent - 1 : 0)) / extent;
    return static_cast<int>(std::clamp(normalized, 0LL, 1000LL));
}
}

export std::string write_page_xml(const ColumnLayout &layout) {
    if (layout.width <= 0 || layout.height <= 0) {
        throw std::invalid_argument("Dimensões inválidas para o XML");
    }
    const std::unique_ptr<xmlDoc, DocFree> doc{xmlNewDoc(xml_chars("1.0"))};
    require(doc != nullptr);
    std::unique_ptr<xmlNode, NodeFree> root{xmlNewNode(nullptr, xml_chars("pagina"))};
    require(root != nullptr);

    bool has_text = false;
    for (const auto &block : layout.blocks) {
        std::string text;
        for (const auto &line : block.lines) {
            if (&line != &block.lines.front()) {
                text += '\n';
            }
            text += line.text;
            has_text |= !line.text.empty();
        }
        if (std::ranges::any_of(text, [](unsigned char c) {
                return c < 0x20 && c != '\t' && c != '\n' && c != '\r';
            }) || text.contains("\xef\xbf\xbe") || text.contains("\xef\xbf\xbf") ||
            !xmlCheckUTF8(xml_chars(text.c_str()))) {
            throw std::runtime_error("Texto incompatível com XML 1.0");
        }

        auto *node = xmlNewTextChild(root.get(), nullptr, xml_chars("bloco"), xml_chars(text.c_str()));
        require(node != nullptr);
        const auto &box = block.box;
        const auto bbox = std::format("{},{},{},{}",
            scale(box.left, layout.width), scale(box.top, layout.height),
            scale(box.left + box.width, layout.width, true),
            scale(box.top + box.height, layout.height, true));
        require(xmlNewProp(node, xml_chars("tipo"), xml_chars(block.tipo.c_str())) != nullptr);
        require(xmlNewProp(node, xml_chars("script"), xml_chars(block.script.c_str())) != nullptr);
        require(xmlNewProp(node, xml_chars("bbox"), xml_chars(bbox.c_str())) != nullptr);
    }
    if (!has_text) {
        throw std::runtime_error("TSV sem texto reconhecido; a página requer revisão");
    }
    require(xmlNewProp(root.get(), xml_chars("estado"), xml_chars("com_texto")) != nullptr);
    xmlDocSetRootElement(doc.get(), root.release());

    xmlChar *raw = nullptr;
    int size = 0;
    xmlDocDumpFormatMemoryEnc(doc.get(), &raw, &size, "UTF-8", 1);
    const std::unique_ptr<xmlChar, XmlFree> buffer{raw};
    require(buffer != nullptr && size > 0);
    return {reinterpret_cast<const char *>(buffer.get()), static_cast<std::size_t>(size)};
}

}
