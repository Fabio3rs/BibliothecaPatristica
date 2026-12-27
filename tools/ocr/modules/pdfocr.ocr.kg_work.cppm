export module pdfocr.ocr.kg_work;
import std;
import nlohmann_json;
import pdfocr.ocr.cache_digest;
import pdfocr.ocr.kg_provider;
import pdfocr.ocr.kg_contract;
import pdfocr.ocr.kg_unicode;
import pdfocr.ocr.kg_evidence;
import pdfocr.ocr.kg_validation;
import pdfocr.ocr.kg_single;
import pdfocr.ocr.kg_spans;

namespace pdfocr::ocr::kg {
namespace work {
using J = nlohmann::json;
using S = std::string;
const std::set<S> stances{"endorsed",     "refuted",   "reported",
                          "hypothetical", "editorial", "uncertain"};

J schema() {
    auto schema = parse_json(read_kg_input(
        "tools/knowledge_graph/schemas/kg-navigation-v1.schema.json"));
    schema["title"] = "Work concepts and attributed arguments";
    auto &p = schema.at("properties");
    p.at("schema_version")["const"] = "kg-work-v1";
    p.at("evidence").at("items").at("properties").at("source")["enum"] =
        J::array({"ocr_block"});
    auto &args = p.at("arguments").at("items");
    args.at("properties")["speaker"] = {{"type", "string"}};
    args.at("properties")["stance"] = {{"type", "string"}, {"enum", stances}};
    args.at("required").push_back("speaker");
    args.at("required").push_back("stance");
    return schema;
}

} // namespace work

export nlohmann::json validate_work(const nlohmann::json &payload,
                                    nlohmann::json response, bool truncated) {
    using namespace work;
    if (response.at("schema_version") != "kg-work-v1" ||
        !response.at("arguments").is_array()) {
        throw std::invalid_argument("Contrato esperado kg-work-v1");
    }
    for (auto &arg : response.at("arguments")) {
        const auto speaker = arg.at("speaker").get<S>();
        if (blank(speaker) || corrupt(speaker) ||
            !stances.contains(arg.at("stance").get<S>())) {
            throw std::invalid_argument("Atribuição inválida");
        }
        arg.erase("speaker");
        arg.erase("stance");
    }
    response["schema_version"] = "kg-navigation-v1";
    auto result = validate(EvidenceIndex(payload), response, false, truncated);
    result["policy"] = "kg-work-literal-v1";
    result["offset_basis"] = "span_utf8_bytes";
    if (!result.at("schema_valid").get<bool>()) {
        return result;
    }
    auto &errors = result.at("errors");
    std::map<S, const J *> blocks;
    for (const auto &b : payload.at("blocks")) {
        blocks.emplace(b.at("id").get<S>(), &b);
    }
    std::set<S> target_evidence;
    for (auto &match : result.at("evidence_matches")) {
        const auto id = match.at("evidence_id").get<S>();
        if (!match.at("accepted").get<bool>() ||
            match.at("method") != "exact" ||
            match.at("source") != "ocr_block") {
            errors.push_back("literal_evidence_required:" + id);
            match["accepted"] = false;
            result["source_valid"] = false;
            continue;
        }
        const auto locator = match.at("locator").get<S>();
        const auto &b = *blocks.at(locator);
        const bool target = payload.at("target") == "all" ||
                            payload.at("target") == b.at("section");
        if (target) {
            target_evidence.insert(id);
        }
        const auto base = std::stoull(locator.substr(locator.rfind('@') + 1));
        const auto &segment = match.at("candidates").at(0).at("segments").at(0);
        match["in_target"] = target;
        match["prepared_block"] = {
            {"locator", locator.substr(0, locator.rfind('@'))},
            {"start_byte", base + segment.at("start_byte").get<std::size_t>()},
            {"end_byte", base + segment.at("end_byte").get<std::size_t>()}};
    }
    for (const auto *field : {"concepts", "arguments"}) {
        for (const auto &item : response.at(field)) {
            if (std::ranges::none_of(item.at("evidence_ids"), [&](const J &id) {
                    return target_evidence.contains(id.get<S>());
                })) {
                errors.push_back("missing_target_evidence:" +
                                 item.at("id").get<S>());
            }
        }
    }
    if (response.at("concepts").empty() && response.at("arguments").empty()) {
        errors.push_back("empty_extraction");
    }
    result["valid"] = errors.empty() && result.at("source_valid").get<bool>();
    return result;
}

// Shared by the offline planner and the request builder. Hints are scoped to
// visible sections and never added to the set of citable blocks.
export struct WorkContent {
    std::string system, user;
    nlohmann::json contract;
};

export WorkContent work_content(const nlohmann::json &manifest,
                                nlohmann::json blocks,
                                const std::string &target) {
    using namespace work;
    auto system = read_kg_input(
        "tools/knowledge_graph/prompts/extract_work_v1.system.txt");
    auto contract = schema();
    J payload = {{"response_schema", contract}, {"target", target}};
    if (manifest.contains("reading_context")) {
        auto context = manifest.at("reading_context");
        if (context.at("work_key") != manifest.at("work_key") ||
            !context.at("sections").is_object()) {
            throw std::invalid_argument("Contexto incompatível com a obra");
        }
        J visible = J::object();
        for (const auto &b : blocks) {
            const auto section = b.at("section").get<S>();
            if (visible.contains(section)) {
                continue;
            }
            const auto &hints = context.at("sections").at(section);
            if (!hints.is_array()) {
                throw std::invalid_argument("Pistas inválidas");
            }
            for (const auto &hint : hints) {
                const auto quote = hint.at("quote").get<S>();
                const auto &role = hint.at("role");
                if ((role != "who" && role != "where" && role != "when") ||
                    blank(quote) ||
                    std::ranges::none_of(blocks, [&](const J &src) {
                        if (src.at("section") != section ||
                            src.at("id") != hint.at("locator")) {
                            return false;
                        }
                        const auto &text = src.at("text").get_ref<const S &>();
                        auto at = text.find(quote);
                        return at != S::npos &&
                               text.find(quote, at + 1) == S::npos;
                    })) {
                    throw std::invalid_argument(
                        "Pista sem apoio literal único na seção " + section);
                }
            }
            visible[section] = hints;
        }
        context["sections"] = std::move(visible);
        payload["reading_context"] = std::move(context);
        system +=
            "\n" +
            read_kg_input("tools/knowledge_graph/prompts/work_context_v1.txt");
    }
    payload["blocks"] = std::move(blocks);
    return {std::move(system), payload.dump(), std::move(contract)};
}

export nlohmann::json
prepare_work(const ProviderConfig &config, const nlohmann::json &manifest,
             const std::function<std::string(std::size_t)> &read_page,
             const std::string &target, bool isolated,
             const std::string &mode) {
    using namespace work;
    auto blocks = delimit_work(manifest, read_page);
    if ((isolated && target == "all") ||
        (target != "all" && std::ranges::none_of(blocks, [&](const J &b) {
             return b.at("section") == target;
         }))) {
        throw std::invalid_argument(
            "Indique uma seção existente para o recorte");
    }
    if (isolated) {
        auto &items = blocks.get_ref<J::array_t &>();
        std::erase_if(items,
                      [&](const J &b) { return b.at("section") != target; });
    }
    auto [system, user, contract] =
        work_content(manifest, std::move(blocks), target);
    auto request = chat_request(config, system, user, contract, "kg_work_v1");
    J meta = {{"kind", "kg-work-v1"},
              {"manifest", manifest},
              {"source_sha256", sha256_hex(manifest.dump())},
              {"target", target},
              {"isolated", isolated},
              {"system_sha256", sha256_hex(system)},
              {"user_sha256", sha256_hex(user)},
              {"schema_sha256", sha256_hex(contract.dump())}};
    return {{"request_sha256", sha256_hex(request.dump())},
            {"request", std::move(request)},
            {"prompt", std::move(meta)},
            {"mode", mode}};
}

export nlohmann::json evaluate_work(const nlohmann::json &request,
                                    const std::string &raw) {
    using namespace work;
    return decode_chat(
        request, raw, "extraction", [&](const J &answer, bool truncated) -> J {
            try {
                const auto payload = parse_json(request.at("body")
                                                    .at("messages")
                                                    .at(1)
                                                    .at("content")
                                                    .get_ref<const S &>());
                return validate_work(payload, answer, truncated);
            } catch (const std::invalid_argument &e) {
                return {{"valid", false},
                        {"schema_valid", false},
                        {"errors", J::array({e.what()})}};
            } catch (const J::exception &e) {
                return {{"valid", false},
                        {"schema_valid", false},
                        {"errors", J::array({e.what()})}};
            }
        });
}
} // namespace pdfocr::ocr::kg
