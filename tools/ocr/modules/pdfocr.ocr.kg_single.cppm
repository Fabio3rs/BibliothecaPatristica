export module pdfocr.ocr.kg_single;
import std;
import nlohmann_json;
import pdfocr.ocr.cache_digest;
import pdfocr.ocr.kg_contract;
import pdfocr.ocr.kg_provider;
import pdfocr.ocr.kg_store;

namespace pdfocr::ocr::kg {
using String = std::string;
using Json = nlohmann::json;
export String read_kg_input(const String &path) {
    std::ifstream file;
    if (path != "-") {
        file.open(path, std::ios::binary);
        if (!file) {
            throw std::runtime_error("Não foi possível abrir " + path);
        }
    }
    auto &in = file.is_open() ? static_cast<std::istream &>(file) : std::cin;
    return {std::istreambuf_iterator<char>(in), {}};
}

export int
run_single(Json &out, const ProviderConfig &config, const String &db,
           const String &replay_path, bool force, std::int64_t resume,
           const ChatDecoder &decode,
           const std::function<Json(const ProviderConfig &, const Json &,
                                    const ChatDecoder &)> &send = send_chat,
           const std::function<void(Json &)> &annotate = {}) {
    const bool replay = out.at("mode") == "replay";
    const auto &request = out.at("request");
    int code = 0;
    if (out.at("mode") == "execute" || replay) {
        String raw, replay_hash;
        bool verified = false;
        if (replay) {
            raw = read_kg_input(replay_path);
            const auto doc = parse_json(raw);
            verified = doc.contains("request_sha256");
            if (verified) {
                if (doc.at("request_sha256") != out.at("request_sha256") ||
                    doc.at("request") != request ||
                    ((out.at("prompt").contains("source_run_id") ||
                      out.at("prompt").contains("manifest")) &&
                     doc.at("prompt") != out.at("prompt"))) {
                    throw std::invalid_argument(
                        "A resposta pertence a outra requisição");
                }
                raw = doc.at("result").at("raw_response").get<String>();
            }
            replay_hash = (verified ? "record:" : "raw:") + sha256_hex(raw);
        }
        std::optional<RunStore> store;
        if (!db.empty()) {
            store.emplace(db, true);
            if (!store->reserve(out, replay_hash, force, resume)) {
                if (annotate) {
                    annotate(out.at("result"));
                }
                std::println("{}", out.dump());
                return out.at("result").at("valid").get<bool>() ? 0 : 1;
            }
        }
        const auto start = std::chrono::steady_clock::now();
        Json result;
        try {
            if (replay) {
                result = decode(request, raw);
                result["request_verified"] = verified;
            } else {
                result = send(config, request, decode);
            }
        } catch (...) {
            if (store) {
                store->fail(out.at("run_id").get<std::int64_t>());
            }
            throw;
        }
        result["elapsed_ms"] =
            std::chrono::duration_cast<std::chrono::milliseconds>(
                std::chrono::steady_clock::now() - start)
                .count();
        code = result.at("valid").get<bool>() ? 0 : 1;
        if (store) {
            store->finish(out.at("run_id").get<std::int64_t>(), result);
        }
        // Local annotations depend on the current machine, not the provider.
        if (annotate) {
            annotate(result);
        }
        out["result"] = std::move(result);
    }
    std::println("{}", out.dump());
    return code;
}
} // namespace pdfocr::ocr::kg
