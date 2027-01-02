export module pdfocr.ocr.kg_provider;

import std;
import openai;
import cpprequests;
import pdfocr.ocr.cache_digest;
import pdfocr.ocr.kg_contract;
import pdfocr.ocr.kg_evidence;
import pdfocr.ocr.kg_validation;

namespace pdfocr::ocr::kg {
using Json = openai::Json;
using Text = std::string;

export struct ProviderConfig {
    Text provider = "ollama", model, base_url, key_env;
    Text format = "schema", reasoning, tier;
    int max_tokens = 8192, timeout = 180, retries = 0;
    bool stream = false;
};

namespace {
Text endpoint(const ProviderConfig &c) {
    if (c.provider == "openai") {
        if (!c.base_url.empty()) {
            throw std::invalid_argument(
                "Use compatible para uma URL personalizada");
        }
        return "https://api.openai.com/v1/chat/completions";
    }
    if (c.provider != "compatible" && c.provider != "ollama") {
        throw std::invalid_argument("Provedor desconhecido");
    }
    auto base = c.base_url;
    if (base.empty() && c.provider == "ollama") {
        base = "http://127.0.0.1:11434";
    }
    while (base.ends_with('/')) {
        base.pop_back();
    }
    static const std::regex url(
        R"(https?://([A-Za-z0-9._-]+|\[::1\])(:[0-9]{1,5})?(/[A-Za-z0-9._/-]*)?)");
    std::smatch parts;
    if (!std::regex_match(base, parts, url)) {
        throw std::invalid_argument("URL base HTTP(S) inválida ou ausente");
    }
    if (!c.key_env.empty() && base.starts_with("http://") &&
        parts[1] != "localhost" && parts[1] != "127.0.0.1" &&
        parts[1] != "[::1]") {
        throw std::invalid_argument("Credenciais remotas exigem HTTPS");
    }
    return base + (c.provider == "ollama" ? "/api/chat" : "/chat/completions");
}

// These constraints remain in the local navigation contract.
void project_schema(Json &node) {
    node.erase("uniqueItems");
    node.erase("minLength");
    if (node.contains("items")) {
        project_schema(node.at("items"));
    }
    if (node.contains("properties")) {
        for (auto &child : node.at("properties")) {
            project_schema(child);
        }
    }
}

void check_config(const ProviderConfig &c) {
    if (c.model.empty() || c.timeout < 1 || c.timeout > 3600 ||
        c.max_tokens < 1 || c.retries < 0 || c.retries > 5) {
        throw std::invalid_argument("Confira modelo, limite de saída, timeout "
                                    "(1–3600) e retries (0–5)");
    }
    if (c.format != "schema" && c.format != "json" && c.format != "none") {
        throw std::invalid_argument("Formato esperado: schema, json ou none");
    }
    if (!c.tier.empty() &&
        (c.provider != "openai" ||
         (c.tier != "auto" && c.tier != "default" && c.tier != "flex"))) {
        throw std::invalid_argument(
            "Tier disponível apenas para OpenAI: auto, default ou flex");
    }
    if (!c.key_env.empty() &&
        !std::regex_match(c.key_env, std::regex("[A-Za-z_][A-Za-z0-9_]*"))) {
        throw std::invalid_argument("Informe o nome da variável da chave");
    }
}
} // namespace

export Json chat_request(const ProviderConfig &c, const Text &system,
                         const Text &user, Json schema, const Text &name) {
    check_config(c);
    const auto url = endpoint(c);
    Json body = {
        {"model", c.model},
        {"stream", c.stream},
        {"messages", Json::array({{{"role", "system"}, {"content", system}},
                                  {{"role", "user"}, {"content", user}}})}};
    if (c.stream && c.provider == "openai") {
        body["stream_options"] = {{"include_usage", true}};
    }
    if (c.provider == "ollama") {
        body["options"] = {{"num_predict", c.max_tokens}};
        if (c.format != "none") {
            body["format"] = c.format == "schema" ? schema : Json("json");
        }
        if (!c.reasoning.empty()) {
            if (c.reasoning == "true" || c.reasoning == "false") {
                body["think"] = c.reasoning == "true";
            } else {
                body["think"] = c.reasoning;
            }
        }
    } else {
        body[c.provider == "openai" ? "max_completion_tokens" : "max_tokens"] =
            c.max_tokens;
        if (!c.tier.empty()) {
            body["service_tier"] = c.tier;
        }
        if (!c.reasoning.empty()) {
            body["reasoning_effort"] = c.reasoning;
        }
        if (c.format == "schema") {
            const auto version =
                schema.at("properties").at("schema_version").at("const");
            schema.erase("$schema");
            schema["properties"]["schema_version"] = {
                {"type", "string"}, {"enum", Json::array({version})}};
            project_schema(schema);
            body["response_format"] = {
                {"type", "json_schema"},
                {"json_schema",
                 {{"name", name}, {"strict", true}, {"schema", schema}}}};
        } else if (c.format == "json") {
            body["response_format"] = {{"type", "json_object"}};
        }
    }
    return {{"provider", c.provider}, {"url", url}, {"body", body}};
}

export Json provider_request(const ProviderConfig &c, const Json &prompt) {
    const auto &system = prompt.at("system_prompt").get_ref<const Text &>();
    const auto &user = prompt.at("user_prompt").get_ref<const Text &>();
    auto payload = parse_json(user);
    auto schema = payload.at("response_schema");
    if (schema.at("properties").at("schema_version").at("const") !=
            "kg-navigation-v1" ||
        prompt.at("schema_sha256") != sha256_hex(schema.dump()) ||
        prompt.at("system_sha256") != sha256_hex(system) ||
        prompt.at("user_sha256") != sha256_hex(user)) {
        throw std::invalid_argument("Contrato ou hash do prompt divergente");
    }
    return chat_request(c, system, user, std::move(schema), "kg_navigation_v1");
}

export Json prepare_run(const ProviderConfig &config, const Json &prompt,
                        const Text &mode) {
    auto request = provider_request(config, prompt);
    Json out = {{"request_sha256", sha256_hex(request.dump())},
                {"request", std::move(request)},
                {"mode", mode}};
    for (const auto *key :
         {"arm", "structured", "volume", "page", "algorithm", "source_sha256",
          "user_sha256", "system_sha256", "schema_sha256"}) {
        out["prompt"][key] = prompt.at(key);
    }
    return out;
}

export using ChatDecoder = std::function<Json(const Json &, const Text &)>;
export Json
decode_chat(const Json &request, const Text &raw, const Text &field,
            const std::function<Json(const Json &, bool)> &validate_answer) {
    Json out = {{"valid", false},
                {"raw_response", raw},
                {"status", "invalid_envelope"}};
    try {
        const auto envelope = parse_json(raw);
        if (envelope.contains("error")) {
            out["status"] = "provider_error";
            return out;
        }
        const bool native = request.at("provider") == "ollama";
        if (native) {
            out["usage"] = {
                {"prompt_tokens",
                 envelope.value("prompt_eval_count", Json(nullptr))},
                {"completion_tokens",
                 envelope.value("eval_count", Json(nullptr))}};
            if (!envelope.value("done", false)) {
                out["status"] = "incomplete";
                return out;
            }
        } else {
            out["usage"] = envelope.value("usage", Json(nullptr));
        }
        const auto &choice = native ? envelope : envelope.at("choices").at(0);
        const auto &message = choice.at("message");
        const auto reason = choice.value(
            native ? "done_reason" : "finish_reason", Json(nullptr));
        out["finish_reason"] = reason;
        if ((message.contains("refusal") && !message.at("refusal").is_null()) ||
            reason == "content_filter") {
            out["status"] = "refused";
            return out;
        }
        const bool truncated = reason == "length" || reason == "max_tokens" ||
                               reason == "MAX_TOKENS";
        if (!truncated && reason != "stop" && !(native && reason.is_null())) {
            out["status"] = "incomplete";
            return out;
        }
        out["status"] = truncated ? "truncated" : "invalid_json";
        out[field] = parse_json(message.at("content").get_ref<const Text &>());
        auto result = validate_answer(out.at(field), truncated);
        const bool ok = result.at("valid").get<bool>();
        out["valid"] = ok;
        out["validation"] = std::move(result);
        out["status"] = truncated ? "truncated" : ok ? "valid" : "review";
    } catch (const std::invalid_argument &) {
        // The original envelope remains available for offline diagnostics.
    } catch (const Json::exception &) {
        // Invalid JSON or an unexpected provider response shape.
    }
    return out;
}

export Json evaluate_provider(const Json &request, const Text &raw) {
    return decode_chat(
        request, raw, "extraction", [&](const Json &answer, bool truncated) {
            const auto payload = parse_json(request.at("body")
                                                .at("messages")
                                                .at(1)
                                                .at("content")
                                                .get_ref<const Text &>());
            return validate(EvidenceIndex(payload), answer, false, truncated);
        });
}

namespace {
Text credential(const ProviderConfig &c) {
    Text name = c.key_env;
    if (name.empty() && c.provider == "openai") {
        name = "OPENAI_API_KEY";
    }
    if (name.empty()) {
        return {};
    }
    const char *value = std::getenv(name.c_str());
    if (!value || !*value ||
        std::string_view(value).find_first_of("\r\n") != Text::npos) {
        throw std::invalid_argument("Chave ausente ou inválida em " + name);
    }
    return value;
}

template <class Invoke>
auto with_sdk(const ProviderConfig &c, const Json &req, Invoke invoke) {
    check_config(c);
    const auto url = endpoint(c);
    if (c.provider == "ollama" || c.retries || req.at("url") != url ||
        req.at("provider") != c.provider ||
        req.at("body").at("model") != c.model) {
        throw std::invalid_argument("Requisição incompatível com o SDK OpenAI");
    }
    const auto key = credential(c);
    // An empty constructor token makes the SDK read OPENAI_API_KEY, even
    // for a custom host. Explicitly clear it before any request.
    openai::OpenAI client(
        key, "", true,
        url.substr(0,
                   url.size() - std::string_view("chat/completions").size()));
    client.setToken(key);
    client.setTimeouts(std::chrono::seconds(std::min(10, c.timeout)),
                       std::chrono::seconds(c.timeout));
    return invoke(client, key);
}
} // namespace

export Json send_sdk_chat(const ProviderConfig &c, const Json &req,
                          const ChatDecoder &decode) {
    return with_sdk(c, req, [&](openai::OpenAI &client, const Text &key) {
        Text raw;
        try {
            raw = client.chat.create(req.at("body")).dump();
        } catch (const openai::HttpError &e) {
            throw std::runtime_error(std::format("OpenAI HTTP {}", e.status));
        } catch (const std::exception &) {
            throw std::runtime_error("Falha na chamada ao SDK OpenAI");
        }
        if (!key.empty() && raw.contains(key)) {
            throw std::runtime_error(
                "Credencial detectada na resposta, saída descartada");
        }
        return decode(req, raw);
    });
}

// The SDK checks the SSE terminator. Never include HTTP bodies or headers in
// diagnostics. Guard against credential echoes split across content deltas.
export void
receive_sdk_stream(const ProviderConfig &c, const Json &req,
                   const std::function<void(const Json &)> &consume) {
    with_sdk(c, req, [&](openai::OpenAI &client, const Text &key) {
        if (!req.at("body").at("stream").get<bool>()) {
            throw std::invalid_argument("Pedido sem stream");
        }
        bool done = false;
        Text failure, tail;
        std::exception_ptr callback_error;
        openai::ChatStreamCallbacks cb;
        cb.on_data = [&](const Json &chunk) {
            try {
                if (!key.empty()) {
                    if (chunk.dump().contains(key)) {
                        throw std::runtime_error("Credencial na resposta");
                    }
                    for (const auto &choice : chunk.at("choices")) {
                        const auto &delta = choice.at("delta");
                        if (delta.contains("content") &&
                            delta.at("content").is_string()) {
                            tail += delta.at("content").get<Text>();
                            if (tail.contains(key)) {
                                throw std::runtime_error(
                                    "Credencial na resposta");
                            }
                            if (tail.size() >= key.size()) {
                                tail.erase(0, tail.size() - key.size() + 1);
                            }
                        }
                    }
                }
                consume(chunk);
                return openai::StreamControl::Continue;
            } catch (...) {
                callback_error = std::current_exception();
                return openai::StreamControl::Stop;
            }
        };
        cb.on_done = [&] { done = true; };
        cb.on_error = [&](const openai::StreamError &e) {
            const auto code = static_cast<int>(e.transport_code);
            if (code == 28) {
                failure = std::format(
                    "Tempo esgotado no stream (limite {} s, HTTP {}, curl 28)",
                    c.timeout, e.http_code);
            } else if (code == 0 && e.http_code == 200) {
                failure =
                    "Stream sem [DONE] ou erro SSE do provedor (HTTP 200)";
            } else {
                failure = std::format("Stream interrompido (HTTP {}, curl {})",
                                      e.http_code, code);
            }
        };
        client.chat.stream(req.at("body"), cb);
        if (callback_error) {
            std::rethrow_exception(callback_error);
        }
        if (!done) {
            throw std::runtime_error(failure.empty() ? "Stream sem [DONE]"
                                                     : failure);
        }
    });
}

export Json send_chat(const ProviderConfig &c, const Json &req,
                      const ChatDecoder &decode) {
    check_config(c);
    if (req.at("url") != endpoint(c) || req.at("provider") != c.provider ||
        req.at("body").at("model") != c.model) {
        throw std::invalid_argument("Requisição incompatível com o provedor");
    }
    const auto key = credential(c);
    const auto body = req.at("body").dump();
    const auto url = req.at("url").get<Text>();
    RequestArgs::Headers headers;
    if (!key.empty()) {
        headers.headers["Authorization"] = "Bearer " + key;
    }
    for (int attempt = 1;; ++attempt) {
        HttpResponse response;
        try {
            HttpRequest client;
            response = client.request(
                HttpMethod::POST, url, RequestArgs::Json(body), headers,
                RequestArgs::Timeout(std::chrono::seconds(c.timeout)),
                RequestArgs::ConnectTimeout(
                    std::chrono::seconds(std::min(10, c.timeout))),
                RequestArgs::MaxResponseSize(16 * 1024 * 1024),
                RequestArgs::FollowRedirects{false});
        } catch (const CurlError &e) {
            response.status = e.httpStatus();
            if (response.status < 400) {
                throw std::runtime_error("Falha de transporte HTTP");
            }
            response.headers = e.headers();
        }
        const auto status = response.status;
        if (status >= 200 && status < 300) {
            if (!key.empty() && response.text.contains(key)) {
                throw std::runtime_error(
                    "Credencial detectada na resposta, saída descartada");
            }
            auto out = decode(req, response.text);
            out["attempts"] = attempt;
            out["http_status"] = status;
            return out;
        }
        const auto pause = response.retryAfter().value_or(
            std::chrono::seconds(1 << (attempt - 1)));
        if (attempt > c.retries ||
            !(status == 429 || status == 502 || status == 503 ||
              status == 504) ||
            pause > std::chrono::seconds(60)) {
            throw std::runtime_error(
                std::format("HTTP {} após {} tentativa(s)", status, attempt));
        }
        std::this_thread::sleep_for(pause);
    }
}
export Json send_provider(const ProviderConfig &c, const Json &req) {
    return send_chat(c, req, evaluate_provider);
}
} // namespace pdfocr::ocr::kg
