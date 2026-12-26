export module pdfocr.ocr.kg_evaluation;
import std;
import nlohmann_json;
import pdfocr.ocr.kg_unicode;
import pdfocr.ocr.kg_contract;

namespace pdfocr::ocr::kg {
using Json = nlohmann::json;
using Str = std::string;
using Labels = std::set<Str>;
using Count = std::uint64_t;

namespace {
Str page_key(const Json &page) {
    const auto volume = page.at("volume").get<Str>();
    const auto hash = page.at("source_sha256").get<Str>();
    if (blank(volume) || !page.at("page").is_number_integer() ||
        page.at("page") < 0 || hash.size() != 64 ||
        hash.find_first_not_of("0123456789abcdef") != Str::npos) {
        throw std::invalid_argument("Identificação de página inválida");
    }
    return Json::array({volume, page.at("page"), hash}).dump();
}
Json ratio(Count n, Count d) {
    if (!d) {
        return nullptr;
    }
    return static_cast<double>(n) / d;
}
Str label_key(const Str &label) {
    Str key;
    bool space = false;
    for (const auto &g : glyphs(label)) {
        if (g.key == " ") {
            space = !key.empty();
        } else {
            if (space) {
                key += ' ';
                space = false;
            }
            key += g.key;
        }
    }
    if (key.empty()) {
        throw std::invalid_argument("Rótulo vazio");
    }
    return key;
}
struct Tokens {
    Count samples = 0, total = 0;
    void add(const Json &usage, const Str &field) {
        if (usage.contains(field)) {
            const auto &n = usage.at(field);
            if (n.is_number_integer() && n >= 0) {
                const auto value = n.get<Count>();
                if (value > std::numeric_limits<Count>::max() - total) {
                    throw std::overflow_error("Contagem de tokens excedida");
                }
                total += value;
                ++samples;
            }
        }
    }
    Json report() const {
        return {{"samples", samples},
                {"total", samples ? Json(total) : Json(nullptr)},
                {"mean", ratio(total, samples)}};
    }
};
struct Coverage {
    Count pages = 0, hits = 0, expected = 0;
    void add(const Labels &labels, const Labels &target) {
        ++pages;
        expected += target.size();
        for (const auto &label : labels) {
            hits += target.contains(label);
        }
    }
    Json report() const {
        return {{"pages", pages},
                {"hits", hits},
                {"expected", expected},
                {"fraction", ratio(hits, expected)}};
    }
};
struct Metrics {
    Count jobs = 0, cached = 0;
    std::map<Str, Count> statuses;
    Tokens input, output;
    std::vector<double> latency;
    void add(const Json &row) {
        ++jobs;
        const auto status = row.at("status").get<Str>();
        ++statuses[status];
        if (row.at("cached") == 1) {
            ++cached;
        } else {
            input.add(row.at("usage"), "prompt_tokens");
            output.add(row.at("usage"), "completion_tokens");
            const auto &ms = row.at("elapsed_ms");
            if (ms.is_number_integer() && ms >= 0) {
                latency.push_back(ms.get<double>());
            }
        }
    }
    Json report() {
        std::ranges::sort(latency);
        const auto n = latency.size();
        Json median = nullptr;
        if (n) {
            median = (latency[(n - 1) / 2] + latency[n / 2]) / 2;
        }
        return {{"jobs", jobs},
                {"cached", cached},
                {"statuses", statuses},
                {"prompt_tokens", input.report()},
                {"completion_tokens", output.report()},
                {"latency_ms", {{"samples", n}, {"median", median}}}};
    }
};
struct Group {
    Metrics metrics;
    Count concepts = 0, duplicates = 0, anchored = 0, quotes = 0, accepted = 0;
    std::map<Str, Count> methods;
    std::map<Str, Labels> pages;
    void add(const Json &row) {
        metrics.add(row);
        const auto &status = row.at("status");
        if ((status != "valid" && status != "review") ||
            row.at("structural_valid") != true) {
            return;
        }
        const auto key = page_key(row.at("prompt"));
        auto [it, inserted] = pages.try_emplace(key);
        if (!inserted) {
            throw std::invalid_argument(
                "Página repetida na mesma configuração");
        }
        Labels ocr_ids, seen;
        for (const auto &match : row.at("matches")) {
            ++quotes;
            ++methods[match.at("method").get<Str>()];
            if (match.at("accepted") == true) {
                ++accepted;
                if (match.at("source") == "ocr_block") {
                    ocr_ids.insert(match.at("evidence_id").get<Str>());
                }
            }
        }
        for (const auto &item : row.at("concepts")) {
            ++concepts;
            const auto label = label_key(item.at("label").get<Str>());
            if (!seen.insert(label).second) {
                ++duplicates;
            }
            for (const auto &id : item.at("evidence_ids")) {
                if (ocr_ids.contains(id.get<Str>())) {
                    ++anchored;
                    it->second.insert(label);
                    break;
                }
            }
        }
    }
    Json report() {
        auto out = metrics.report();
        out["eligible_pages"] = pages.size();
        out["evidence"] = {{"total", quotes},
                           {"accepted", accepted},
                           {"accepted_fraction", ratio(accepted, quotes)},
                           {"methods", methods}};
        out["concepts"] = {{"total", concepts},
                           {"with_ocr", anchored},
                           {"with_ocr_fraction", ratio(anchored, concepts)},
                           {"duplicates", duplicates},
                           {"redundancy", ratio(duplicates, concepts)}};
        return out;
    }
};

Json configuration(const Json &row) {
    auto config = row.at("config");
    config["provider"] = row.at("provider");
    config["url"] = row.at("url");
    config.erase("base_url");
    for (const auto *key : {"arm", "structured", "algorithm"}) {
        if (row.at("prompt").contains(key)) {
            config[key] = row.at("prompt").at(key);
        }
    }
    return config;
}

struct Support {
    std::map<Str, Count> counts;
    Count total = 0, supported = 0;
    void add(const Json &data) {
        for (auto it = data.begin(); it != data.end(); ++it) {
            const auto n = it.value().get<Count>();
            counts[it.key()] += n;
            total += n;
            if (it.key() == "supported") {
                supported += n;
            }
        }
    }
    Json report() const {
        return {{"counts", counts},
                {"total", total},
                {"supported_fraction", ratio(supported, total)}};
    }
};

struct JudgeGroup {
    Metrics metrics;
    Support items, links;
    std::map<Str, Count> relevance;
    Count approved = 0, eligible = 0;
    void add(const Json &row) {
        metrics.add(row);
        const auto &v = row.at("judgment_validation");
        const auto &status = row.at("status");
        if ((status != "valid" && status != "review") || !v.is_object() ||
            v.at("schema_valid") != true) {
            return;
        }
        ++eligible;
        approved += status == "valid";
        items.add(v.at("items"));
        links.add(v.at("links"));
        const auto &levels = v.at("relevance");
        for (auto it = levels.begin(); it != levels.end(); ++it) {
            relevance[it.key()] += it.value().get<Count>();
        }
    }
    Json report() {
        auto out = metrics.report();
        out["eligible_judgments"] = eligible;
        out["approved"] = approved;
        out["approved_fraction"] = ratio(approved, eligible);
        out["items"] = items.report();
        out["links"] = links.report();
        out["relevance"] = relevance;
        return out;
    }
};
} // namespace

export class Evaluation {
    std::map<Str, Group> groups;
    std::map<Str, JudgeGroup> judgments;
    std::map<Str, Labels> reference;

