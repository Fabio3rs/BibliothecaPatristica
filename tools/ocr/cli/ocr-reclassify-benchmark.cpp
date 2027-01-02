#!/usr/bin/env -S cxx_execute --package=openssl --optimization=2
import std;
import argparse;
import openai;
import sqlite3;
import leptonica;
import pdfocr.ocr.png;
import pdfocr.ocr.cache_digest;
import pdfocr.ocr.editorial;
import pdfocr.ocr.reclassify;
import pdfocr.ocr.retry_benchmark;

using namespace pdfocr::ocr;
namespace fs = std::filesystem;
using J = openai::Json;
struct Options {
    static constexpr argparse::info argparse_info{
        .description = "Avaliação offline dos resultados de ocr-volume --reclassify"};
    argparse::positional<fs::path> manifest{.help = "pages.jsonl"};
    argparse::option<fs::path> versions{.value = "data/ocr_versions.db", .help = "Histórico somente leitura"};
    argparse::option<fs::path> out{.value = ".work/benchmark-reclassify", .help = "Diretório novo"};
};
std::ofstream output(const fs::path &path) {
    std::ofstream f;
    f.exceptions(std::ios::failbit | std::ios::badbit);
    f.open(path);
    return f;
}
struct Ref {
    long long id;
    std::string engine, hash;
    std::vector<EditorialSource> blocks;
};
struct History {
    decltype(sqlite3_open("")) db;
    explicit History(const fs::path &path) : db(sqlite3_open_v2(path.string(), SQLITE_OPEN_READONLY)) {
        sqlite3_busy_timeout(db, 5000);
    }
    std::vector<Ref> load(const J &r, const J &primary) {
        auto q = sqlite3_prepare_v2(db, R"(SELECT r.id,e.engine,r.text_hash,r.text_content
        FROM ocr_results r JOIN ocr_engine_versions e ON e.id=r.engine_version_id
        WHERE volume_id=?1 AND page_num=?2 AND image_hash=?3 AND
        (e.engine IN ('openai','ollama') OR r.id=?4) ORDER BY (r.id=?4) DESC,r.id DESC)");
        auto v = r.at("volume").get<std::string>(), png = r.at("png_sha256").get<std::string>();
        auto id = primary.is_null() ? -1 : primary.at("result_id").get<int>();
        for (int rc : {sqlite3_bind_text(q, 1, v), sqlite3_bind_int(q, 2, r.at("page").get<int>()),
                       sqlite3_bind_text(q, 3, png), sqlite3_bind_int(q, 4, id)}) {
            if (rc != SQLITE_OK) {
                throw sqlite3_error(rc, db.get());
            }
        }
        std::vector<Ref> result;
        std::set<std::string> hashes;
        for (;;) {
            auto rc = sqlite3_step(q);
            if (rc == SQLITE_DONE) {
                break;
            }
            if (rc != SQLITE_ROW) {
                throw sqlite3_error(rc, db.get());
            }
            std::string xml(sqlite3_column_string_view(q, 3));
            auto hash = sha256_hex(xml);
            if (hash != sqlite3_column_string_view(q, 2) || !hashes.insert(hash).second) {
                continue;
            }
            try {
                result.push_back({sqlite3_column_int64(q, 0), std::string(sqlite3_column_string_view(q, 1)),
                                  hash, editorial_sources(xml, true)});
            } catch (const std::invalid_argument &) {
                continue;
            }
        }
        if (id != -1 &&
            (result.empty() || result.front().id != id || primary.at("text_sha256") != result.front().hash)) {
            throw std::runtime_error("Referência do cache ausente ou divergente");
        }
        return result;
    }
};

