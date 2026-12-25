export module pdfocr.ocr.language_detector;

import std;
import openai;
import pdfocr.ocr.cache_digest;
import pdfocr.ocr.layout;
import pdfocr.ocr.png;
import pdfocr.ocr.language_cache;
import pdfocr.ocr.language_ranges;
import pdfocr.ocr.language_prompt;

namespace pdfocr::ocr {

export struct DetectorOptions {
    std::string endpoint, model;
    std::optional<int> max_tokens;
    bool native = false, generate = false, image_first = false;
    bool defaults = false, think = false, refresh = false, verbose = false;
};

namespace {
using namespace std::literals;
using Json = openai::Json;

void require(bool ok, std::string_view what) {
    if (!ok) {
        throw std::runtime_error(std::string(what));
    }
}

std::string base64(std::string_view src) {
    constexpr std::string_view digits =
        "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    std::string out;
    out.reserve((src.size() + 2) / 3 * 4);
    unsigned bits = 0;
    unsigned n = 0;
    for (unsigned char c : src) {
        bits = (bits << 8) | c;
        n += 8;
        while (n >= 6) {
            n -= 6;
            out += digits[(bits >> n) & 63];
        }
    }
    if (n) {
        out += digits[(bits << (6 - n)) & 63];
    }
    while (out.size() % 4) {
        out += '=';
    }
    return out;
}

struct ModelConfig {
    std::string url;
    std::string model;
    std::string_view mode;
};

ModelConfig load_model_config(const DetectorOptions &opts) {
    auto url = opts.endpoint;
    if (!url.ends_with('/')) {
        url += '/';
    }
    require(url.ends_with("/v1/"), "Use OLLAMA_BASE_URL terminando em /v1/");
    require(!opts.model.empty(),
            "Informe um modelo em --model ou OLLAMA_MODEL");
    // O endereço configurado termina em /v1/. Na API nativa usamos /api/chat ou
    // /api/generate.
    if (opts.native) {
        url.resize(url.size() - 3);
    }
    const auto mode = opts.generate      ? "generate"
                      : opts.native      ? "native"
                      : opts.image_first ? "image-first"
                                         : "text-first";
    return {std::move(url), opts.model, mode};
}

Json response_cache_identity(const DetectorOptions &opts,
                             const ModelConfig &config,
                             const std::string &png_sha256,
                             const std::string &prompt, int line_count) {
    Json identity = {{"version", 1},
                     {"png_sha256", png_sha256},
                     {"prompt_sha256", sha256_hex(prompt)},
                     {"endpoint_sha256", sha256_hex(config.url)},
                     {"mode", config.mode},
                     {"defaults", opts.defaults},
                     {"lines", line_count}};
    if (!opts.defaults) {
        identity["options"] = {{"temperature", 0}};
    }
    return identity;
}

std::optional<Json>
load_cached_response(const LanguageCache &cache, const std::string &identity,
                     const std::string &png_sha256, const DetectorOptions &opts,
                     const ModelConfig &config, int line_count) {
    const auto hit = cache.lookup(sha256_hex(identity), identity, png_sha256);
    if (!hit) {
        return std::nullopt;
    }
    auto result = validate_language_ranges(hit->ranges, line_count);
    std::println(std::cerr, "cache=hit modo={} modelo={} linhas={}",
                 config.mode, hit->model, line_count);
    if (opts.verbose) {
        std::println(std::cerr, "texto bruto (cache):\n{}", hit->raw);
    }
    return result;
}

struct ModelResult {
    Json ranges;
    std::string raw;
    Json stats;
    long long ms;
};

ModelResult query_model(const DetectorOptions &opts, const ModelConfig &config,
                        const PngPage &page, const Layout &layout,
                        const std::string &prompt) {
    const auto &[url, model, mode] = config;
    auto &client = openai::start("ollama", "", true, url);
    client.setTimeouts(10s, 120s);
    Json request = {{"model", model}, {"stream", false}};
    Json message = {{"role", "user"}};
    if (opts.native) {
        auto &target = opts.generate ? request : message;
        target[opts.generate ? "prompt" : "content"] = prompt;
        target["images"] = Json::array({base64(page.bytes)});
        request["think"] = static_cast<bool>(opts.think);
        if (!opts.defaults) {
            request["options"]["temperature"] = 0;
        }
        if (opts.max_tokens) {
            request["options"]["num_predict"] = *opts.max_tokens;
        }
    } else {
        Json parts = Json::array();
        parts.push_back({{"type", "text"}, {"text", prompt}});
        parts.push_back(
            {{"type", "image_url"},
             {"image_url",
              {{"url", "data:image/png;base64," + base64(page.bytes)}}}});
        if (opts.image_first) {
            parts[0].swap(parts[1]);
        }
        message["content"] = std::move(parts);
        request["reasoning_effort"] = opts.think ? "low" : "none";
        if (!opts.defaults) {
            request["temperature"] = 0;
        }
        if (opts.max_tokens) {
            request["max_tokens"] = *opts.max_tokens;
        }
    }
    if (!opts.generate) {
        request["messages"] = Json::array();
        request["messages"].push_back(std::move(message));
    }

    const auto start = std::chrono::steady_clock::now();
    const auto response =
        opts.native
            ? openai::post(opts.generate ? "api/generate" : "api/chat", request)
            : openai::chat().create(std::move(request));
    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
                        std::chrono::steady_clock::now() - start)
                        .count();
    if (response.contains("error")) {
        throw std::runtime_error(response.at("error").dump());
    }
    Json stats = Json::object();
    if (opts.native) {
        for (auto key : {"prompt_eval_count", "eval_count", "done_reason"}) {
            if (response.contains(key)) {
                stats[key] = response.at(key);
            }
        }
        if (response.contains("total_duration")) {
            stats["ollama_ms"] =
                response.at("total_duration").get<double>() / 1e6;
        }
    } else if (response.contains("usage")) {
        stats = response.at("usage");
    }
    std::println(
        std::cerr,
        "modo={} defaults={} modelo={} linhas={} cliente_ms={} usage={}", mode,
        opts.defaults, model, layout.count, ms, stats.dump());
    const auto &choice = opts.native ? response : response.at("choices").at(0);
    if (opts.native) {
        require(response.value("done", false), "Resposta nativa incompleta");
    }
    auto raw = (opts.generate ? response.at("response")
                              : choice.at("message").at("content"))
                   .get<std::string>();
    if (opts.verbose) {
        std::println(std::cerr, "texto bruto:\n{}", raw);
    }
    require(choice.value(opts.native ? "done_reason" : "finish_reason", ""s) !=
                "length",
            "Saída truncada");
    return {validate_language_ranges(raw, layout.count), std::move(raw),
            std::move(stats), ms};
}

} // namespace

