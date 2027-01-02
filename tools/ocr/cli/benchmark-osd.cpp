#!/usr/bin/env -S cxx_execute --package=openssl --optimization=2
// Benchmark pareado de modelos OSD sobre recortes congelados da PO.
// clang-format off
//   benchmark-osd.cpp manifest OUT.jsonl
//   benchmark-osd.cpp crops MANIFEST.jsonl DIR
//   benchmark-osd.cpp pages OUT.jsonl
//   benchmark-osd.cpp run MANIFEST.jsonl OUT.tsv JOBS MIN_CHARS ROTACOES NOME=TESSDATA...
//   benchmark-osd.cpp score MANIFEST.jsonl ANNOTATIONS.tsv RUN.tsv...
//   benchmark-osd.cpp report SAIDA MANIFEST.jsonl ANNOTATIONS.tsv CROPS BASE CANDIDATO MIN_CHARS RUN.tsv...
//   benchmark-osd.cpp agreement PAGES.jsonl SAIDA.tsv RUN.tsv
//   benchmark-osd.cpp select MANIFEST.jsonl ANNOTATIONS.tsv SAIDA.tsv RUN.tsv...
// clang-format on
import std;
import openai;
import leptonica;
import pdfocr.ocr.cache_digest;
import pdfocr.ocr.osd;
import pdfocr.ocr.osd_benchmark;
import pdfocr.ocr.osd_report;

namespace fs = std::filesystem;
namespace osd = pdfocr::ocr::osd;
namespace bench = pdfocr::ocr::osd_benchmark;
using J = openai::Json;

constexpr int blocks_dev = 34, blocks_test = 60, pages_per_volume = 1,
              unknown_per_volume = 2;
const std::set<std::string> development{"PO002", "PO009", "PO012",
                                        "PO015", "PO023", "PO025"};
struct Region {
    std::string volume, unit, script, image, png;
    int page = 0;
    std::array<int, 4> box{};
    int lines = 0;
    std::string order;
};

J read_json(const fs::path &path) { return J::parse(osd::read_bytes(path)); }

// Letras por escrita, por faixas Unicode.
std::map<std::string, int> count_letters(const std::string &text) {
    static constexpr std::array<std::tuple<char32_t, char32_t, const char *>,
                                17>
        ranges{{{0x41, 0x24F, "Latin"},
                {0x370, 0x3E1, "Greek"},
                {0x3E2, 0x3EF, "Coptic"},
                {0x3F0, 0x3FF, "Greek"},
                {0x400, 0x52F, "Cyrillic"},
                {0x531, 0x58F, "Armenian"},
                {0x5D0, 0x5EA, "Hebrew"},
                {0x620, 0x6FF, "Arabic"},
                {0x710, 0x74A, "Syriac"},
                {0x10A0, 0x10FF, "Georgian"},
                {0x1200, 0x139F, "Ethiopic"},
                {0x1E00, 0x1EFF, "Latin"},
                {0x1F00, 0x1FFF, "Greek"},
                {0x2C80, 0x2CFF, "Coptic"},
                {0x2D00, 0x2D2F, "Georgian"},
                {0xFB1D, 0xFB4F, "Hebrew"},
                {0xFB50, 0xFEFC, "Arabic"}}};
    std::map<std::string, int> count;
    for (std::size_t i = 0; i < text.size();) {
        const unsigned char head = text[i];
        const int size = head < 0x80   ? 1
                         : head < 0xE0 ? 2
                         : head < 0xF0 ? 3
                                       : 4;
        char32_t c = size == 1 ? head : head & (0xFF >> (size + 1));
        for (int k = 1; k < size && i + k < text.size(); ++k) {
            c = c << 6 | (static_cast<unsigned char>(text[i + k]) & 0x3F);
        }
        i += size;
        for (const auto &[first, last, script] : ranges) {
            if (c >= first && c <= last) {
                ++count[script];
                break;
            }
        }
    }
    return count;
}

// Escrita que responde por pelo menos `share` das letras.
std::string dominant(const std::map<std::string, int> &count, double share,
                     bool oriental = false) {
    int total = 0;
    std::pair<int, std::string> best{0, ""};
    for (const auto &[script, n] : count) {
        total += n;
        if (!oriental || (script != "Latin" && script != "Greek")) {
            best = std::max(best, {n, script});
        }
    }
    return total > 0 && best.first >= share * total ? best.second : "";
}

