export module pdfocr.ocr.kg_spans;
import std;
import xml2;
import nlohmann_json;
import pdfocr.ocr.cache_digest;
import pdfocr.ocr.kg_unicode;

namespace pdfocr::ocr::kg {
namespace spans {
using Json = nlohmann::json;
using S = std::string;

S prepare(const S &text) {
    if (!text.contains('-') && !text.contains("‐")) {
        return text;
    }
    const auto chars = glyphs(text);
    auto word = [](const Glyph &g) { return g.letter || g.digit; };
    S out;
    std::size_t start = 0;
    for (std::size_t i = 1; i < chars.size(); ++i) {
        if ((chars[i].key != "-" && chars[i].key != "‐") ||
            !word(chars[i - 1])) {
            continue;
        }
        auto j = i + 1;
        while (j < chars.size() && chars[j].key == " ") {
            ++j;
        }
        if (j < chars.size() && word(chars[j]) &&
            text.find('\n', chars[i].end) < chars[j].start) {
            out.append(text, start, chars[i].start - start);
            start = chars[j].start;
        }
    }
    return out.append(text, start);
}

void collect(xmlNode *node, Json &blocks, bool types, bool attributes) {
    if (node->type != XML_ELEMENT_NODE && node->type != XML_TEXT_NODE &&
        node->type != XML_CDATA_SECTION_NODE) {
        return;
    }
    bool container =
        xmlStrEqual(node->name, reinterpret_cast<const xmlChar *>("pagina"));
    for (auto *child = node->children; child; child = child->next) {
        for (auto tag : {"bloco", "notas", "rodape", "cabecalho"}) {
            if (child->type == XML_ELEMENT_NODE &&
                xmlStrEqual(child->name,
                            reinterpret_cast<const xmlChar *>(tag))) {
                container = true;
            }
        }
    }
    if (container) {
        for (auto *child = node->children; child; child = child->next) {
            collect(child, blocks, types, attributes);
        }
        return;
    }
    std::unique_ptr<xmlChar, decltype(xmlFree)> raw(xmlNodeGetContent(node),
                                                    xmlFree);
    if (!raw) {
        throw std::runtime_error("Falha ao ler bloco XML");
    }
    S text(reinterpret_cast<const char *>(raw.get()));
    if (!blank(text)) {
        auto prepared = prepare(text);
        blocks.push_back({{"block_id", std::format("b{}", blocks.size() + 1)},
                          {"start_byte", 0u},
                          {"end_byte", prepared.size()},
                          {"block_sha256", sha256_hex(prepared)},
                          {"text", prepared}});
        if (types) {
            std::unique_ptr<xmlChar, decltype(xmlFree)> type(
                xmlGetProp(node, reinterpret_cast<const xmlChar *>("tipo")),
                xmlFree);
            blocks.back()["type"] =
                reinterpret_cast<const char *>(type ? type.get() : node->name);
        }
        if (attributes && node->type == XML_ELEMENT_NODE) {
            for (auto key : {"script", "idioma", "lang"}) {
                std::unique_ptr<xmlChar, decltype(xmlFree)> value(
                    xmlGetProp(node, reinterpret_cast<const xmlChar *>(key)),
                    xmlFree);
                if (value) {
                    blocks.back()[key] =
                        reinterpret_cast<const char *>(value.get());
                }
            }
        }
    }
}

std::size_t number(const Json &item, const char *field) {
    const auto &n = item.at(field);
    if (!n.is_number_unsigned()) {
        throw std::invalid_argument(S("Esperado inteiro sem sinal em ") +
                                    field);
    }
    return n.get<std::size_t>();
}
using Document = std::unique_ptr<xmlDoc, decltype(&xmlFreeDoc)>;
Document strict(const S &xml) {
    if (!std::in_range<int>(xml.size())) {
        throw std::invalid_argument("Página OCR muito grande");
    }
    return Document(xmlReadMemory(xml.data(), static_cast<int>(xml.size()),
                                  nullptr, "UTF-8",
                                  XML_PARSE_NONET | XML_PARSE_NOERROR |
                                      XML_PARSE_NOWARNING),
                    xmlFreeDoc);
}
Json extract(const Document &doc, bool types, bool attributes) {
    auto *root = doc ? xmlDocGetRootElement(doc.get()) : nullptr;
    if (!root ||
        !xmlStrEqual(root->name, reinterpret_cast<const xmlChar *>("pagina"))) {
        throw std::invalid_argument("Esperado XML OCR com raiz pagina");
    }
    auto blocks = nlohmann::json::array();
    spans::collect(root, blocks, types, attributes);
    return blocks;
}
} // namespace spans

export nlohmann::json work_blocks(const std::string &xml, bool types = false,
                                  bool *recovered = nullptr,
                                  bool attributes = false) {
    using namespace spans;
    if (recovered) {
        *recovered = false;
    }
    if (xml.contains("<!DOCTYPE") || xml.contains('\0')) {
        throw std::invalid_argument("XML inválido ou DTD não permitida");
    }
    auto doc = strict(xml);
    if (doc) {
        return extract(doc, types, attributes);
    }
    // Accept literal ampersands only when two independent parses agree.
    // Never let HTML repair missing closing tags or reinterpret named entities.
    static const std::regex bare(R"(&(?![a-zA-Z_:][a-zA-Z0-9_.:-]*;|#))");
    const auto escaped = std::regex_replace(xml, bare, "&amp;");
    if (escaped == xml) {
        throw std::invalid_argument("XML OCR inválido");
    }
    auto blocks = extract(strict(escaped), true, attributes);
    Document html(
        htmlReadMemory(xml.data(), static_cast<int>(xml.size()), nullptr,
                       "UTF-8",
                       HTML_PARSE_NONET | HTML_PARSE_NOERROR |
                           HTML_PARSE_NOWARNING | HTML_PARSE_NOIMPLIED |
                           HTML_PARSE_NODEFDTD | HTML_PARSE_IGNORE_ENC),
        xmlFreeDoc);
    if (blocks != extract(html, true, attributes)) {
        throw std::invalid_argument("Blocos OCR divergentes entre XML e HTML");
    }
    if (!types) {
        for (auto &block : blocks) {
            block.erase("type");
        }
    }
    if (recovered) {
        *recovered = true;
    }
    return blocks;
}

export nlohmann::json
delimit_work(const nlohmann::json &manifest,
             const std::function<std::string(std::size_t)> &page_xml) {
    using namespace spans;
    const auto volume = manifest.at("volume").get<S>();
    const auto &items = manifest.at("spans");
    if (manifest.at("schema_version") != "kg-work-manifest-v1" ||
        manifest.at("basis") != "kg-ocr-model-text-1" ||
        blank(manifest.at("work_key").get<S>()) ||
        !std::regex_match(volume, std::regex("[A-Za-z0-9][A-Za-z0-9._-]*")) ||
        !items.is_array() || items.empty()) {
        throw std::invalid_argument("Manifesto de obra inválido");
    }
    Json blocks, result = Json::array();
    std::size_t last_page = 0, last_block = 0, last_end = 0;
    const std::regex section_id("s[1-9][0-9]*");
    for (const auto &span : items) {
        const auto page = number(span, "page"),
                   start = number(span, "start_byte"),
                   end = number(span, "end_byte");
        const auto id = span.at("block_id").get<S>(),
                   section = span.at("section").get<S>();
        if (!page || page < last_page ||
            !std::regex_match(section, section_id)) {
            throw std::invalid_argument(
                "Página fora de ordem ou seção inválida");
        }
        if (page != last_page) {
            blocks = work_blocks(page_xml(page));
            last_block = 0;
        }
        const auto it = std::ranges::find_if(
            blocks, [&](const auto &b) { return b.at("block_id") == id; });
        const auto index = static_cast<std::size_t>(it - blocks.begin()) + 1;
        const auto locator =
            std::format("{}:p{}:{}@{}", volume, page, id, start);
        if (it == blocks.end() ||
            it->at("block_sha256") != span.at("block_sha256")) {
            throw std::invalid_argument("Bloco ausente ou hash divergente em " +
                                        locator);
        }
        const auto &text = it->at("text").get_ref<const S &>();
        const auto cuts = grapheme_boundaries(text);
        if (index < last_block || (index == last_block && start < last_end) ||
            start >= end || end > text.size() || !cuts[start] || !cuts[end] ||
            blank(text.substr(start, end - start))) {
            throw std::invalid_argument(
                "Trecho inválido, sobreposto ou fora de ordem em " + locator);
        }
        result.push_back({{"section", section},
                          {"id", locator},
                          {"text", text.substr(start, end - start)}});
        last_page = page;
        last_block = index;
        last_end = end;
    }
    return result;
}
} // namespace pdfocr::ocr::kg