struct Calibration {
    struct Bucket {
        std::vector<double> values;
        double sum = 0;
    };
    std::map<std::tuple<std::string, std::string, int, int, std::string>, Bucket> buckets;
    void add(const J &base, const Ref &ref, const std::string &volume) {
        std::vector<retry::Evidence> scripts;
        for (auto &b : ref.blocks) {
            scripts.push_back(retry::inspect(b.letters));
        }
        for (auto &block : base.at("blocks")) {
            for (auto &l : block.at("lines")) {
                if (l.at("candidate_block").is_null() || l.at("aligned") != true) {
                    continue;
                }
                int id = l.value("candidate_block", 0);
                if (id <= 0 || size_t(id) > scripts.size() ||
                    l.at("mean_confidence").is_null()) {
                    continue;
                }
                auto &script = scripts[id - 1];
                auto text = retry::letters(l.at("text").get<std::string>());
                if (!script.dominant() || text.size() < 8 || retry::inspect(text).script != script.script) {
                    continue;
                }
                auto c = l.at("mean_confidence").get<double>();
                if (c < 0) {
                    continue;
                }
                auto score = bench::overlap(text, ref.blocks[id - 1].letters, 3);
                auto model = l.at("profile").get<std::string>();
                int psm = l.at("psm").get<int>();
                auto put = [&](std::string v, int mode, int bin, std::string length) {
                    auto &b = buckets[{v, model, mode, bin, length}];
                    b.values.push_back(c);
                    b.sum += score;
                };
                put(volume, 0, -1, "all");
                put("*", 0, -1, "all");
                put("*", psm, std::min(9, int(c / 10)) * 10, text.size() < 40 ? "8-39" : "40+");
            }
        }
    }
    void save(fs::path path) {
        auto m = output(path / "confidence-by-model.tsv"), v = output(path / "confidence-by-volume.tsv");
        for (auto *f : {&m, &v}) {
            *f << "volume\tprofile\tpsm\tbin_start\tletters\tlines\tmean\tp10\tp25\tp50\tp75\tp90\tmean_"
                  "support\n";
        }
        for (auto &[key, b] : buckets) {
            auto &[vol, model, mode, bin, len] = key;
            auto &f = vol == "*" ? m : v;
            auto &x = b.values;
            std::ranges::sort(x);
            f << vol << '\t' << model << '\t' << mode << '\t' << bin << '\t' << len << '\t' << x.size()
              << '\t' << std::accumulate(x.begin(), x.end(), 0.) / x.size();
            for (double p : {.1, .25, .5, .75, .9}) {
                f << '\t' << x[size_t(p * (x.size() - 1))];
            }
            f << '\t' << b.sum / x.size() << '\n';
        }
        m.close();
        v.close();
    }
};

void similarity(std::ostream &out, const std::string &id, const J &a, const EditorialSource &ref) {
    auto text = a.at("text").get<std::string>();
    auto x = bench::normalize(text), y = bench::normalize(ref.text);
    out << id << '\t' << a.at("profile").get<std::string>() << '\t'
        << bench::overlap(retry::letters(text), ref.letters, 3) << '\t' << bench::overlap(x, y, 0) << '\t'
        << bench::overlap(x, y, 3);
    std::erase(x, U' ');
    std::erase(y, U' ');
    out << '\t' << bench::overlap(x, y, 2) << '\t' << bench::overlap(x, y, 3);
    if (x.size() && y.size() && y.size() <= 8000000 / x.size()) {
        auto s = bench::align(x, y);
        out << '\t' << s.edit << '\t' << s.local << '\t' << s.lcs;
    } else {
        out << "\tNA\tNA\tNA";
    }
    out << '\n';
}