// Pré-rótulo só para estratificar. As faixas de idioma do cache erram muito em
// linhas curtas, então use a confiança do OCR e a transcrição da página.
std::string line_script(const J &line, const std::string &oriental) {
    const auto text = count_letters(line.at("text").get<std::string>());
    const auto &confidence = line.at("mean_confidence");
    if (confidence.is_null() || text.empty()) {
        return "Unknown";
    }
    const double value = confidence.get<double>();
    if (value >= 70) {
        return dominant(text, .85);
    }
    return value < 55 ? oriental : "";
}

// Transcrição histórica da página.
std::map<std::string, int> reference_letters(const std::string &volume,
                                             int page) {
    static const auto index = [] {
        std::map<std::string, fs::path> files;
        for (const auto &v : fs::directory_iterator("teste")) {
            const std::string name = v.path().filename().string();
            if (!v.is_directory() || !name.starts_with("PO")) {
                continue;
            }
            for (const auto &f : fs::directory_iterator(v.path() / "text")) {
                const std::string stem = f.path().stem().string();
                if (f.path().extension() == ".txt" && stem.contains('-')) {
                    files[name + stem.substr(stem.rfind('-'))] = f.path();
                }
            }
        }
        return files;
    }();
    const auto found = index.find(std::format("{}-{:03}", volume, page));
    return found == index.end() ? std::map<std::string, int>{}
                                : count_letters(osd::read_bytes(found->second));
}
std::vector<Region> page_regions(const fs::path &file,
                                 const std::string &volume) {
    const J page = read_json(file);
    const std::string image = page.at("image").get<std::string>();
    const std::string stem = fs::path(image).stem().string();
    Region base{.volume = volume,
                .image = image,
                .png = page.at("png_sha256").get<std::string>()};
    base.page = std::stoi(stem.substr(stem.rfind('-') + 1));
    const std::string oriental =
        dominant(reference_letters(volume, base.page), .3, true);
    std::vector<Region> result;
    std::map<std::string, int> count;
    int all = 0;
    for (const auto &block : page.at("blocks")) {
        std::optional<Region> open;
        auto close = [&] {
            if (open && !open->script.empty() && open->box[3] >= 18 &&
                open->box[2] >= 60) {
                open->unit = open->lines == 1 ? "line" : "block";
                result.push_back(*open);
            }
            open.reset();
        };
        for (const auto &line : block.at("lines")) {
            const auto box = line.at("bbox").get<std::array<int, 4>>();
            const std::string script = line_script(line, oriental);
            ++all;
            ++count[script];
            if (!open || open->script != script || open->lines >= 12) {
                close();
                open = base;
                open->script = script;
                open->box = box;
                open->lines = 1;
                continue;
            }
            const int right =
                std::max(open->box[0] + open->box[2], box[0] + box[2]);
            const int bottom =
                std::max(open->box[1] + open->box[3], box[1] + box[3]);
            open->box[0] = std::min(open->box[0], box[0]);
            open->box[1] = std::min(open->box[1], box[1]);
            open->box[2] = right - open->box[0];
            open->box[3] = bottom - open->box[1];
            ++open->lines;
        }
        close();
    }
    for (const auto &[script, n] : count) {
        if (!script.empty() && script != "Unknown" && n >= 12 &&
            n * 10 >= all * 7) {
            Region whole = base;
            whole.unit = "page";
            whole.script = script;
            whole.box = {0, 0, page.at("width").get<int>(),
                         page.at("height").get<int>()};
            whole.lines = all;
            result.push_back(whole);
        }
    }
    for (auto &r : result) {
        r.order = pdfocr::ocr::sha256_hex(
            std::format("osd-manifest-3:{}:{}:{}:{}:{}:{}:{}", r.png, r.unit,
                        r.box[0], r.box[1], r.box[2], r.box[3], r.script));
    }
    return result;
}

template <class F> void parallel(std::size_t count, int jobs, F body) {
    std::atomic<std::size_t> next = 0;
    std::mutex lock;
    std::exception_ptr failure;
    {
        std::vector<std::jthread> pool;
        for (int j = 0; j < jobs; ++j) {
            pool.emplace_back([&] {
                try {
                    auto state = body.start();
                    for (std::size_t i; (i = next++) < count;) {
                        body(state, i);
                    }
                } catch (...) {
                    std::scoped_lock guard(lock);
                    failure = std::current_exception();
                    next = count;
                }
            });
        }
    }
    if (failure) {
        std::rethrow_exception(failure);
    }
}

