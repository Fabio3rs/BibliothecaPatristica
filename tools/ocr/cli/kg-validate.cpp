#!/usr/bin/env -S cxx_execute

import std;
import nlohmann_json;
import pdfocr.ocr.kg_contract;
import pdfocr.ocr.kg_evidence;
import pdfocr.ocr.kg_validation;

namespace {
using namespace pdfocr::ocr::kg;
using Json = nlohmann::json;

Json read(std::string_view path) {
    std::ifstream file;
    if (path != "-") {
        file.open(std::string(path), std::ios::binary);
        if (!file) {
            throw std::runtime_error("Não foi possível abrir " +
                                     std::string(path));
        }
    }
    auto &in = file.is_open() ? static_cast<std::istream &>(file) : std::cin;
    return parse_json(std::string(std::istreambuf_iterator<char>(in), {}));
}

void check_report(const Json &runs, const Json &prepared) {
    if (!runs.is_array() || runs.empty()) {
        throw std::invalid_argument("Relatório sem execuções");
    }
    for (const auto &record : runs) {
        for (const auto *key : {"case_hash", "schema_hash"}) {
            const auto &value = prepared.at(key);
            if (!value.is_string() ||
                value.get_ref<const std::string &>().size() != 64 ||
                record.at("hashes").at(key) != value) {
                throw std::invalid_argument(
                    "Relatório e snapshot incompatíveis");
            }
        }
    }
}

int run(int argc, char **argv) {
    bool only = argc > 1 && std::string_view(argv[1]) == "--concepts-only";
    const int first = only ? 2 : 1;
    if (argc <= first) {
        std::println(
            stderr,
            "Uso: {} [--concepts-only] <página|run.json|-> [resposta.json ...]",
            argv[0]);
        return 2;
    }
    auto source = read(argv[first]);
    const bool archived = source.contains("run");
    if (!archived && argc == first + 1) {
        throw std::invalid_argument("Informe também a resposta para validar");
    }
    const auto &prepared = archived ? source.at("run").at("prepared") : source;
    Json payload;
    if (prepared.contains("user_payload")) {
        payload = prepared.at("user_payload");
        only |= prepared.value("mode", "") == "concepts_only";
    } else if (prepared.contains("user_prompt")) {
        payload = parse_json(prepared.at("user_prompt").get<std::string>());
    } else {
        payload = prepared;
    }
    EvidenceIndex index(payload);
    int code = 0;
    auto emit = [&](const Json &ex, const Json &id, const Json &metadata) {
        const auto reason = metadata.contains("finish_reason")
                                ? metadata.at("finish_reason")
                                : Json(nullptr);
        auto result = validate(index, ex, only,
                               reason == "length" || reason == "max_tokens" ||
                                   reason == "MAX_TOKENS");
        result["run_id"] = id;
        if (metadata.contains("hashes") && prepared.contains("user_hash") &&
            metadata.at("hashes").contains("user_hash")) {
            result["same_user_hash"] = prepared.at("user_hash") ==
                                       metadata.at("hashes").at("user_hash");
        }
        if (!result.at("valid").get<bool>()) {
            code = 1;
        }
        std::println("{}", result.dump());
    };
    if (argc == first + 1) {
        const auto &r = source.at("run");
        emit(r.at("result").at("parsed_json"), r.at("id"), r.at("result"));
    }
    for (int i = first + 1; i < argc; ++i) {
        auto doc = read(argv[i]);
        if (archived && doc.contains("runs") &&
            !doc.contains("schema_version")) {
            const auto &runs = doc.at("runs");
            check_report(runs, prepared);
            for (const auto &record : runs) {
                emit(record.at("extraction"), record.at("run_id"), record);
            }
        } else {
            emit(doc, nullptr, nullptr);
        }
    }
    return code;
}
} // namespace

int main(int argc, char **argv) {
    try {
        return run(argc, argv);
    } catch (const std::exception &e) {
        std::println(stderr, "kg-validate: {}", e.what());
        return 2;
    }
}