struct Samples {
    std::map<std::string, std::map<std::string, J>> items;
    void add(const J &g, const std::string &id, const std::string &policies) {
        auto model = g.at("tested_profile").get<std::string>();
        std::string category;
        if (g.at("decision") == "accept") {
            category = "accepted";
        } else if (g.at("decision") == "keep") {
            category = "control";
        } else if (model == "syr") {
            if (g.at("candidate").at("confidence") >= 70 && g.at("candidate").value("support", 1.) < .5) {
                category = "high_confidence";
            } else if (policies == "A" || policies == "AB") {
                category = "flexible";
            }
        } else if (model == "ara" || model == "cop" || model == "hye-calfa-n" || model == "Ethiopic") {
            category = "other";
        }
        if (category.empty()) {
            return;
        }
        auto &bucket = items[category];
        bucket.emplace(sha256_hex(id), g);
        if (bucket.size() > (category == "flexible" ? 100 : 50)) {
            bucket.erase(std::prev(bucket.end()));
        }
    }
    int save(fs::path dir) {
        fs::create_directory(dir);
        auto data = output(dir / "data.js");
        data << "const samples=[\n";
        int count = 0;
        for (auto &[category, bucket] : items) {
            for (auto &[key, g] : bucket) {
                auto png = read_png(g.at("image").get<std::string>());
                if (sha256_hex(png.bytes) != g.at("png_sha256").get<std::string>()) {
                    throw std::runtime_error("PNG alterado");
                }
                auto [x, y, w, h] = g.at("bbox_xywh").get<retry::Bounds>();
                auto free_pix = [](Pix *p) { pixDestroy(&p); };
                auto free_box = [](BOX *b) { boxDestroy(&b); };
                using Image = std::unique_ptr<Pix, decltype(free_pix)>;
                Image img(pixReadMemPng(reinterpret_cast<const unsigned char *>(png.bytes.data()),
                                        png.bytes.size()));
                std::unique_ptr<BOX, decltype(free_box)> box(boxCreate(x, y, w, h));
                Image crop(img && box ? pixClipRectangle(img.get(), box.get(), nullptr) : nullptr);
                if (!crop || pixWrite((dir / (key + ".png")).c_str(), crop.get(), IFF_PNG)) {
                    throw std::runtime_error("Falha no recorte");
                }
                g["crop"] = key + ".png";
                g["category"] = category;
                data << g.dump() << ",\n";
                ++count;
            }
        }
        data << "];\n";
        data.close();
        fs::copy_file("tools/ocr/templates/retry-review.html", dir / "index.html");
        return count;
    }
};

