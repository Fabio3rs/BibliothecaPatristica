export module pdfocr.ocr.kg_mix;
import std;
import nlohmann_json;
import pdfocr.ocr.kg_spans;
import pdfocr.ocr.kg_volume;
import pdfocr.ocr.kg_work;

namespace pdfocr::ocr::kg {
namespace mix {
using J = nlohmann::json;
using S = std::string;
struct Section {
    S id;
    std::size_t begin, end;
    J hints = J::array();
};

// Select the complete parenthesis so that "circa" and alternative dates
// survive. Restrict automatic suggestions to the opening of each section.
void annotate(Section &s, const J &blocks, const J &manual) {
    static const std::regex date(
        R"(\([^()]{0,64}(?:an\.|anno)[ \t\n]+[0-9]{3,4}[^()]{0,64}\))",
        std::regex::icase);
    if (!manual.is_object()) {
        throw std::invalid_argument("Esperado objeto de pistas");
    }
    J cues = manual;
    std::size_t remaining = 480;
    for (auto i = s.begin; i < s.end && remaining && !cues.contains("when");
         ++i) {
        auto text = blocks.at(i).at("text").get<S>().substr(0, remaining);
        remaining -= text.size();
        std::smatch m;
        if (std::regex_search(text, m, date)) {
            cues["when"] = m.str();
        }
    }
    for (const auto &item : cues.items()) {
        const auto &role = item.key();
        const auto &value = item.value();
        const auto quote = value.get<S>();
        const J *source = nullptr;
        for (auto i = s.begin; i < s.end; ++i) {
            const auto &b = blocks.at(i);
            const auto &text = b.at("text").get_ref<const S &>();
            if (text.contains(quote)) {
                if (source) {
                    throw std::invalid_argument("Pista ambígua em " + s.id +
                                                " " + role);
                }
                source = &b;
            }
        }
        if (!source) {
            throw std::invalid_argument("Pista ausente em " + s.id + " " +
                                        role);
        }
        s.hints.push_back(
            {{"role", role},
             {"quote", quote},
             {"locator", source->at("id")},
             {"origin", manual.contains(role) ? "manual" : "opening_date"}});
    }
}
J slice(const J &items, std::size_t begin, std::size_t end) {
    return J(items.begin() + begin, items.begin() + end);
}
} // namespace mix

export nlohmann::json
plan_mixes(const nlohmann::json &manifest,
           const std::function<std::string(std::size_t)> &read_page,
           const nlohmann::json &catalog, const nlohmann::json &manual,
           int window, int output, int reserve, int small, int group) {
    using namespace mix;
    if (output <= 0 || reserve < 0 || window <= output ||
        window - output <= reserve || small <= 0 || group < small) {
        throw std::invalid_argument(
            "Janela, saída, reserva ou agrupamento inválidos");
    }
    const auto &key = manifest.at("work_key");
    if (manifest.contains("reading_context") || catalog.at("work_key") != key ||
        catalog.at("volume") != manifest.at("volume") ||
        manual.at("work_key") != key || !manual.at("sections").is_object()) {
        throw std::invalid_argument("Fontes incompatíveis com a obra");
    }
    auto blocks = delimit_work(manifest, read_page);
    std::vector<Section> sections;
    std::set<S> known;
    for (std::size_t i = 0; i < blocks.size();) {
        const auto id = blocks.at(i).at("section").get<S>();
        if (!known.insert(id).second) {
            throw std::invalid_argument("Seção descontínua");
        }
        auto begin = i;
        while (i < blocks.size() && blocks.at(i).at("section") == id) {
            ++i;
        }
        auto &s = sections.emplace_back(Section{id, begin, i});
        annotate(s, blocks, manual.at("sections").value(id, J::object()));
    }
    for (const auto &item : manual.at("sections").items()) {
        const auto &id = item.key();
        if (!known.contains(id)) {
            throw std::invalid_argument("Seção ausente: " + id);
        }
    }
    J plans = J::object();
    std::vector<S> texts;
    auto add = [&](const S &strategy, std::size_t first, std::size_t last,
                   bool contextual) {
        const auto begin = sections.at(first).begin,
                   end = sections.at(last - 1).end;
        J excerpt = {{"schema_version", manifest.at("schema_version")},
                     {"basis", manifest.at("basis")},
                     {"volume", manifest.at("volume")},
                     {"work_key", key},
                     {"spans", slice(manifest.at("spans"), begin, end)}};
        J ids = J::array();
        for (auto i = first; i < last; ++i) {
            const auto &s = sections.at(i);
            ids.push_back(s.id);
            if (contextual) {
                auto &context = excerpt["reading_context"];
                context["work_key"] = key;
                context["catalog"] = catalog;
                context["sections"][s.id] = s.hints;
            }
        }
        auto content = work_content(excerpt, slice(blocks, begin, end), "all");
        auto pos = texts.size();
        texts.push_back(std::move(content.system));
        texts.push_back(std::move(content.user));
        plans[strategy]["calls"].push_back({{"sections", ids},
                                            {"manifest", std::move(excerpt)},
                                            {"span_begin", begin},
                                            {"span_end", end},
                                            {"measurement", pos}});
    };
    std::vector<std::size_t> size_positions;
    add("whole", 0, sections.size(), false);
    add("whole_context", 0, sections.size(), true);
    for (std::size_t i = 0; i < sections.size(); ++i) {
        add("isolated", i, i + 1, false);
        add("context", i, i + 1, true);
        size_positions.push_back(texts.size());
        texts.push_back(
            slice(blocks, sections[i].begin, sections[i].end).dump());
    }
    auto measure = [&] {
        auto counts = count_kg_tokens(texts);
        for (auto &p : plans) {
            for (auto &call : p.at("calls")) {
                if (!call.contains("measurement")) {
                    continue;
                }
                const auto pos = call.at("measurement").get<std::size_t>();
                const auto input = counts.at(pos) + counts.at(pos + 1);
                call.erase("measurement");
                call["message_tokens"] = input;
                call["fits"] = input <= std::size_t(window - output - reserve);
                if (call.at("fits") == false) {
                    call["manifest"] = nullptr;
                }
            }
        }
        texts.clear();
        return counts;
    };
    auto counts = measure();
    J stats = J::array();
    std::vector<std::size_t> sizes;
    for (std::size_t i = 0; i < sections.size(); ++i) {
        auto n = counts.at(size_positions.at(i));
        sizes.push_back(n);
        stats.push_back({{"section", sections[i].id},
                         {"block_tokens", n},
                         {"hints", sections[i].hints}});
    }
    // Greedy groups of consecutive short sections. Never attach a small
    // document to a large one merely to fill the remaining window.
    for (std::size_t i = 0; i < sections.size();) {
        auto end = i + 1, total = sizes[i];
        if (total <= std::size_t(small)) {
            while (end < sizes.size() && sizes[end] <= std::size_t(small) &&
                   total + sizes[end] <= std::size_t(group)) {
                total += sizes[end++];
            }
        }
        add("grouped", i, end, true);
        i = end;
    }
    measure();
    J checked = J::array();
    std::size_t index = 0;
    for (auto &call : plans.at("grouped").at("calls")) {
        const auto n = call.at("sections").size();
        if (call.at("fits") == false && n > 1) {
            for (auto i = index; i < index + n; ++i) {
                checked.push_back(plans.at("context").at("calls").at(i));
            }
        } else {
            checked.push_back(std::move(call));
        }
        index += n;
    }
    plans["grouped"]["calls"] = std::move(checked);
    for (auto &p : plans) {
        std::size_t total = 0, blocked = 0;
        for (const auto &call : p.at("calls")) {
            total += call.at("message_tokens").get<std::size_t>();
            blocked += call.at("fits") == false;
        }
        p["message_tokens"] = total;
        p["blocked"] = blocked;
        p["count"] = p.at("calls").size();
    }
    return {{"schema_version", "kg-mix-v1"},
            {"mode", "dry_run"},
            {"work_key", key},
            {"budget",
             {{"context", window},
              {"max_tokens", output},
              {"reserve", reserve},
              {"small_tokens", small},
              {"group_tokens", group},
              {"encoding", "o200k_base"}}},
            {"sections", std::move(stats)},
            {"strategies", std::move(plans)}};
}
} // namespace pdfocr::ocr::kg
