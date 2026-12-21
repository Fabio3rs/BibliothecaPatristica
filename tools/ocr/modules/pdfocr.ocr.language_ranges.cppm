export module pdfocr.ocr.language_ranges;

import std;
import openai;

namespace pdfocr::ocr {

using Json = openai::Json;

export inline constexpr std::string_view language_codes =
    "fra lat gez amh tir grc ell syr hye ara heb cop kat eng deu ita san rus chu hun und";

namespace {

void require(bool ok, std::string_view what) {
    if (!ok) {
        throw std::runtime_error(std::string(what));
    }
}

std::string_view trim_response(std::string_view text) {
    constexpr std::string_view whitespace = " \t\r\n";
    const auto first = text.find_first_not_of(whitespace);
    if (first == std::string_view::npos) {
        return {};
    }
    return text.substr(first, text.find_last_not_of(whitespace) - first + 1);
}

Json parse_ranges(std::string_view text) {
    text = trim_response(text);
    require(!text.empty(), "Resposta vazia");
    if (text.starts_with("```")) {
        const auto opening_end = text.find('\n');
        require(opening_end != std::string_view::npos, "Bloco Markdown incompleto");
        text.remove_prefix(opening_end + 1);
        std::size_t start = 0;
        while (start < text.size()) {
            const auto end = text.find('\n', start);
            if (trim_response(text.substr(start, end - start)) == "```") {
                break;
            }
            if (end == std::string_view::npos) {
                start = text.size();
                break;
            }
            start = end + 1;
        }
        require(start < text.size(), "Bloco Markdown incompleto");
        text = trim_response(text.substr(0, start));
    } else if (text.ends_with("```")) {
        const auto eol = text.rfind('\n');
        if (eol != std::string_view::npos &&
            trim_response(text.substr(eol + 1)) == "```") {
            text = trim_response(text.substr(0, eol));
        }
    }
    try {
        return Json::parse(text);
    } catch (const Json::parse_error &) {
        // Alguns resultados trazem um colchete extra depois do array completo.
        if (text.ends_with(']')) {
            const auto prefix = trim_response(text.substr(0, text.size() - 1));
            if (prefix.ends_with(']')) {
                auto ranges = Json::parse(prefix, nullptr, false);
                if (ranges.is_array()) {
                    return ranges;
                }
            }
        }
        throw;
    }
}

}

export Json validate_language_ranges(std::string_view text, int count) {
    auto ranges = parse_ranges(text);
    require(ranges.is_array(), "Esperado um array de intervalos");
    Json out = Json::array();
    std::int64_t next = 1;
    std::size_t index = 0;
    for (auto &r : ranges) {
        ++index;
        if (!(r.is_array() && r.size() == 3 && r[0].is_number_integer() &&
              r[1].is_number_integer() && r[2].is_array() && !r[2].empty())) {
            throw std::runtime_error(std::format("Formato inválido no intervalo {}", index));
        }
        if (r[0] != Json(next)) {
            throw std::runtime_error(std::format(
                "Lacuna ou sobreposição no intervalo {}: esperava início em {}, recebeu {}",
                index, next, r[0].dump()));
        }
        if ((r[1].is_number_unsigned() && r[1].get<std::uint64_t>() >
                                               static_cast<std::uint64_t>(count)) ||
            r[1] < next || r[1] > count) {
            throw std::runtime_error(std::format(
                "Fim inválido no intervalo {}: esperava {} a {}, recebeu {}",
                index, next, count, r[1].dump()));
        }
        std::set<std::string> langs;
        for (auto &item : r[2]) {
            if (!item.is_string()) {
                throw std::runtime_error(std::format("Idioma deve ser texto no intervalo {}", index));
            }
            auto code = item.get<std::string>();
            if (code == "cu") {
                code = "chu";
                item = code;
            }
            if (code.size() != 3 ||
                !(" " + std::string(language_codes) + " ").contains(" " + code + " ") ||
                !langs.insert(code).second) {
                throw std::runtime_error(std::format(
                    "Idioma inválido ou repetido no intervalo {}: {}", index, item.dump()));
            }
        }
        require(langs.size() == 1 || !langs.contains("und"),
                "und misturado com outro idioma");
        // Preservar a ordem dos idiomas para a política de OCR posterior.
        if (!out.empty() && out.back()[2] == r[2]) {
            out.back()[1] = r[1];
        } else {
            out.push_back(r);
        }
        next = r[1].get<std::int64_t>() + 1;
    }
    if (next != static_cast<std::int64_t>(count) + 1) {
        throw std::runtime_error(std::format(
            "Resposta cobre até a linha {} de {}", next - 1, count));
    }
    return out;
}

}