int manifest(const fs::path &out) {
    if (fs::exists(out)) {
        throw std::runtime_error(
            "O manifesto é congelado. Escolha um destino novo.");
    }
    const fs::path root = ".work/ocr-blocos";
    std::vector<std::pair<std::string, fs::path>> files;
    for (const auto &volume : fs::directory_iterator(root)) {
        if (!volume.is_directory() ||
            !volume.path().filename().string().starts_with("PO")) {
            continue;
        }
        for (const auto &page : fs::directory_iterator(volume.path())) {
            std::optional<fs::path> latest;
            for (const auto &run : fs::directory_iterator(page.path())) {
                const fs::path file = run.path() / "page.json";
                if (fs::exists(file) &&
                    (!latest || fs::last_write_time(*latest) <
                                    fs::last_write_time(file))) {
                    latest = file;
                }
            }
            if (latest) {
                files.emplace_back(volume.path().filename().string(), *latest);
            }
        }
    }
    std::ranges::sort(files);
    std::vector<std::vector<Region>> found(files.size());
    struct Scan {
        const std::vector<std::pair<std::string, fs::path>> &files;
        std::vector<std::vector<Region>> &found;
        int start() { return 0; }
        void operator()(int, std::size_t i) {
            found[i] = page_regions(files[i].second, files[i].first);
        }
    };
    parallel(files.size(), 20, Scan{files, found});

    // Rodízio entre volumes e entre linha e bloco dentro de cada escrita.
    std::map<std::string, std::map<std::string, std::vector<Region>>> strata;
    for (const auto &list : found) {
        for (const auto &r : list) {
            const bool dev = development.contains(r.volume);
            const std::string kind = r.unit == "page" ? "page" : "region";
            strata[std::format("{}|{}|{}", dev ? "dev" : "test", kind,
                               r.script)][r.volume + r.unit]
                .push_back(r);
        }
    }
    std::vector<Region> chosen;
    for (auto &[key, groups] : strata) {
        const bool page = key.contains("|page|"),
                   unknown = key.ends_with("|Unknown");
        const std::size_t limit =
            key.starts_with("dev") ? blocks_dev : blocks_test;
        for (auto &[name, list] : groups) {
            std::ranges::sort(list, {}, &Region::order);
        }
        const std::size_t depth = page      ? pages_per_volume
                                  : unknown ? unknown_per_volume
                                            : 1000;
        std::size_t taken = 0;
        for (std::size_t k = 0; k < depth && taken < limit; ++k) {
            const std::size_t before = taken;
            for (auto &[name, list] : groups) {
                if (k < list.size() && taken < limit) {
                    chosen.push_back(list[k]);
                    ++taken;
                }
            }
            if (taken == before) {
                break;
            }
        }
    }
    // Ordem embaralhada: a revisão visual não vê o estrato de origem.
    std::ranges::sort(chosen, {}, &Region::order);
    std::ofstream file(out);
    std::map<std::string, std::string> digest;
    int id = 0;
    for (const auto &r : chosen) {
        if (!digest.contains(r.image)) {
            digest[r.image] = pdfocr::ocr::sha256_hex(osd::read_bytes(r.image));
        }
        if (digest[r.image] != r.png) {
            std::println(std::cerr, "raster divergente, ignorado: {}", r.image);
            continue;
        }
        file << J{{"id", std::format("R{:04}", ++id)},
                  {"volume", r.volume},
                  {"page", r.page},
                  {"split", development.contains(r.volume) ? "dev" : "test"},
                  {"unit", r.unit},
                  {"bbox", r.box},
                  {"lines", r.lines},
                  {"image", r.image},
                  {"png_sha256", r.png},
                  {"automatic_script", r.script}}
                    .dump()
             << '\n';
    }
    std::println(std::cerr, "páginas {} | regiões {}", files.size(), id);
    return 0;
}

std::vector<J> read_manifest(const fs::path &path) {
    std::vector<J> rows;
    std::ifstream in(path);
    if (!in) {
        throw std::runtime_error("Manifesto ausente");
    }
    for (std::string line; std::getline(in, line);) {
        rows.push_back(J::parse(line));
    }
    return rows;
}

osd::Image region_image(const J &row) {
    const std::string bytes =
        osd::read_bytes(row.at("image").get<std::string>());
    if (pdfocr::ocr::sha256_hex(bytes) !=
        row.at("png_sha256").get<std::string>()) {
        throw std::runtime_error("PNG difere do manifesto: " +
                                 row.at("id").get<std::string>());
    }
    const auto page = osd::decode(bytes);
    if (!page) {
        throw std::runtime_error("PNG inválido: " +
                                 row.at("id").get<std::string>());
    }
    const auto b = row.at("bbox").get<std::array<int, 4>>();
    return osd::crop(page.get(), b[0], b[1], b[2], b[3]);
}

