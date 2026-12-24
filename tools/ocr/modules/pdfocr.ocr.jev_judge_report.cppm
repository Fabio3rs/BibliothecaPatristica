export module pdfocr.ocr.jev_judge_report;
import std;
import sqlite3;
import cpprequests;
import pdfocr.ocr.jev_text;
import pdfocr.ocr.jev_judge_store;
namespace pdfocr::ocr::judge {
using J = nlohmann::json;
using Str = std::string;
struct Group {
    std::vector<double> scores, base;
    std::map<std::int64_t, std::vector<double>> gains;
    int wins = 0, ties = 0;
    void add(std::int64_t id, double value, std::optional<double> original) {
        scores.push_back(value);
        if (original) {
            base.push_back(*original);
            auto d = *original - value;
            gains[id].push_back(d);
            wins += d > 0;
            ties += d == 0;
        }
    }
    J summary() {
        std::ranges::sort(scores);
        auto n = scores.size();
        J result = {
            {"n", n},
            {"median", (scores[(n - 1) / 2] + scores[n / 2]) / 2},
            {"p10", scores[n / 10]},
            {"p90", scores[9 * n / 10]},
            {"mean", std::accumulate(scores.begin(), scores.end(), 0.) / n}};
        if (base.empty()) {
            return result;
        }
        result["pairs"] = base.size();
        result["lines"] = gains.size();
        result["wins"] = wins;
        result["ties"] = ties;
        result["win_rate"] = double(wins) / base.size();
        std::vector<double> means;
        for (auto &[id, ds] : gains) {
            means.push_back(std::accumulate(ds.begin(), ds.end(), 0.) /
                            ds.size());
        }
        result["mean_delta"] =
            std::accumulate(means.begin(), means.end(), 0.) / means.size();
        if (means.size() > 1) {
            std::mt19937_64 gen(42);
            std::vector<double> dist;
            for (int i = 0; i < 1000; ++i) {
                double total = 0;
                for (std::size_t k = 0; k < means.size(); ++k) {
                    total += means[gen() % means.size()];
                }
                dist.push_back(total / means.size());
            }
            std::ranges::sort(dist);
            result["delta_ci95"] = {dist[25], dist[974]};
        }
        for (double t : {.5, .75, .9, .95, .99}) {
            auto accepted = [=](double x) { return x >= t; };
            auto fp = std::ranges::count_if(scores, accepted);
            auto tp = std::ranges::count_if(base, accepted);
            result["thresholds"].push_back(
                {{"threshold", t},
                 {"fp", fp},
                 {"fn", base.size() - tp},
                 {"sensitivity", double(tp) / base.size()},
                 {"specificity", 1. - double(fp) / n}});
        }
        return result;
    }
};
export J report(Database &db, Str run) {
    auto q =
        db.query("select config from jev_judge_runs where run_id=?", {run});
    if (!db.row(q)) {
        throw std::runtime_error("run_not_found");
    }
    J out = {{"config", J::parse(db.field(q, 0))}, {"run_id", run}};
    auto rows = db.query(
        R"(SELECT line_id,task,result,metadata FROM jev_judge_results JOIN jev_judge_candidates USING(run_id,line_id) WHERE run_id=? ORDER BY line_id, json_extract(task,'$.kind')='original' DESC,id)",
        {run});
    std::map<Str, Group> groups;
    std::map<Str, std::vector<Str>> choices;
    int errors = 0, none = 0, labeled = 0, correct = 0, count = 0, unpaired = 0;
    std::int64_t last = -1;
    std::optional<double> base;
    while (db.row(rows)) {
        auto id = sqlite3_column_int64(rows, 0);
        if (last != id) {
            base.reset();
            last = id;
        }
        auto raw = db.field(rows, 2);
        if (raw.empty()) {
            ++errors;
            continue;
        }
        auto task = J::parse(db.field(rows, 1)), answer = J::parse(raw),
             meta = J::parse(db.field(rows, 3));
        auto kind = task.at("kind").get<Str>(),
             pos = task.at("position").get<Str>(),
             ref = meta.at("reference").get<Str>();
        if (answer.contains("choice")) {
            auto picked = answer.at("choice").get<Str>(),
                 expected = task.at("expected").get<Str>();
            ++count;
            none += picked == "none";
            if (!expected.empty()) {
                ++labeled;
                correct += picked == expected;
            }
            choices[std::format("{}-{}-{}", id, kind, pos)].push_back(
                picked == "none" ? Str{}
                                 : task.at("input").at(picked).get<Str>());
            continue;
        }
        auto score = answer.at("exact_match").get<double>();
        auto t = task.at("input").get<Str>();
        auto length = task.at("length").get<int>();
        auto band = length >= 80   ? "80+"
                    : length >= 60 ? "60-79"
                    : length >= 40 ? "40-59"
                                   : "<40";
        auto script = alphabet(ref.empty() ? t : ref);
        if (kind == "original") {
            base = score;
        }
        std::optional<double> paired;
        if (kind != "original" && kind != "candidate") {
            paired = base;
            if (!base) {
                ++unpaired;
                continue;
            }
        }
        if (kind == "candidate" && !ref.empty()) {
            kind = comparison_key(t) == comparison_key(ref) ? "review_match"
                                                            : "review_mismatch";
            if (comparison_key(t) != comparison_key(ref) &&
                task.at("sources").size() >= 2) {
                groups["shared_error"].add(id, score, {});
            }
        }
        for (auto &key : std::vector<Str>{
                 kind, kind + "/" + pos, kind + "/" + band, kind + "/" + script,
                 kind + "/" + band + "/" + script + "/" + pos}) {
            groups[key].add(id, score, paired);
        }
    }
    int repeated = 0, stable = 0;
    for (auto &[key, v] : choices) {
        if (v.size() > 1) {
            ++repeated;
            stable += std::ranges::all_of(
                v, [&](const Str &s) { return s == v.front(); });
        }
    }
    out["choices"] = {
        {"total", count},
        {"none", none},
        {"labeled", labeled},
        {"correct", correct},
        {"accuracy", labeled ? J(double(correct) / labeled) : J(nullptr)},
        {"stable", stable},
        {"repeated", repeated}};
    out["errors"] = errors;
    out["unpaired"] = unpaired;
    for (auto &[key, g] : groups) {
        out["scores"][key] = g.summary();
    }
    return out;
}
} // namespace pdfocr::ocr::judge