  public:
    void load_reference(std::istream &in) {
        Str line;
        while (std::getline(in, line)) {
            if (blank(line)) {
                continue;
            }
            const auto row = parse_json(line);
            const auto key = page_key(row);
            const auto &labels = row.at("labels");
            if (!labels.is_array() || labels.empty() ||
                reference.contains(key)) {
                throw std::invalid_argument(
                    "Referência vazia ou página duplicada");
            }
            for (const auto &label : labels) {
                reference[key].insert(label_key(label.get<Str>()));
            }
        }
        if (in.bad() || reference.empty()) {
            throw std::invalid_argument("Referência vazia ou ilegível");
        }
    }

    void add(const Json &row) {
        const auto config = configuration(row);
        if (row.at("prompt").value("kind", "") == "kg-judge-v1") {
            const auto &origin = row.at("origin");
            Json pair = {{"source_batch", origin.at("batch")},
                         {"configuration", configuration(origin)},
                         {"judge", config}};
            judgments[pair.dump()].add(row);
        } else {
            groups[config.dump()].add(row);
        }
    }

    void write(std::ostream &out, const Str &batch) {
        if (!judgments.empty()) {
            if (!reference.empty() || !groups.empty()) {
                throw std::invalid_argument(
                    "Compare rótulos de referência no lote de extrações");
            }
            for (auto &[key, group] : judgments) {
                auto row = group.report();
                row.update(Json::parse(key));
                row["batch"] = batch;
                out << row.dump() << '\n';
            }
            return;
        }
        if (groups.empty()) {
            throw std::invalid_argument("Lote sem tarefas");
        }
        // Only compare labels where every configuration yielded usable data.
        std::map<Str, Labels> common;
        for (const auto &[key, labels] : groups.begin()->second.pages) {
            if (std::ranges::all_of(groups, [&](const auto &entry) {
                    return entry.second.pages.contains(key);
                })) {
                auto &target = common[key];
                for (const auto &[name, group] : groups) {
                    const auto &items = group.pages.at(key);
                    target.insert(items.begin(), items.end());
                }
            }
        }
        if (!reference.empty() &&
            std::ranges::none_of(common, [&](const auto &entry) {
                return reference.contains(entry.first);
            })) {
            throw std::invalid_argument("Nenhuma referência corresponde às "
                                        "páginas comparáveis do lote");
        }
        for (auto &[name, group] : groups) {
            auto row = group.report();
            row["batch"] = batch;
            row["configuration"] = Json::parse(name);
            Coverage pooled, human;
            for (const auto &[key, target] : common) {
                const auto &labels = group.pages.at(key);
                pooled.add(labels, target);
                if (reference.contains(key)) {
                    human.add(labels, reference.at(key));
                }
            }
            row["union_coverage"] = pooled.report();
            if (!reference.empty()) {
                row["reference_coverage"] = human.report();
            }
            out << row.dump() << '\n';
        }
    }
};
} // namespace pdfocr::ocr::kg