int crops(const fs::path &source, const fs::path &out) {
    const auto rows = read_manifest(source);
    fs::create_directories(out);
    struct Write {
        const std::vector<J> &rows;
        const fs::path &out;
        int start() { return 0; }
        void operator()(int, std::size_t i) {
            const auto image = region_image(rows[i]);
            const fs::path path =
                out / (rows[i].at("id").get<std::string>() + ".png");
            if (pixWritePng(path.c_str(), image.get(), 0) != 0) {
                throw std::runtime_error("Falha gravando " + path.string());
            }
        }
    };
    parallel(rows.size(), 16, Write{rows, out});
    return 0;
}

int run(const std::vector<std::string> &args) {
    if (args.size() < 6) {
        throw std::invalid_argument(
            "run MANIFEST OUT.tsv JOBS MIN_CHARS ROTACOES NOME=TESSDATA...");
    }
    const auto rows = read_manifest(args[0]);
    const int jobs = std::stoi(args[2]), minimum = std::stoi(args[3]);
    std::vector<int> turns;
    for (const auto part : std::views::split(args[4], ',')) {
        turns.push_back(std::stoi(std::string(std::string_view(part))) / 90);
    }
    std::vector<std::pair<std::string, fs::path>> models;
    for (const auto &item : args | std::views::drop(5)) {
        const auto cut = item.find('=');
        if (cut == std::string::npos) {
            throw std::invalid_argument("Modelo sem NOME=TESSDATA: " + item);
        }
        models.emplace_back(item.substr(0, cut), item.substr(cut + 1));
    }
    std::vector<std::string> output(rows.size());
    std::mutex lock;
    std::map<std::string, std::string> digests;
    struct Work {
        const std::vector<J> &rows;
        const std::vector<int> &turns;
        const std::vector<std::pair<std::string, fs::path>> &models;
        std::vector<std::string> &output;
        std::mutex &lock;
        std::map<std::string, std::string> &digests;
        int minimum;
        std::vector<std::unique_ptr<osd::Engine>> start() {
            std::vector<std::unique_ptr<osd::Engine>> engines;
            for (const auto &[name, path] : models) {
                engines.push_back(std::make_unique<osd::Engine>(path, minimum));
                std::scoped_lock guard(lock);
                digests[name] = engines.back()->sha256();
            }
            return engines;
        }
        void operator()(std::vector<std::unique_ptr<osd::Engine>> &engines,
                        std::size_t i) {
            const auto image = region_image(rows[i]);
            for (const int turn : turns) {
                const auto view = osd::rotate(image.get(), turn);
                for (std::size_t m = 0; m < engines.size(); ++m) {
                    const auto begin = std::chrono::steady_clock::now();
                    const auto d = engines[m]->detect(view.get());
                    const double ms =
                        std::chrono::duration<double, std::milli>(
                            std::chrono::steady_clock::now() - begin)
                            .count();
                    // orientation é a rotação horária já presente na imagem.
                    output[i] += std::format(
                        "{}\t{}\t{}\t{}\t{}\t{}\t{:.3f}\t{}\t{:.3f}\t{:.2f}\n",
                        rows[i].at("id").get<std::string>(), models[m].first,
                        minimum, turn * 90, d.ok ? 1 : 0,
                        osd::canonical_script(d.script), d.script_confidence,
                        d.orientation, d.orientation_confidence, ms);
                }
            }
        }
    };
    parallel(rows.size(), jobs,
             Work{rows, turns, models, output, lock, digests, minimum});
    std::ofstream file(args[1]);
    file << "id\tmodel\tmin_chars\trotation\tok\tscript\tscript_"
            "conf\torientation\torientation_conf\tms\n";
    for (const auto &text : output) {
        file << text;
    }
    std::ofstream list(args[1] + ".models");
    list << "model\tsha256\tbytes\ttessdata\n";
    for (const auto &[name, path] : models) {
        std::println(list, "{}\t{}\t{}\t{}", name, digests.at(name),
                     fs::file_size(path / "osd.traineddata"),
                     fs::absolute(path).string());
    }
    return 0;
}

std::map<std::string, bench::Truth> read_truth(const fs::path &manifest,
                                               const fs::path &annotations) {
    std::map<std::string, bench::Truth> truth;
    for (const auto &f : bench::read_tsv(annotations, 5)) {
        truth[f[0]] = {.script = f[1], .flag = f[2], .secondary = f[3]};
    }
    for (const auto &row : read_manifest(manifest)) {
        auto &t = truth.at(row.at("id").get<std::string>());
        t.volume = row.at("volume").get<std::string>();
        t.unit = row.at("unit").get<std::string>();
        t.split = row.at("split").get<std::string>();
    }
    return truth;
}

