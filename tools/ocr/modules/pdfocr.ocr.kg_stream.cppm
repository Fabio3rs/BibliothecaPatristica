export module pdfocr.ocr.kg_stream;
import std;
import gradus;
import nlohmann_json;
import pdfocr.ocr.kg_provider;
import pdfocr.ocr.kg_volume;

namespace pdfocr::ocr::kg::streaming {
using J = nlohmann::json;
using S = std::string;
using Clock = std::chrono::steady_clock;

export J send(const ProviderConfig &config, const J &request,
              const ChatDecoder &decode, const S &path,
              decltype(&receive_sdk_stream) receive = receive_sdk_stream) {
    std::ofstream file;
    const auto start = Clock::now();
    auto elapsed = [&] {
        return std::chrono::duration_cast<std::chrono::milliseconds>(
                   Clock::now() - start)
            .count();
    };
    if (!path.empty()) {
        file.open(path, std::ios::out | std::ios::noreplace);
        if (!file) {
            throw std::runtime_error(
                "Não foi possível criar um novo arquivo de stream: " + path);
        }
        file.exceptions(std::ios::failbit | std::ios::badbit);
    }
    auto write = [&](J row) {
        if (file.is_open()) {
            row["elapsed_ms"] = elapsed();
            file << row.dump() << std::endl;
        }
    };
    write({{"event", "start"}, {"model", config.model}});
    gradus::presentation::terminal_options opts;
    opts.layout =
        "{spinner} KG {elapsed} | {completed} eventos | ~{metric.tokens.value} "
        "| {metric.tokens.average} | ocioso {idle}";
    gradus::session session(opts);
    auto job = session.task("KG", {.unit = "eventos"});
    auto tokens = job.counter("tokens", "tok");
    S content;
    J usage = nullptr, finish = nullptr, first = nullptr;
    bool refused = false;
    auto last_count = start;
    auto count = [&] {
        tokens.set(count_kg_tokens({content}).at(0));
        last_count = Clock::now();
    };
    try {
        receive(config, request, [&](const J &chunk) {
            job.advance();
            if (chunk.contains("usage") && !chunk.at("usage").is_null()) {
                usage = chunk.at("usage");
                write({{"event", "usage"}, {"usage", usage}});
            }
            for (const auto &choice : chunk.at("choices")) {
                if (choice.value("index", 0) != 0 || !finish.is_null()) {
                    throw std::runtime_error("Escolha inesperada no stream");
                }
                const auto &delta = choice.at("delta");
                if (delta.contains("refusal") &&
                    !delta.at("refusal").is_null()) {
                    refused = true;
                }
                if (delta.contains("content") &&
                    !delta.at("content").is_null()) {
                    const auto &part = delta.at("content").get_ref<const S &>();
                    if (!part.empty()) {
                        if (content.empty()) {
                            first = elapsed();
                        }
                        content += part;
                        write({{"event", "delta"}, {"content", part}});
                        if (Clock::now() - last_count >=
                            std::chrono::seconds(1)) {
                            count();
                        }
                    }
                }
                if (choice.contains("finish_reason") &&
                    !choice.at("finish_reason").is_null()) {
                    finish = choice.at("finish_reason");
                }
            }
        });
        if (!finish.is_string()) {
            throw std::runtime_error("Stream sem motivo de término");
        }
        count();
        J message = {{"role", "assistant"}, {"content", std::move(content)}};
        if (refused) {
            message["refusal"] = true;
        }
        J envelope = {{"choices", J::array({{{"index", 0},
                                             {"message", std::move(message)},
                                             {"finish_reason", finish}}})},
                      {"usage", usage}};
        auto result = decode(request, envelope.dump());
        result["stream"] = {{"events", job.value()},
                            {"first_text_ms", first},
                            {"visible_tokens", tokens.value()}};
        write({{"event", "done"},
               {"finish_reason", finish},
               {"status", result.at("status")}});
        job.finish();
        session.stop();
        std::println(
            stderr,
            "KG · {} · {} tokens visíveis estimados · saída informada: {}",
            result.at("status").get<S>(), tokens.value(),
            usage.contains("completion_tokens")
                ? usage.at("completion_tokens").dump()
                : "indisponível");
        return result;
    } catch (...) {
        job.state(gradus::status::failed);
        session.stop();
        if (file.good()) {
            write({{"event", "interrupted"}, {"events", job.value()}});
        }
        throw;
    }
}
} // namespace pdfocr::ocr::kg::streaming