export openai::Json detect_languages(const DetectorOptions &opts,
                                     const PngPage &page, const Layout &layout,
                                     const LanguageCache *cache,
                                     const std::string &png_sha256,
                                     const std::string &prompt) {
    const auto config = load_model_config(opts);
    std::string meta;
    std::string key;
    if (cache) {
        auto identity = response_cache_identity(opts, config, png_sha256,
                                                prompt, layout.count);
        const auto shared_identity = identity.dump();
        key = sha256_hex(shared_identity);
        if (!opts.refresh) {
            if (auto hit =
                    load_cached_response(*cache, shared_identity, png_sha256,
                                         opts, config, layout.count)) {
                return std::move(*hit);
            }
            for (const auto version :
                 {PromptVersion::schema_example, PromptVersion::original}) {
                identity["prompt_sha256"] = sha256_hex(
                    make_prompt(page.width, page.height, layout, version));
                if (auto hit = load_cached_response(*cache, identity.dump(),
                                                    png_sha256, opts, config,
                                                    layout.count)) {
                    return std::move(*hit);
                }
            }
        }
        identity["prompt_sha256"] = sha256_hex(prompt);
        identity["model"] = config.model;
        identity["think"] = static_cast<bool>(opts.think);
        if (opts.max_tokens) {
            identity["max_tokens"] = *opts.max_tokens;
        }
        meta = identity.dump();
    }

    std::println(std::cerr, "cache={}",
                 !cache         ? "off"
                 : opts.refresh ? "refresh"
                                : "miss");
    auto result = query_model(opts, config, page, layout, prompt);
    if (cache) {
        cache->save(key, meta, result.ranges, result.raw, result.stats,
                    result.ms);
    }
    return std::move(result.ranges);
}

} // namespace pdfocr::ocr