// Resumo por execução. Só regiões de escrita única entram nas métricas de
// escrita; falsos positivos são respostas em regiões sem letras.
int score(const std::vector<std::string> &args) {
    const auto truth = read_truth(args.at(0), args.at(1));
    std::map<std::string, bench::Metrics> metrics;
    std::map<std::string, std::array<int, 4>> other;
    for (const auto &file : args | std::views::drop(2)) {
        for (const auto &p : bench::read_predictions(file)) {
            const auto &t = truth.at(p.id);
            const std::string key = std::format("{} min={} rot={}", p.model,
                                                p.min_chars, p.rotation);
            auto &o = other[key];
            if (t.flag == "single") {
                bench::add(metrics[key], t, p);
            } else if (t.flag == "mixed") {
                ++o[0];
                o[1] +=
                    p.ok && (p.script == t.script || p.script == t.secondary);
            } else if (t.flag != "ambiguous") {
                ++o[2];
                o[3] += p.ok;
            }
        }
    }
    for (const auto &[key, m] : metrics) {
        const auto &o = other[key];
        std::println("\n{} | n {} | respostas {:.1f}% | acerto {:.1f}% | "
                     "balanceado {:.1f}% | macro-F1 {:.3f} | "
                     "em pé {:.1f}% | conjunto {:.1f}% | mista {}/{} | sem "
                     "letras respondidas {}/{}",
                     key, m.total, 100 * m.rate(m.answered),
                     100 * m.rate(m.hit), 100 * m.balanced(), m.macro_f1(),
                     100 * m.rate(m.upright), 100 * m.rate(m.joint), o[1], o[0],
                     o[3], o[2]);
        for (const auto &[script, s] : m.scripts) {
            if (s.truth == 0) {
                continue;
            }
            std::string wrong;
            for (const auto &[pair, n] : m.confusion) {
                if (pair.first == script && pair.second != script) {
                    wrong += std::format(" {}:{}", pair.second, n);
                }
            }
            std::println("  {:<9} {:>3}/{:<3} R {:.2f} P {:.2f} F1 {:.2f} |{}",
                         script, s.hit, s.truth, s.recall(), s.precision(),
                         s.f1(), wrong);
        }
    }
    return 0;
}

// Todas as páginas com raster e transcrição histórica. A escrita vem das letras
// da transcrição, então é referência automática, sem conferência visual.
int pages(const fs::path &out) {
    std::vector<J> rows;
    for (const auto &volume : fs::directory_iterator("teste")) {
        const std::string name = volume.path().filename().string();
        if (!volume.is_directory() || !name.starts_with("PO") ||
            !fs::exists(volume.path() / "images")) {
            continue;
        }
        for (const auto &file :
             fs::directory_iterator(volume.path() / "images")) {
            const std::string stem = file.path().stem().string();
            if (file.path().extension() == ".png" && stem.contains('-')) {
                rows.push_back(
                    {{"image", fs::absolute(file.path()).string()},
                     {"volume", name},
                     {"page", std::stoi(stem.substr(stem.rfind('-') + 1))}});
            }
        }
    }
    std::ranges::sort(
        rows, {}, [](const J &r) { return r.at("image").get<std::string>(); });
    struct Scan {
        std::vector<J> &rows;
        int start() { return 0; }
        void operator()(int, std::size_t i) {
            J &r = rows[i];
            const std::string bytes =
                osd::read_bytes(r["image"].get<std::string>());
            // Cabeçalho IHDR: largura e altura em big-endian a partir do
            // byte 16.
            auto number = [&](std::size_t at) {
                int value = 0;
                for (std::size_t k = 0; k < 4; ++k) {
                    value = value << 8 |
                            static_cast<unsigned char>(bytes.at(at + k));
                }
                return value;
            };
            const auto letters = reference_letters(
                r["volume"].get<std::string>(), r["page"].get<int>());
            int total = 0;
            for (const auto &[script, n] : letters) {
                total += n;
            }
            const std::string script =
                total < 100 ? "" : dominant(letters, .85);
            r["id"] = fs::path(r["image"].get<std::string>()).stem().string();
            r["split"] = development.contains(r["volume"].get<std::string>())
                             ? "dev"
                             : "test";
            r["unit"] = "page";
            r["bbox"] = std::array{0, 0, number(16), number(20)};
            r["png_sha256"] = pdfocr::ocr::sha256_hex(bytes);
            // Escritas em ordem de letras, só as que somam 15% ou mais.
            std::vector<std::pair<int, std::string>> present;
            for (const auto &[name, n] : letters) {
                if (total >= 100 && n * 100 >= total * 15) {
                    present.push_back({-n, name});
                }
            }
            std::ranges::sort(present);
            r["scripts"] = J::array();
            for (const auto &[n, name] : present) {
                r["scripts"].push_back(name);
            }
            r["automatic_script"] = total < 100      ? "Unknown"
                                    : script.empty() ? "Mixed"
                                                     : script;
        }
    };
    reference_letters("", 0); // monta o índice antes das threads
    parallel(rows.size(), 20, Scan{rows});
    std::ofstream file(out);
    for (const auto &r : rows) {
        file << r.dump() << '\n';
    }
    std::println(std::cerr, "páginas {}", rows.size());
    return 0;
}