struct Totals {
    int groups = 0, lines = 0;
    std::set<std::string> pages;
};
int main(int argc, char **argv) try {
    auto opts = argparse::parse_or_exit<Options>(argc, argv);
    auto dir = *opts.out;
    std::ifstream input(*opts.manifest);
    if (!input) {
        throw std::runtime_error("Manifesto indisponível");
    }
    History history(*opts.versions);
    if (!fs::create_directories(dir)) {
        throw std::runtime_error("Use um diretório novo");
    }
    auto candidates = output(dir / "candidates.jsonl"), consensus = output(dir / "consensus.tsv"),
         sim = output(dir / "similarity.tsv");
    consensus << "id\tmatched\tdistinct_texts\tllm_engines\tagree_script\tother_script\n";
    sim << "id\tside\tprofile\tcurrent_tri\twords\tspaced_tri\tbigram\ttrigram\tlevenshtein_"
           "similarity\tsmith_waterman\tlcs\n";
    Calibration calibration;
    Samples samples;
    std::map<std::pair<std::string, std::string>, Totals> totals;
    std::map<std::string, int> counts{{"multiple_engines",0},{"multiple_texts",0},{"multiple_xml_pages",0}};
    std::set<std::string> seen;
    for (std::string line; std::getline(input, line);) {
        auto r = J::parse(line);
        auto vol = r.at("volume").get<std::string>();
        auto page = vol + "-" + std::to_string(r.at("page").get<int>());
        if (!seen.insert(page).second) {
            throw std::runtime_error("Página duplicada " + page);
        }
        if (!r.contains("reclassification")) {
            if (r.at("status") != "missing_layout") {
                throw std::runtime_error("Execução incompleta " + page);
            }
            ++counts["missing_layout"];
            continue;
        }
        auto read = [&](const char *key) {
            std::ifstream file(r.at(key).get<std::string>());
            auto obj = J::parse(file);
            if (obj.at("png_sha256") != r.at("png_sha256") || obj.at("image") != r.at("image")) {
                throw std::runtime_error("Raster divergente " + page);
            }
            return obj;
        };
        auto d = read("json");
        const auto &meta = d.at("inputs").at("reclassify");
        auto refs = history.load(r, meta.at("reference"));
        if (!meta.at("reference").is_null() &&
            refs.front().hash == d.at("inputs").at("reference").get<std::string>()) {
            auto base = read("base_json");
            if (sha256_hex(base.dump()) != meta.at("base_sha256").get<std::string>()) {
                throw std::runtime_error("Base divergente " + page);
            }
            calibration.add(base, refs.front(), vol);
            ++counts["calibration_pages"];
        }
        if (refs.size() > 1) {
            ++counts["multiple_xml_pages"];
        }
        int tested = 0;
        for (auto g : d.at("reclassification").at("groups")) {
            if (g.contains("error")) {
                throw std::runtime_error("Grupo com erro " + page);
            }
            if (!g.contains("candidate")) {
                continue;
            }
            auto id = page + "-" + std::to_string(++tested);
            auto policies = bench::policy(g);
            auto model = g.at("tested_profile").get<std::string>();
            auto decision = g.at("decision").get<std::string>();
            ++counts[decision];
            auto record = [&](std::string name) {
                auto &t = totals[{model, name}];
                ++t.groups;
                t.lines += g.at("lines").size();
                t.pages.insert(page);
            };
            record(decision);
            for (auto ch : policies) {
                record(std::string(1, ch));
            }
            g["id"] = id;
            g["policies"] = policies;
            auto &a = g.at("original"), &b = g.at("candidate");
            if (g.at("source") == "icu") {
                const auto &ref = refs.at(0).blocks.at(g.at("reference_block").get<size_t>() - 1);
                similarity(sim, id + "\toriginal", a, ref);
                similarity(sim, id + "\tcandidate", b, ref);
            }
            auto [x, y, w, h] = g.at("bbox_xywh").get<retry::Bounds>();
            int width = d.at("width").get<int>(), height = d.at("height").get<int>();
            if (width <= 0 || height <= 0) {
                throw std::runtime_error("Dimensões inválidas");
            }
            retry::Bounds box{1000 * x / width, 1000 * y / height, 1000 * (x + w) / width,
                              1000 * (y + h) / height};
            auto original = retry::letters(a.at("text").get<std::string>());
            auto candidate = retry::letters(b.at("text").get<std::string>());
            std::set<std::string> engines;
            std::set<std::u32string> texts;
            int agree = 0, matched = 0;
            g["versions"] = J::array();
            for (auto &ref : refs) {
                auto hit = retry::match(ref.blocks, box, original);
                if (!hit.index) {
                    continue;
                }
                ++matched;
                auto &block = ref.blocks.at(hit.index - 1);
                if (!texts.insert(block.letters).second) {
                    continue;
                }
                if (ref.engine == "openai" || ref.engine == "ollama") {
                    engines.insert(ref.engine);
                }
                agree += hit.evidence.script == g.at("expected_script").get<std::string>();
                g["versions"].push_back({{"id", ref.id},
                                         {"engine", ref.engine},
                                         {"script", hit.evidence.script},
                                         {"block", hit.index},
                                         {"support", bench::overlap(candidate, block.letters, 3)},
                                         {"text", block.text}});
            }
            if (texts.size() > 1) {
                ++counts["multiple_texts"];
            }
            if (engines.size() > 1) {
                ++counts["multiple_engines"];
            }
            consensus << id << '\t' << matched << '\t' << texts.size() << '\t' << engines.size() << '\t'
                      << agree << '\t' << texts.size() - agree << '\n';
            candidates << g.dump() << '\n';
            samples.add(g, id, policies);
        }
        if (tested != r.at("reclassification").at("tested")) {
            throw std::runtime_error("Contagem divergente " + page);
        }
        if (seen.size() % 1000 == 0) {
            std::println(std::cerr, "{} páginas", seen.size());
        }
    }
    if (!input.eof() || seen.empty()) {
        throw std::runtime_error("Manifesto inválido");
    }
    candidates.close();
    consensus.close();
    sim.close();
    auto policies = output(dir / "policies.tsv");
    policies << "profile\tpolicy\tgroups\tpages\tlines\n";
    for (auto &[key, t] : totals) {
        policies << key.first << '\t' << key.second << '\t' << t.groups << '\t' << t.pages.size() << '\t'
                 << t.lines << '\n';
    }
    policies.close();
    calibration.save(dir);
    counts["samples"] = samples.save(dir / "samples");
    counts["pages"] = seen.size();
    J summary = {
        {"counts", counts}, {"manifest", opts.manifest->string()}, {"versions", opts.versions->string()}};
    auto report = output(dir / "summary.json");
    report << summary.dump(2) << '\n';
    report.close();
    std::println("{}", summary.dump());
} catch (const std::exception &e) {
    std::println(std::cerr, "ocr-reclassify-benchmark: {}", e.what());
    return 1;
}
