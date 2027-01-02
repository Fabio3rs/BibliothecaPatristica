export module pdfocr.ocr.kg_contract;
import std;
import nlohmann_json;
import pdfocr.ocr.kg_unicode;

namespace pdfocr::ocr::kg {
using J = nlohmann::json;
using S = std::string;
using Ids = std::vector<S>;
export enum class Salience { primary, secondary };
export enum class Source { ocr_block, summary_segment };
export struct Concept {
    S id, label, meaning;
    Salience salience;
    Ids evidence_ids;
};
export struct Argument {
    S id, text;
    Ids concept_ids, evidence_ids;
};
export struct Evidence {
    S id;
    Source source;
    S locator, quote;
};
export struct Warning {
    S code, message;
};
export struct Extraction {
    std::vector<Concept> concepts;
    std::vector<Argument> arguments;
    std::vector<Evidence> evidence;
    std::vector<Warning> warnings;
};

export J parse_json(std::string_view raw) {
    std::vector<std::set<S>> stack;
    return J::parse(raw, [&](int depth, J::parse_event_t event, J &value) {
        if (depth > 128) {
            throw std::invalid_argument("JSON excede 128 níveis");
        }
        if (event == J::parse_event_t::object_start) {
            stack.emplace_back();
        } else if (event == J::parse_event_t::object_end) {
            stack.pop_back();
        } else if (event == J::parse_event_t::key &&
                   !stack.back().insert(value.get<S>()).second) {
            throw std::invalid_argument("Chave JSON repetida: " +
                                        value.get<S>());
        }
        return true;
    });
}

void fields(const J &obj, std::initializer_list<const char *> keys) {
    if (!obj.is_object()) {
        throw std::invalid_argument("Esperado objeto JSON");
    }
    for (auto key : keys) {
        if (!obj.contains(key)) {
            throw std::invalid_argument(S("Campo ausente: ") + key);
        }
    }
    if (obj.size() != keys.size()) {
        throw std::invalid_argument("Campo adicional em kg-navigation-v1");
    }
}

const J &array_field(const J &obj, const char *key) {
    const auto &items = obj.at(key);
    if (!items.is_array()) {
        throw std::invalid_argument(S("Esperada lista em ") + key);
    }
    return items;
}

S required(const J &obj, const char *key) {
    const auto value = obj.at(key).get<S>();
    if (blank(value)) {
        throw std::invalid_argument(S("Campo vazio: ") + key);
    }
    return value;
}

Ids references(const J &obj, const char *key) {
    Ids result;
    std::set<S> seen;
    for (const auto &entry : array_field(obj, key)) {
        auto id = entry.get<S>();
        if (blank(id) || !seen.insert(id).second) {
            throw std::invalid_argument(S("Referência vazia ou repetida em ") +
                                        key);
        }
        result.push_back(std::move(id));
    }
    if (result.empty() && std::string_view(key) == "evidence_ids") {
        throw std::invalid_argument("Lista de evidências vazia");
    }
    return result;
}

export Extraction extraction(const J &root) {
    fields(root,
           {"schema_version", "concepts", "arguments", "evidence", "warnings"});
    if (root.at("schema_version") != "kg-navigation-v1") {
        throw std::invalid_argument("Contrato esperado: kg-navigation-v1");
    }
    Extraction out;
    for (const auto &obj : array_field(root, "concepts")) {
        fields(obj, {"id", "label", "meaning", "salience", "evidence_ids"});
        auto level = required(obj, "salience");
        if (level != "primary" && level != "secondary") {
            throw std::invalid_argument("salience inválida");
        }
        out.concepts.push_back(
            {required(obj, "id"), required(obj, "label"),
             required(obj, "meaning"),
             level == "primary" ? Salience::primary : Salience::secondary,
             references(obj, "evidence_ids")});
    }
    for (const auto &obj : array_field(root, "arguments")) {
        fields(obj, {"id", "text", "concept_ids", "evidence_ids"});
        out.arguments.push_back({required(obj, "id"), required(obj, "text"),
                                 references(obj, "concept_ids"),
                                 references(obj, "evidence_ids")});
    }
    for (const auto &obj : array_field(root, "evidence")) {
        fields(obj, {"id", "source", "locator", "quote"});
        auto src = required(obj, "source");
        if (src != "ocr_block" && src != "summary_segment") {
            throw std::invalid_argument("Fonte desconhecida: " + src);
        }
        out.evidence.push_back(
            {required(obj, "id"),
             src == "ocr_block" ? Source::ocr_block : Source::summary_segment,
             required(obj, "locator"), required(obj, "quote")});
    }
    const std::set<S> codes{"OCR_AMBIGUITY", "SOURCE_CONFLICT",
                            "INTERPRETATION_AMBIGUITY", "COVERAGE_LIMIT",
                            "OTHER"};
    for (const auto &obj : array_field(root, "warnings")) {
        fields(obj, {"code", "message"});
        auto code = required(obj, "code");
        if (!codes.contains(code)) {
            throw std::invalid_argument("Código de aviso desconhecido: " +
                                        code);
        }
        out.warnings.push_back({code, required(obj, "message")});
    }
    return out;
}

export J serialize(const Extraction &data) {
    J out = {{"schema_version", "kg-navigation-v1"}};
    for (auto key : {"concepts", "arguments", "evidence", "warnings"}) {
        out[key] = J::array();
    }
    for (const auto &c : data.concepts) {
        out["concepts"].push_back(
            {{"id", c.id},
             {"label", c.label},
             {"meaning", c.meaning},
             {"salience",
              c.salience == Salience::primary ? "primary" : "secondary"},
             {"evidence_ids", c.evidence_ids}});
    }
    for (const auto &a : data.arguments) {
        out["arguments"].push_back({{"id", a.id},
                                    {"text", a.text},
                                    {"concept_ids", a.concept_ids},
                                    {"evidence_ids", a.evidence_ids}});
    }
    for (const auto &e : data.evidence) {
        out["evidence"].push_back(
            {{"id", e.id},
             {"source",
              e.source == Source::ocr_block ? "ocr_block" : "summary_segment"},
             {"locator", e.locator},
             {"quote", e.quote}});
    }
    for (const auto &w : data.warnings) {
        out["warnings"].push_back({{"code", w.code}, {"message", w.message}});
    }
    return out;
}
} // namespace pdfocr::ocr::kg