// Concordância com a transcrição histórica em páginas inteiras. A referência é
// automática: mede coerência, não acerto.
int agreement(const std::vector<std::string> &args) {
    std::map<std::string, J> rows;
    for (auto &row : read_manifest(args.at(0))) {
        rows.emplace(row.at("id").get<std::string>(), std::move(row));
    }
    using Group = std::tuple<std::string, std::string,
                             std::string>; // split, tipo de página, modelo
    struct Count {
        int pages = 0, answered = 0, main = 0, present = 0, upright = 0;
    };
    std::map<Group, Count> groups;
    std::map<std::tuple<std::string, std::string>, std::map<std::string, int>>
        answers;
    for (const auto &p : bench::read_predictions(args.at(2))) {
        const J &row = rows.at(p.id);
        const auto scripts = row.at("scripts").get<std::vector<std::string>>();
        const std::string kind = scripts.empty()       ? "sem-referencia"
                                 : scripts.size() == 1 ? "uma-escrita"
                                                       : "varias";
        auto &c = groups[{row.at("split").get<std::string>(), kind, p.model}];
        ++c.pages;
        c.answered += p.ok;
        c.main += p.ok && !scripts.empty() && p.script == scripts.front();
        c.present += p.ok && std::ranges::contains(scripts, p.script);
        c.upright += p.ok && p.orientation == 0;
        if (!scripts.empty()) {
            ++answers[{scripts.front(), p.model}][p.ok ? p.script : "FALHA"];
        }
    }
    std::ofstream out(args.at(1));
    auto emit = [&](const std::string &text) {
        out << text;
        std::print("{}", text);
    };
    emit("split\tkind\tmodel\tpages\tcoverage\tmain_script\tpresent_"
         "script\tupright\n");
    for (const auto &[key, c] : groups) {
        const double n = c.pages;
        emit(std::format("{}\t{}\t{}\t{}\t{:.4f}\t{:.4f}\t{:.4f}\t{:.4f}\n",
                         std::get<0>(key), std::get<1>(key), std::get<2>(key),
                         c.pages, c.answered / n, c.main / n, c.present / n,
                         c.upright / n));
    }
    std::ofstream detail(args.at(1) + ".answers");
    detail << "main_script\tmodel\tanswer\tpages\n";
    for (const auto &[key, list] : answers) {
        for (const auto &[answer, n] : list) {
            std::println(detail, "{}\t{}\t{}\t{}", std::get<0>(key),
                         std::get<1>(key), answer, n);
        }
    }
    return 0;
}

// Modelo de OCR previsto para cada escrita. Vazio pede o modelo multilíngue.
std::string ocr_model(const std::string &script) {
    static const std::map<std::string, std::string> models{
        {"Latin", "migne"},      {"Greek", "migne"},
        {"Syriac", "syr"},       {"Arabic", "ara"},
        {"Hebrew", "heb"},       {"Armenian", "hye-calfa-n"},
        {"Ethiopic", "Ethiopic"}};
    const auto it = models.find(script);
    return it == models.end() ? "" : it->second;
}

