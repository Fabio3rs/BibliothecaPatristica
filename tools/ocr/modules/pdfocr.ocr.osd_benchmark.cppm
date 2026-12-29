export module pdfocr.ocr.osd_benchmark;

import std;

namespace pdfocr::ocr::osd_benchmark {

export struct Truth {
    std::string script, flag, secondary, volume, unit, split;
};

export struct Prediction {
    std::string id, model;
    int min_chars = 0, rotation = 0;
    bool ok = false;
    std::string script;
    double script_confidence = 0;
    int orientation = 0;
    double orientation_confidence = 0, ms = 0;
};

export struct Score {
    int truth = 0, predicted = 0, hit = 0;
    double recall() const { return truth ? double(hit) / truth : 0; }
    double precision() const { return predicted ? double(hit) / predicted : 0; }
    double f1() const {
        return truth + predicted ? 2. * hit / (truth + predicted) : 0;
    }
};

export struct Metrics {
    int total = 0, answered = 0, hit = 0, upright = 0, joint = 0, turned = 0;
    std::map<std::string, Score> scripts;
    std::map<std::pair<std::string, std::string>, int> confusion;
    double rate(int n) const { return total ? double(n) / total : 0; }
    // As médias por escrita usam só as escritas presentes na verdade visual.
    double balanced() const { return mean(&Score::recall); }
    double macro_f1() const { return mean(&Score::f1); }

  private:
    double mean(double (Score::*value)() const) const {
        double sum = 0;
        int n = 0;
        for (const auto &[name, s] : scripts) {
            if (s.truth > 0) {
                sum += (s.*value)();
                ++n;
            }
        }
        return n ? sum / n : 0;
    }
};

export std::vector<std::string> split(std::string_view line, char separator) {
    std::vector<std::string> fields;
    for (const auto part : std::views::split(line, separator)) {
        fields.emplace_back(std::string_view(part));
    }
    return fields;
}

export std::vector<std::vector<std::string>>
read_tsv(const std::filesystem::path &path, std::size_t columns) {
    std::ifstream in(path);
    std::string line;
    if (!in || !std::getline(in, line)) {
        throw std::runtime_error("TSV ausente ou vazio: " + path.string());
    }
    std::vector<std::vector<std::string>> rows;
    while (std::getline(in, line)) {
        rows.push_back(split(line, '\t'));
        if (rows.back().size() != columns) {
            throw std::runtime_error(std::format("{}: linha {} tem {} colunas",
                                                 path.string(), rows.size() + 1,
                                                 rows.back().size()));
        }
    }
    return rows;
}

export std::vector<Prediction>
read_predictions(const std::filesystem::path &path) {
    std::vector<Prediction> result;
    for (const auto &f : read_tsv(path, 10)) {
        result.push_back({f[0], f[1], std::stoi(f[2]), std::stoi(f[3]),
                          f[4] == "1", f[5], std::stod(f[6]), std::stoi(f[7]),
                          std::stod(f[8]), std::stod(f[9])});
    }
    return result;
}

export bool correct(const Truth &t, const Prediction &p) {
    return p.ok && p.script == t.script;
}

// Falha do OSD conta como erro de escrita e de orientação.
export void add(Metrics &m, const Truth &t, const Prediction &p) {
    const bool script = correct(t, p),
               upright = p.ok && p.orientation == p.rotation;
    ++m.total;
    m.answered += p.ok;
    m.hit += script;
    m.upright += upright;
    m.joint += script && upright;
    m.turned += p.ok && !upright;
    ++m.scripts[t.script].truth;
    m.scripts[t.script].hit += script;
    if (p.ok) {
        ++m.scripts[p.script].predicted;
    }
    ++m.confusion[{t.script, p.ok ? p.script : "FALHA"}];
}

export struct Interval {
    double low = 0, high = 0;
};

export struct Paired {
    std::string volume;
    Truth truth;
    Prediction first, second;
};

// Reamostra volumes inteiros: páginas do mesmo livro não são independentes.
export Interval bootstrap(const std::vector<Paired> &pairs, auto &&difference,
                          int rounds = 2000, std::uint64_t seed = 42) {
    std::map<std::string, std::vector<const Paired *>> groups;
    for (const auto &p : pairs) {
        groups[p.volume].push_back(&p);
    }
    if (groups.empty()) {
        return {};
    }
    std::vector<const std::vector<const Paired *> *> volumes;
    for (const auto &[name, list] : groups) {
        volumes.push_back(&list);
    }
    std::mt19937_64 random(seed);
    std::vector<double> values;
    for (int r = 0; r < rounds; ++r) {
        Metrics a, b;
        for (std::size_t k = 0; k < volumes.size(); ++k) {
            for (const Paired *p : *volumes[random() % volumes.size()]) {
                add(a, p->truth, p->first);
                add(b, p->truth, p->second);
            }
        }
        values.push_back(difference(a, b));
    }
    std::ranges::sort(values);
    return {values[values.size() * 25 / 1000],
            values[values.size() * 975 / 1000]};
}

export double percentile(std::vector<double> values, double q) {
    if (values.empty()) {
        return 0;
    }
    std::ranges::sort(values);
    return values[std::min(values.size() - 1, std::size_t(q * values.size()))];
}
} // namespace pdfocr::ocr::osd_benchmark
