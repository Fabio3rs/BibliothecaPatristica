export module pdfocr.ocr.osd_report;

import std;
import openai;
import pdfocr.ocr.osd_benchmark;

namespace pdfocr::ocr::osd_report {

namespace fs = std::filesystem;
using J = openai::Json;
using osd_benchmark::Metrics;
using osd_benchmark::Paired;
using osd_benchmark::Prediction;
using osd_benchmark::Truth;

export struct Options {
    fs::path out, crops;
    std::string base, candidate;
    int min_chars = 0;
    J environment;
    std::vector<J> manifest;
    std::map<std::string, Truth> truth;
    std::vector<Prediction> predictions;
};

class Table {
    std::ofstream file;

  public:
    Table(const fs::path &path, std::string_view header) : file(path) {
        if (!file) {
            throw std::runtime_error("Sem escrita em " + path.string());
        }
        file << header << '\n';
    }
    template <class... T> void row(const T &...value) {
        std::string line;
        ((line += (line.empty() ? "" : "\t") + cell(value)), ...);
        file << line << '\n';
    }
    static std::string cell(const std::string &v) {
        return v.empty() ? "-" : v;
    }
    static std::string cell(const char *v) { return v; }
    static std::string cell(double v) { return std::format("{:.4f}", v); }
    static std::string cell(int v) { return std::to_string(v); }
};

// Classes de escrita que existem no OSD distribuído com o Tesseract.
bool shared(const std::string &script) {
    static const std::set<std::string> known{"Latin",      "Greek",    "Arabic",
                                             "Hebrew",     "Cyrillic", "Han",
                                             "Devanagari", "Common"};
    return known.contains(script);
}

std::string escape(std::string_view text) {
    std::string out;
    for (const char c : text) {
        out += c == '&'   ? "&amp;"
               : c == '<' ? "&lt;"
               : c == '>' ? "&gt;"
               : c == '"' ? "&quot;"
                          : std::string(1, c);
    }
    return out;
}

J describe(const Metrics &m) {
    return {
        {"regions", m.total},
        {"coverage", m.rate(m.answered)},
        {"script_accuracy", m.rate(m.hit)},
        {"accuracy_when_answered", m.answered ? double(m.hit) / m.answered : 0},
        {"balanced_accuracy", m.balanced()},
        {"macro_f1", m.macro_f1()},
        {"orientation_accuracy", m.rate(m.upright)},
        {"joint_accuracy", m.rate(m.joint)},
        {"undue_rotations", m.turned}};
}

using Key = std::tuple<std::string, int, int,
                       std::string>; // região, mínimo, rotação, modelo

export void write(const Options &o) {
    fs::create_directories(o.out);
    std::map<Key, const Prediction *> index;
    std::set<int> minimums, rotations;
    std::set<std::string> models;
    for (const auto &p : o.predictions) {
        if (!index.emplace(Key{p.id, p.min_chars, p.rotation, p.model}, &p)
                 .second) {
            throw std::runtime_error("Predição repetida: " + p.id + " " +
                                     p.model);
        }
        minimums.insert(p.min_chars);
        rotations.insert(p.rotation);
        models.insert(p.model);
    }
    auto find = [&](const std::string &id, const std::string &model,
                    int rotation = 0) -> const Prediction & {
        const auto it = index.find({id, o.min_chars, rotation, model});
        if (it == index.end()) {
            throw std::runtime_error("Predição ausente: " + id + " " + model);
        }
        return *it->second;
    };

    // Agregações por recorte. Só escrita única entra nas métricas de escrita.
    using Group = std::tuple<std::string, int, std::string,
                             std::string>; // split, mínimo, modelo, grupo
    std::map<Group, Metrics> all, volumes, units;
    std::map<std::tuple<std::string, int, std::string, int>, Metrics> turns;
    std::map<Group, std::array<int, 2>> empties, mixed;
    for (const auto &p : o.predictions) {
        const Truth &t = o.truth.at(p.id);
        if (t.flag == "single") {
            osd_benchmark::add(
                turns[{t.split, p.min_chars, p.model, p.rotation}], t, p);
            if (p.rotation == 0) {
                osd_benchmark::add(all[{t.split, p.min_chars, p.model, ""}], t,
                                   p);
                osd_benchmark::add(
                    volumes[{t.split, p.min_chars, p.model, t.volume}], t, p);
                osd_benchmark::add(
                    units[{t.split, p.min_chars, p.model, t.unit}], t, p);
            }
        } else if (p.rotation == 0 && t.flag == "mixed") {
            auto &m = mixed[{t.split, p.min_chars, p.model, ""}];
            ++m[0];
            m[1] += p.ok && (p.script == t.script || p.script == t.secondary);
        } else if (p.rotation == 0 && t.flag != "ambiguous") {
            auto &e = empties[{t.split, p.min_chars, p.model, t.flag}];
            ++e[0];
            e[1] += p.ok;
        }
    }

    {
        Table table(o.out / "accuracy-by-script.tsv",
                    "split\tmin_chars\tmodel\tscript\tin_"
                    "original\tregions\tcorrect\trecall\tprecision\tf1");
        for (const auto &[key, m] : all) {
            for (const auto &[script, s] : m.scripts) {
                table.row(std::get<0>(key), std::get<1>(key), std::get<2>(key),
                          script, shared(script) ? "yes" : "no", s.truth, s.hit,
                          s.recall(), s.precision(), s.f1());
            }
        }
    }
    auto grouped = [&](const char *name, const char *column,
                       const std::map<Group, Metrics> &groups) {
        Table table(o.out / name,
                    std::format("split\tmin_chars\tmodel\t{}"
                                "\tregions\tcoverage\tscript_accuracy\t"
                                "orientation_accuracy\tjoint_accuracy",
                                column));
        for (const auto &[key, m] : groups) {
            const auto &[split, minimum, model, group] = key;
            table.row(split, minimum, model, group, m.total, m.rate(m.answered),
                      m.rate(m.hit), m.rate(m.upright), m.rate(m.joint));
        }
    };
    grouped("accuracy-by-volume.tsv", "volume", volumes);
    grouped("accuracy-by-region.tsv", "unit", units);
    grouped("accuracy-by-threshold.tsv", "all", all);
    {
        Table table(
            o.out / "orientation.tsv",
            "split\tmin_chars\tmodel\trotation\tkind\tregions\tcoverage\t"
            "orientation_accuracy\tscript_accuracy\tjoint_accuracy\tundue_"
            "rotations");
        for (const auto &[key, m] : turns) {
            const auto &[split, minimum, model, rotation] = key;
            table.row(split, minimum, model, rotation,
                      rotation ? "artificial" : "natural", m.total,
                      m.rate(m.answered), m.rate(m.upright), m.rate(m.hit),
                      m.rate(m.joint), m.turned);
        }
    }
    for (const auto &model : {o.base, o.candidate}) {
        Table table(o.out / ("confusion-" + model + ".tsv"),
                    "split\tmin_chars\ttruth\tpredicted\tregions");
        for (const auto &[key, m] : all) {
            if (std::get<2>(key) == model) {
                for (const auto &[pair, n] : m.confusion) {
                    table.row(std::get<0>(key), std::get<1>(key), pair.first,
                              pair.second, n);
                }
            }
        }
    }
    {
        std::map<std::tuple<std::string, std::string, std::string, std::string>,
                 std::vector<double>>
            values;
        for (const auto &p : o.predictions) {
            const Truth &t = o.truth.at(p.id);
            if (p.rotation == 0 && p.min_chars == o.min_chars && p.ok) {
                const std::string kind = t.flag != "single" ? t.flag
                                         : osd_benchmark::correct(t, p)
                                             ? "correct"
                                             : "wrong";
                values[{t.split, p.model, p.script, kind}].push_back(
                    p.script_confidence);
            }
        }
        Table table(o.out / "confidence-by-script.tsv",
                    "split\tmodel\tpredicted\tkind\tregions\tp10\tp50\tp90");
        for (const auto &[key, v] : values) {
            const auto &[split, model, script, kind] = key;
            table.row(split, model, script, kind, int(v.size()),
                      osd_benchmark::percentile(v, .1),
                      osd_benchmark::percentile(v, .5),
                      osd_benchmark::percentile(v, .9));
        }
    }

    // Comparação pareada no ponto de operação escolhido.
    std::map<std::string, std::vector<Paired>> pairs;
    std::map<std::tuple<std::string, std::string, std::string>,
             std::array<int, 3>>
        duel;
    Table failures(o.out / "failures.tsv",
                   "id\tsplit\tvolume\tunit\ttruth\tflag\tmodel");
    Table disagreements(o.out / "disagreements.tsv",
                        std::format("id\tsplit\tvolume\tunit\ttruth\tflag\t{0}"
                                    "\t{0}_conf\t{0}_turn\t{1}\t{1}_conf\t"
                                    "{1}_turn\toutcome",
                                    o.base, o.candidate));
    const std::array<std::string, 7> folders{
        "original-correct",   "migne-correct", "both-wrong",  "regressions",
        "orientation-errors", "ambiguous",     "both-correct"};
    fs::remove_all(o.out / "samples");
    std::map<std::string, int> copied;
    auto sample = [&](const std::string &folder, const std::string &id,
                      const std::string &suffix) {
        if (++copied[folder] <= 40) {
            fs::create_directories(o.out / "samples" / folder);
            fs::copy_file(o.crops / (id + ".png"),
                          o.out / "samples" / folder /
                              (id + "-" + suffix + ".png"),
                          fs::copy_options::overwrite_existing);
        }
    };
    for (const auto &f : folders) {
        if (f != "both-correct") {
            fs::create_directories(o.out / "samples" / f);
        }
    }
    std::string cards;
    for (const auto &row : o.manifest) {
        const std::string id = row.at("id").get<std::string>();
        const Truth &t = o.truth.at(id);
        const Prediction &a = find(id, o.base), &b = find(id, o.candidate);
        for (const Prediction *p : {&a, &b}) {
            if (!p->ok) {
                failures.row(id, t.split, t.volume, t.unit, t.script, t.flag,
                             p->model);
            }
        }
        const bool hit_a = osd_benchmark::correct(t, a),
                   hit_b = osd_benchmark::correct(t, b);
        std::string outcome = t.flag;
        const std::string names =
            std::format("{}-{}-{}", t.script, a.ok ? a.script : "falha",
                        b.ok ? b.script : "falha");
        if (t.flag == "single") {
            pairs[t.split].push_back({t.volume, t, a, b});
            for (const std::string &group :
                 {"volume:" + t.volume, "script:" + t.script,
                  std::string("all:")}) {
                ++duel[{t.split, group.substr(0, group.find(':')),
                        group.substr(group.find(':') + 1)}][hit_b && !hit_a ? 0
                                                            : hit_a && !hit_b
                                                                ? 1
                                                                : 2];
            }
            outcome = hit_a && hit_b ? "both-correct"
                      : hit_b        ? "migne-correct"
                      : hit_a        ? "original-correct"
                                     : "both-wrong";
            if (outcome != "both-correct") {
                sample(outcome, id, names);
            }
            if (outcome == "original-correct") {
                sample("regressions", id, names);
            }
            if (b.ok && b.orientation != 0) {
                sample("orientation-errors", id,
                       std::format("{}-{}", names, b.orientation));
            }
        } else if (t.flag == "ambiguous" || t.flag == "mixed") {
            sample("ambiguous", id, names);
        }
        if (a.ok != b.ok || a.script != b.script ||
            a.orientation != b.orientation) {
            disagreements.row(id, t.split, t.volume, t.unit, t.script, t.flag,
                              a.ok ? a.script : "FALHA", a.script_confidence,
                              a.orientation, b.ok ? b.script : "FALHA",
                              b.script_confidence, b.orientation, outcome);
        }
        auto answer = [](const Prediction &p) {
            return p.ok ? std::format("{} <small>{:.2f}{}</small>",
                                      escape(p.script), p.script_confidence,
                                      p.orientation
                                          ? std::format(" · {}°", p.orientation)
                                          : "")
                        : std::string("sem resposta");
        };
        const auto verdict = [&](bool hit) {
            return t.flag != "single" ? "na" : hit ? "ok" : "bad";
        };
        cards += std::format(
            "<article data-split=\"{}\" data-volume=\"{}\" data-script=\"{}\" "
            "data-unit=\"{}\" data-flag=\"{}\" "
            "data-outcome=\"{}\" data-conf=\"{:.3f}\" data-a=\"{}\" "
            "data-b=\"{}\"><img loading=\"lazy\" "
            "src=\"crops/{}.png\" alt=\"Recorte {}\"><p><b>{}</b> {} · {} · "
            "{}</p><dl><dt>Visual</dt><dd>{}{}</dd>"
            "<dt>{}</dt><dd class=\"{}\">{}</dd><dt>{}</dt><dd "
            "class=\"{}\">{}</dd></dl></article>\n",
            t.split, t.volume, t.script, t.unit, t.flag, outcome,
            b.script_confidence, a.ok ? a.script : "FALHA",
            b.ok ? b.script : "FALHA", id, id, id, t.volume, t.unit, t.split,
            t.script, t.secondary.empty() ? "" : " + " + t.secondary, o.base,
            verdict(hit_a), answer(a), o.candidate, verdict(hit_b), answer(b));
    }
    {
        Table table(o.out / "paired.tsv",
                    "split\tgroup\tname\tcandidate_wins\tbase_wins\tties");
        for (const auto &[key, n] : duel) {
            table.row(std::get<0>(key), std::get<1>(key), std::get<2>(key),
                      n[0], n[1], n[2]);
        }
    }

    J summary{{"base", o.base},
              {"candidate", o.candidate},
              {"min_chars", o.min_chars},
              {"verification", "visual, por modelo de linguagem, sem ver as "
                               "predições; não é anotação humana"}};
    for (const auto &[key, m] : all) {
        const auto &[split, minimum, model, unused] = key;
        J entry = describe(m);
        const auto &e = empties[{split, minimum, model, "none"}],
                   &d = empties[{split, minimum, model, "digits"}];
        const auto &x = mixed[key];
        entry["false_positives"] = {
            {"no_text", {{"regions", e[0]}, {"answered", e[1]}}},
            {"digits_only", {{"regions", d[0]}, {"answered", d[1]}}}};
        entry["mixed"] = {{"regions", x[0]}, {"either_script", x[1]}};
        for (const auto &[name, inside] :
             {std::pair{"scripts_in_original", true},
              {"scripts_absent", false}}) {
            int n = 0, hit = 0;
            double f1 = 0, count = 0;
            for (const auto &[script, s] : m.scripts) {
                if (s.truth && shared(script) == inside) {
                    n += s.truth;
                    hit += s.hit;
                    f1 += s.f1();
                    ++count;
                }
            }
            entry[name] = {{"regions", n},
                           {"script_accuracy", n ? double(hit) / n : 0},
                           {"macro_f1", count ? f1 / count : 0}};
        }
        summary["results"][split][std::format("min_chars_{}", minimum)][model] =
            entry;
    }
    for (const auto &[split, list] : pairs) {
        const auto &n = duel[{split, "all", ""}];
        J entry{{"candidate_wins", n[0]}, {"base_wins", n[1]}, {"ties", n[2]}};
        auto interval = [&](const char *name, auto metric) {
            Metrics a, b;
            for (const auto &p : list) {
                osd_benchmark::add(a, p.truth, p.first);
                osd_benchmark::add(b, p.truth, p.second);
            }
            auto difference = [&](const Metrics &x, const Metrics &y) {
                return metric(y) - metric(x);
            };
            const auto range = osd_benchmark::bootstrap(list, difference);
            entry["difference"][name] = {{"value", difference(a, b)},
                                         {"ci95", {range.low, range.high}}};
        };
        interval("script_accuracy",
                 [](const Metrics &m) { return m.rate(m.hit); });
        interval("macro_f1", [](const Metrics &m) { return m.macro_f1(); });
        interval("orientation_accuracy",
                 [](const Metrics &m) { return m.rate(m.upright); });
        interval("joint_accuracy",
                 [](const Metrics &m) { return m.rate(m.joint); });
        for (const std::string script :
             {"Latin", "Greek", "Arabic", "Syriac", "Armenian", "Ethiopic",
              "Coptic", "Georgian", "Cyrillic"}) {
            interval(("recall_" + script).c_str(), [script](const Metrics &m) {
                const auto it = m.scripts.find(script);
                return it == m.scripts.end() ? 0. : it->second.recall();
            });
        }
        summary["paired"][split] = entry;
    }
    std::ofstream(o.out / "summary.json") << summary.dump(2) << '\n';
    std::ofstream(o.out / "environment.json") << o.environment.dump(2) << '\n';
    std::ofstream manifest(o.out / "manifest.jsonl"),
        predictions(o.out / "predictions.jsonl");
    for (const auto &row : o.manifest) {
        manifest << row.dump() << '\n';
    }
    for (const auto &p : o.predictions) {
        predictions << J{{"id", p.id},
                         {"model", p.model},
                         {"min_chars", p.min_chars},
                         {"rotation", p.rotation},
                         {"ok", p.ok},
                         {"script", p.script},
                         {"script_confidence", p.script_confidence},
                         {"orientation", p.orientation},
                         {"orientation_confidence", p.orientation_confidence},
                         {"ms", p.ms}}
                           .dump()
                    << '\n';
    }

    // Os recortes ficam ao lado da página, que abre direto do disco.
    if (!fs::exists(o.out / "crops")) {
        fs::create_directory_symlink(fs::absolute(o.crops), o.out / "crops");
    }
    std::string rows;
    for (const auto &[key, m] : all) {
        if (std::get<1>(key) == o.min_chars) {
            rows += std::format(
                "<tr><td>{}</td><td>{}</td><td>{}</td><td>{:.1f}%</"
                "td><td>{:.1f}%</td><td>{:.3f}</td>"
                "<td>{:.1f}%</td><td>{:.1f}%</td></tr>",
                std::get<0>(key) == "test" ? "teste" : "desenvolvimento",
                escape(std::get<2>(key)), m.total, 100 * m.rate(m.answered),
                100 * m.rate(m.hit), m.macro_f1(), 100 * m.rate(m.upright),
                100 * m.rate(m.joint));
        }
    }
    static constexpr std::string_view head = R"(<!DOCTYPE html>
<html lang="pt-BR"><meta charset="utf-8"><meta name="viewport" content="width=device-width">
<title>OSD na Patrologia Orientalis</title>
<style>
:root{color-scheme:light dark;--line:light-dark(#ccc,#444);--ok:light-dark(#176b3a,#7fd6a0);--bad:light-dark(#a3261c,#ff9d91)}
body{font:16px/1.45 system-ui,sans-serif;margin:0 auto;max-width:1400px;padding:1rem}
table{border-collapse:collapse;font-variant-numeric:tabular-nums}td,th{border-bottom:1px solid var(--line);padding:.3rem .7rem;text-align:right}
td:nth-child(-n+2),th:nth-child(-n+2){text-align:left}.wide{overflow-x:auto}
form{position:sticky;top:0;background:Canvas;padding:.7rem 0;display:flex;flex-wrap:wrap;gap:.7rem;border-bottom:1px solid var(--line);z-index:1}
label{display:grid;font-size:.85rem}select,input{font:inherit;padding:.2rem}
main{display:grid;grid-template-columns:repeat(auto-fill,minmax(min(100%,420px),1fr));gap:1rem;margin-top:1rem}
article{border:1px solid var(--line);border-radius:6px;padding:.7rem;min-width:0}article[hidden]{display:none}
img{display:block;max-width:100%;max-height:220px;object-fit:contain;object-position:left top;background:#fff}
p{margin:.5rem 0}dl{display:grid;grid-template-columns:auto 1fr;gap:.1rem .8rem;margin:0}dd{margin:0}
.ok{color:var(--ok)}.bad{color:var(--bad)}.bad::before{content:"✗ "}.ok::before{content:"✓ "}
</style>
<h1>OSD na Patrologia Orientalis</h1>
)";
    static constexpr std::string_view script = R"(<script>
const cards=[...document.querySelectorAll("article")],form=document.querySelector("form");
for(const s of form.querySelectorAll("select[name]")){
 const values=[...new Set(cards.map(c=>c.dataset[s.name]))].sort();
 s.append(new Option("todos",""),...values.map(v=>new Option(v,v)));
}
function apply(){
 const f=new FormData(form);let n=0;
 for(const c of cards){
  const show=[...f].every(([k,v])=>v===""||(k==="low"?+c.dataset.conf>=+v:c.dataset[k]===v));
  c.hidden=!show;n+=show;
 }
 document.querySelector("output").textContent=n+" regiões";
}
form.addEventListener("input",apply);form.outcome.value="migne-correct";apply();
</script></html>
)";
    std::ofstream html(o.out / "report.html");
    html << head
         << std::format("<p>{} é o OSD distribuído com o Tesseract; {} é o "
                        "modelo treinado. Mínimo de {} caracteres nos "
                        "dois. A coluna Visual foi anotada por um modelo de "
                        "linguagem sem ver as respostas.</p>",
                        escape(o.base), escape(o.candidate), o.min_chars)
         << "<div "
            "class=\"wide\"><table><thead><tr><th>Conjunto</th><th>Modelo</"
            "th><th>Regiões</th><th>Respondeu</th>"
            "<th>Escrita certa</th><th>Macro-F1</th><th>Orientação "
            "certa</th><th>Ambas</th></tr></thead><tbody>"
         << rows << "</tbody></table></div><form>"
         << "<label>Conjunto<select "
            "name=\"split\"></select></label><label>Volume<select "
            "name=\"volume\"></select></label>"
            "<label>Escrita<select "
            "name=\"script\"></select></label><label>Unidade<select "
            "name=\"unit\"></select></label>"
            "<label>Tipo<select "
            "name=\"flag\"></select></label><label>Resultado<select "
            "name=\"outcome\"></select></label>"
         << std::format("<label>Resposta {}<select "
                        "name=\"a\"></select></label><label>Resposta {}<select "
                        "name=\"b\">"
                        "</select></label>",
                        escape(o.base), escape(o.candidate))
         << "<label>Confiança mínima<input name=\"low\" type=\"number\" "
            "step=\"0.5\" min=\"0\" size=\"5\"></label>"
            "<output></output></form><main>\n"
         << cards << "</main>" << script;
}
} // namespace pdfocr::ocr::osd_report