// Perfil que o lote de blocos gravou para a maioria das linhas da região.
std::string stored_model(const J &row, bool reclassified) {
    const fs::path root = ".work/ocr-blocos";
    const std::string volume = row.at("volume").get<std::string>();
    fs::path page =
        root / volume / fs::path(row.at("image").get<std::string>()).stem();
    if (reclassified && fs::is_directory(page / "reclassified")) {
        page /= "reclassified";
    }
    std::optional<fs::path> latest;
    for (const auto &run : fs::directory_iterator(page)) {
        const fs::path file = run.path() / "page.json";
        if (fs::exists(file) && (!latest || fs::last_write_time(*latest) <
                                                fs::last_write_time(file))) {
            latest = file;
        }
    }
    if (!latest) {
        return "";
    }
    const auto box = row.at("bbox").get<std::array<int, 4>>();
    static const std::set<std::string> latin{"fra", "eng", "lat",  "deu",
                                             "ita", "grc", "migne"};
    std::map<std::string, int> votes;
    for (const auto &block : read_json(*latest).at("blocks")) {
        for (const auto &line : block.at("lines")) {
            const auto b = line.at("bbox").get<std::array<int, 4>>();
            const int x = b[0] + b[2] / 2, y = b[1] + b[3] / 2;
            if (x < box[0] || x > box[0] + box[2] || y < box[1] ||
                y > box[1] + box[3]) {
                continue;
            }
            // Em "syr+migne" o primeiro modelo é o especializado.
            std::string name = line.at("profile").is_string()
                                   ? line.at("profile").get<std::string>()
                                   : "";
            name = name.substr(0, name.find('+'));
            votes[latin.contains(name) ? "migne" : name] += b[2];
        }
    }
    return votes.empty()
               ? ""
               : std::ranges::max_element(votes, {}, [](const auto &v) {
                     return v.second;
                 })->first;
}

// Simula a escolha do modelo de OCR a partir de respostas já gravadas. Nada é
// reconhecido de novo. O limiar de confiança vem só do desenvolvimento.
int select(const std::vector<std::string> &args) {
    const auto truth = read_truth(args.at(0), args.at(1));
    std::map<std::string, std::string> stored, revised;
    for (const auto &row : read_manifest(args[0])) {
        const std::string id = row.at("id").get<std::string>();
        stored[id] = stored_model(row, false);
        revised[id] = stored_model(row, true);
    }
    std::vector<bench::Prediction> runs;
    for (const auto &file : args | std::views::drop(3)) {
        std::ranges::copy_if(bench::read_predictions(file),
                             std::back_inserter(runs), [&](const auto &p) {
                                 return p.rotation == 0 &&
                                        truth.at(p.id).flag == "single";
                             });
    }
    struct Outcome {
        int right = 0, wrong = 0, fallback = 0;
        // Um modelo errado custa o que um acerto rende; o multilíngue é neutro.
        int net() const { return right - wrong; }
        void add(const std::string &expected, const std::string &chosen) {
            if (expected.empty()) {
                // Sem modelo dedicado, só é erro mandar para o modelo de outra
                // escrita.
                ++(chosen.empty() || chosen == "migne" || chosen == "kat"
                       ? right
                       : wrong);
            } else if (chosen.empty()) {
                ++fallback;
            } else {
                ++(chosen == expected ? right : wrong);
            }
        }
    };
    using Case = std::tuple<std::string, int>; // modelo, mínimo
    std::map<Case, std::vector<const bench::Prediction *>> cases;
    for (const auto &p : runs) {
        cases[{p.model, p.min_chars}].push_back(&p);
    }
    std::ofstream out(args[2]);
    out << "split\tscripts\trouter\tmin_"
           "chars\tthreshold\tregions\tright\twrong\tfallback\tright_"
           "rate\twrong_rate\n";
    auto line = [&](const std::string &split, bool dedicated,
                    const std::string &name, int minimum, double threshold,
                    const Outcome &o) {
        const double n = o.right + o.wrong + o.fallback;
        const auto text = std::format(
            "{}\t{}\t{}\t{}\t{:.2f}\t{:.0f}\t{}\t{}\t{}\t{:.4f}\t{:.4f}\n",
            split, dedicated ? "com-modelo" : "sem-modelo", name, minimum,
            threshold, n, o.right, o.wrong, o.fallback, o.right / n,
            o.wrong / n);
        out << text;
        std::print("{}", text);
    };
    std::map<std::pair<std::string, bool>, Outcome> batch, again;
    std::set<std::string> seen;
    for (const auto &p : runs) {
        if (seen.insert(p.id).second) {
            const auto &t = truth.at(p.id);
            const std::string expected = ocr_model(t.script);
            batch[{t.split, !expected.empty()}].add(expected, stored[p.id]);
            again[{t.split, !expected.empty()}].add(expected, revised[p.id]);
        }
    }
    for (const auto &[group, o] : batch) {
        line(group.first, group.second, "lote-gravado", 0, 0, o);
    }
    for (const auto &[group, o] : again) {
        line(group.first, group.second, "lote-reclassificado", 0, 0, o);
    }
    for (const auto &[key, list] : cases) {
        auto evaluate = [&](const std::string &split, bool dedicated,
                            double threshold) {
            Outcome o;
            for (const auto *p : list) {
                const auto &t = truth.at(p->id);
                if (t.split == split &&
                    ocr_model(t.script).empty() != dedicated) {
                    o.add(ocr_model(t.script),
                          p->ok && p->script_confidence >= threshold
                              ? ocr_model(p->script)
                              : "");
                }
            }
            return o;
        };
        double best = 0;
        for (double threshold = 0; threshold <= 10; threshold += .5) {
            if (evaluate("dev", true, threshold).net() >
                evaluate("dev", true, best).net()) {
                best = threshold;
            }
        }
        for (const std::string split : {"dev", "test"}) {
            for (const bool dedicated : {true, false}) {
                line(split, dedicated, std::get<0>(key), std::get<1>(key), 0,
                     evaluate(split, dedicated, 0));
                if (best > 0) {
                    line(split, dedicated, std::get<0>(key), std::get<1>(key),
                         best, evaluate(split, dedicated, best));
                }
            }
        }
    }
    return 0;
}

