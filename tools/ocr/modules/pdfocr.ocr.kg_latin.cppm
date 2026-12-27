export module pdfocr.ocr.kg_latin;

import std;
import gio;
import gobject;
import icu_uc;
import nlohmann_json;
import pdfocr.ocr.cache_digest;
import pdfocr.ocr.kg_contract;
import pdfocr.ocr.kg_unicode;

namespace pdfocr::ocr::kg::latin {
namespace {
using J = nlohmann::json;
using S = std::string;
struct Token {
    S surface;
    std::size_t start, end;
};

// Preserve the exact byte ranges. Never split a mixed-script word into
// apparently Latin subwords.
std::vector<Token> words(const S &text) {
    std::vector<Token> result;
    std::size_t start = 0, end = 0;
    bool latin = true;
    auto flush = [&] {
        if (end > start && latin) {
            result.push_back({text.substr(start, end - start), start, end});
        }
        start = end;
        latin = true;
    };
    for (const auto &g : glyphs(text)) {
        if (!g.letter && !g.digit) {
            flush();
            continue;
        }
        if (start == end) {
            start = g.start;
        }
        const auto cp = icu_74::UnicodeString::fromUTF8(g.key).char32At(0);
        latin = latin && g.letter &&
                u_getIntPropertyValue(cp, UCHAR_SCRIPT) == USCRIPT_LATIN;
        end = g.end;
    }
    flush();
    return result;
}

// No shell interpolation. The OCR goes exclusively to stdin, one word per line.
S invoke(const S &batch) {
    const char *argv[] = {"wordswasm", "--format", "analysis-v4",
                          "--input",   "-",        nullptr};
    auto flags = static_cast<GSubprocessFlags>(G_SUBPROCESS_FLAGS_STDIN_PIPE |
                                               G_SUBPROCESS_FLAGS_STDOUT_PIPE);
    GError *err = nullptr;
    std::unique_ptr<GSubprocess, decltype(&g_object_unref)> process(
        g_subprocess_newv(argv, flags, &err), g_object_unref);
    std::unique_ptr<GError, decltype(&g_error_free)> launch_error(err,
                                                                  g_error_free);
    if (!process) {
        throw std::runtime_error(err ? err->message
                                     : "Falha ao iniciar wordswasm");
    }
    char *output = nullptr;
    const bool ok = g_subprocess_communicate_utf8(
        process.get(), batch.c_str(), nullptr, &output, nullptr, &err);
    std::unique_ptr<GError, decltype(&g_error_free)> io_error(err,
                                                              g_error_free);
    std::unique_ptr<char, decltype(&g_free)> owned(output, g_free);
    if (!ok || !output || !g_subprocess_get_successful(process.get())) {
        throw std::runtime_error(err ? err->message
                                     : "Falha na execução do wordswasm");
    }
    return output;
}

using Key = std::pair<S, std::int64_t>;
using Lexemes = std::map<Key, J>;
Lexemes regular(const J &line) {
    Lexemes result;
    for (const auto &a : line.at("analyses")) {
        if (a.at("derivation").at("method") != "regular") {
            continue;
        }
        const auto &l = a.at("lexeme");
        if (!l.contains("entryId") || !l.at("entryId").is_number_integer()) {
            continue;
        }
        Key key{l.at("dictionary").get<S>(),
                l.at("entryId").get<std::int64_t>()};
        auto &item = result[key];
        if (item.is_null()) {
            item = {{"dictionary", key.first},
                    {"entry_id", key.second},
                    {"dictionary_form", l.at("dictionaryForm")},
                    {"part_of_speech", l.at("partOfSpeech")},
                    {"readings", J::array()}};
        }
        item.at("readings").push_back(a.at("morphology"));
    }
    return result;
}
struct Task {
    const J *source;
    S term;
    std::vector<Token> tokens;
};
} // namespace

// Candidates are diagnostics only. Never rewrite the model response or the OCR.
export nlohmann::json analyze(const nlohmann::json &missing) {
    J result = {{"engine", "wordswasm"},
                {"format", "analysis-v4"},
                {"review_required", !missing.empty()},
                {"unique_words", 0},
                {"candidates", J::array()},
                {"skipped", J::array()},
                {"unmatched", J::array()}};
    std::set<S> batch;
    std::vector<Task> tasks;
    for (const auto &item : missing) {
        auto term = item.at("term").get<S>();
        auto parts = words(term);
        auto tokens = words(item.at("quote").get_ref<const S &>());
        if (parts.size() != 1 || parts.front().surface != term ||
            tokens.empty()) {
            result["skipped"].push_back(item.at("path"));
            continue;
        }
        batch.insert(term);
        for (const auto &token : tokens) {
            batch.insert(token.surface);
        }
        tasks.push_back({&item, term, std::move(tokens)});
    }
    result["unique_words"] = batch.size();
    if (batch.empty()) {
        return result;
    }
    S stdin_text;
    for (const auto &word : batch) {
        stdin_text += word + "\n";
    }
    auto raw = invoke(stdin_text);
    result["analysis_sha256"] = sha256_hex(raw);
    std::istringstream lines(std::move(raw));
    std::map<S, Lexemes> analyses;
    for (S line; std::getline(lines, line);) {
        const auto row = parse_json(line);
        const auto term = row.at("query").at("text").get<S>();
        if (row.at("schema") != "whitakers-words.analysis" ||
            row.at("schemaVersion") != 4 || !batch.contains(term) ||
            !analyses.emplace(term, regular(row)).second) {
            throw std::runtime_error("Resposta wordswasm incompatível");
        }
    }
    if (analyses.size() != batch.size()) {
        throw std::runtime_error("Lote wordswasm incompleto");
    }
    for (const auto &task : tasks) {
        const auto &item = *task.source;
        const auto &requested = analyses.at(task.term);
        const auto base = item.at("start_byte").get<std::size_t>();
        bool found = false;
        for (const auto &token : task.tokens) {
            J shared = J::array(), other = J::array();
            for (const auto &[key, reading] : analyses.at(token.surface)) {
                if (requested.contains(key)) {
                    shared.push_back(reading);
                } else {
                    other.push_back(reading);
                }
            }
            if (shared.empty()) {
                continue;
            }
            found = true;
            result["candidates"].push_back({{"path", item.at("path")},
                                            {"term", task.term},
                                            {"surface", token.surface},
                                            {"locator", item.at("locator")},
                                            {"start_byte", base + token.start},
                                            {"end_byte", base + token.end},
                                            {"shared_lexemes", shared},
                                            {"alternative_lexemes", other}});
        }
        if (!found) {
            result["unmatched"].push_back(item.at("path"));
        }
    }
    return result;
}
} // namespace pdfocr::ocr::kg::latin