std::string first_line(const fs::path &path, std::string_view prefix) {
    std::ifstream in(path);
    for (std::string line; std::getline(in, line);) {
        if (line.starts_with(prefix)) {
            return line.substr(line.find(':') + 2);
        }
    }
    return "";
}

// REPORT.md e performance.tsv não são gerados aqui.
int report(const std::vector<std::string> &args) {
    pdfocr::ocr::osd_report::Options o{.out = args.at(0),
                                       .crops = args.at(3),
                                       .base = args.at(4),
                                       .candidate = args.at(5),
                                       .min_chars = std::stoi(args.at(6))};
    o.manifest = read_manifest(args[1]);
    o.truth = read_truth(args[1], args[2]);
    std::map<std::string, std::string> models;
    J files = J::array();
    for (const auto &file : args | std::views::drop(7)) {
        std::ranges::move(bench::read_predictions(file),
                          std::back_inserter(o.predictions));
        for (const auto &f : bench::read_tsv(file + ".models", 4)) {
            const std::string row =
                f[0] + "\t" + f[1] + "\t" + f[2] + "\t" + f[3] + "\n";
            if (!models.emplace(f[0], row).second && models[f[0]] != row) {
                throw std::runtime_error(
                    "O mesmo nome cobre modelos diferentes: " + f[0]);
            }
        }
        files.push_back(
            {{"file", fs::absolute(file).string()},
             {"sha256", pdfocr::ocr::sha256_hex(osd::read_bytes(file))}});
    }
    o.environment = {
        {"engine", osd::engine_version()},
        {"cpu", first_line("/proc/cpuinfo", "model name")},
        {"threads", int(std::thread::hardware_concurrency())},
        {"manifest_sha256", pdfocr::ocr::sha256_hex(osd::read_bytes(args[1]))},
        {"annotations_sha256",
         pdfocr::ocr::sha256_hex(osd::read_bytes(args[2]))},
        {"runs", files}};
    pdfocr::ocr::osd_report::write(o);
    fs::copy_file(args[2], o.out / "annotations.tsv",
                  fs::copy_options::overwrite_existing);
    std::ofstream list(o.out / "models.tsv");
    list << "model\tsha256\tbytes\ttessdata\n";
    for (const auto &[name, row] : models) {
        list << row;
    }
    std::println(std::cerr, "relatório: {}", (o.out / "report.html").string());
    return 0;
}

int main(int argc, char **argv) try {
    const std::vector<std::string> args(argv + 1, argv + argc);
    if (args.size() == 2 && args[0] == "manifest") {
        return manifest(args[1]);
    }
    if (args.size() == 2 && args[0] == "pages") {
        return pages(args[1]);
    }
    if (args.size() == 3 && args[0] == "crops") {
        return crops(args[1], args[2]);
    }
    if (!args.empty() && args[0] == "run") {
        return run({args.begin() + 1, args.end()});
    }
    if (args.size() >= 9 && args[0] == "report") {
        return report({args.begin() + 1, args.end()});
    }
    if (args.size() == 4 && args[0] == "agreement") {
        return agreement({args.begin() + 1, args.end()});
    }
    if (args.size() >= 5 && args[0] == "select") {
        return select({args.begin() + 1, args.end()});
    }
    if (args.size() >= 4 && args[0] == "score") {
        return score({args.begin() + 1, args.end()});
    }
    std::println(std::cerr,
                 "uso: benchmark-osd.cpp "
                 "manifest|crops|pages|run|agreement|select|score|report ...");
    return 2;
} catch (const std::exception &e) {
    std::println(std::cerr, "Erro: {}", e.what());
    return 1;
}
