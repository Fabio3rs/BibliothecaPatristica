#!/usr/bin/env -S cxx_execute --package=openssl --package=opencv4 --optimization=2
// Recorta letras reais para treinar o OSD. Uso: ocr-letters.cpp SAIDA
// [PROCESSOS]
//
// Fontes, todas só para leitura: linhas do ocr.db, linhas já classificadas em
// .work/ocr-blocos e, onde não há blocos (PG e PL), páginas inteiras. A escrita
// vem das letras do texto, nunca de detected_lang. Da PO, só os volumes de
// desenvolvimento do benchmark de OSD, e nunca as páginas usadas nele. O lote
// não classifica eslavônico: esses blocos são achados pelo OSD de OSD_MODEL
// (padrão:
// ../tesstrain/osd/build/final/model), se a transcrição confirmar a página.
#include <opencv2/imgcodecs.hpp>
#include <opencv2/imgproc.hpp>
#include <stdlib.h>
#include <unistd.h>
import std;
import icu_uc;
import openai;
import sqlite3;
import pdfocr.ocr.letters;
import pdfocr.ocr.osd;

namespace fs = std::filesystem;
namespace lt = pdfocr::ocr::letters;
namespace osd = pdfocr::ocr::osd;

const std::set<std::string> development{"PO002", "PO009", "PO012",
                                        "PO015", "PO023", "PO025"};
const std::map<std::string, std::string> profiles{
    {"Latin", "migne"},       {"Greek", "migne"}, {"Syriac", "syr"},
    {"Arabic", "ara"},        {"Hebrew", "heb"},  {"Armenian", "hye-calfa-n"},
    {"Ethiopic", "Ethiopic"}, {"Coptic", "cop"},  {"Cyrillic", "Cyrillic"},
    {"Georgian", "kat"}};
constexpr int per_volume_po = 200, per_volume = 15, per_group = 900;
constexpr int pages_per_volume = 15, block_pages_per_volume = 60,
              min_page_letters = 150;
constexpr std::size_t per_label = 160;

struct Source {
    std::string script, volume, group, id, text;
    std::string png; // linha do banco
    fs::path image;  // ou página
    std::int64_t row = 0;
    std::uint64_t order = 0;
    fs::path blocks;             // page.json usado
    std::vector<cv::Rect> lines; // linhas classificadas na página
};

const std::set<std::string> &benchmark_pages() {
    static const std::set<std::string> pages = [] {
        std::ifstream in(".work/benchmark-osd/manifest.jsonl");
        std::set<std::string> found;
        for (std::string row; std::getline(in, row);) {
            const auto region = openai::Json::parse(row);
            found.insert(std::format("{}-{:03}",
                                     region.at("volume").get<std::string>(),
                                     region.at("page").get<int>()));
        }
        if (found.empty()) {
            throw std::runtime_error("Manifesto do benchmark de OSD ausente");
        }
        return found;
    }();
    return pages;
}

std::uint64_t order_key(std::string_view text) {
    std::uint64_t value = 0xcbf29ce484222325ULL;
    for (const unsigned char c : text) {
        value = (value ^ c) * 0x100000001b3ULL;
    }
    value = (value ^ (value >> 30)) * 0xbf58476d1ce4e5b9ULL;
    value = (value ^ (value >> 27)) * 0x94d049bb133111ebULL;
    return value ^ (value >> 31);
}

// Georgiano só existe no PO019, volume de teste. Com autorização, suas páginas
// fora do benchmark cedem letras georgianas, em duas metades por sorteio.
const std::string georgian_volume = "PO019";

// Volumes de teste da PO ficam fora. PG e PL são juntados por coleção.
std::string group_of(const std::string &volume) {
    if (volume.starts_with("PO")) {
        return development.contains(volume) ? "Real" + volume : "";
    }
    return volume.starts_with("PG")   ? "RealPG"
           : volume.starts_with("PL") ? "RealPL"
                                      : "";
}

std::string column(auto &q, int i) {
    const auto *text = sqlite3_column_text(q, i);
    return text ? reinterpret_cast<const char *>(text) : "";
}

std::vector<Source> limited(std::vector<Source> all) {
    std::ranges::sort(all, {},
                      [](const Source &s) { return std::tie(s.order, s.id); });
    std::map<std::string, int> volume, group;
    std::vector<Source> out;
    for (auto &s : all) {
        const bool po = s.volume.starts_with("PO");
        const int limit =
            s.row ? (po ? per_volume_po : per_volume)
                  : (po ? block_pages_per_volume : pages_per_volume);
        if (volume[s.script + s.volume] < limit &&
            group[s.script + s.group] < per_group) {
            ++volume[s.script + s.volume];
            ++group[s.script + s.group];
            out.push_back(std::move(s));
        }
    }
    return out;
}

std::vector<Source> database_lines(const std::string &path) {
    const auto db = sqlite3_open_v2(path, SQLITE_OPEN_READONLY);
    auto q = sqlite3_prepare_v2(
        db, "SELECT id, volume, qwen_text, page_id FROM lines "
            "WHERE qwen_text <> ''");
    std::vector<Source> all;
    while (sqlite3_step(q) == SQLITE_ROW) {
        Source s;
        s.volume = column(q, 1);
        s.group = group_of(s.volume);
        if (s.group.empty() || benchmark_pages().contains(column(q, 3))) {
            continue;
        }
        s.text = column(q, 2);
        int total = 0;
        std::pair<int, UScriptCode> top{};
        for (const auto &[code, n] : lt::script_counts(s.text)) {
            total += n;
            top = std::max(top, {n, code});
        }
        if (total < 12 || top.first * 10 < total * 8) {
            continue;
        }
        s.script = uscript_getName(top.second);
        if (!profiles.contains(s.script)) {
            continue;
        }
        s.row = sqlite3_column_int64(q, 0);
        s.id = std::format("line:{}", s.row);
        s.order = order_key(s.id);
        all.push_back(std::move(s));
    }
    all = limited(std::move(all));
    auto image =
        sqlite3_prepare_v2(db, "SELECT line_image FROM lines WHERE id=?1");
    for (auto &s : all) {
        sqlite3_reset(image);
        sqlite3_bind_int64(image, 1, s.row);
        if (sqlite3_step(image) == SQLITE_ROW) {
            const auto *data =
                static_cast<const char *>(sqlite3_column_blob(image, 0));
            s.png.assign(data, data + sqlite3_column_bytes(image, 0));
        }
    }
    return all;
}

void slavonic_lines(Source &s, const openai::Json &page) {
    static const std::string model = std::getenv("OSD_MODEL")
                                         ? std::getenv("OSD_MODEL")
                                         : "../tesstrain/osd/build/final/model";
    static osd::Engine engine(model, 10);
    const auto image = osd::decode(osd::read_bytes(s.image));
    for (const auto &block : page.at("blocks")) {
        const auto b = block.at("bbox").get<std::array<int, 4>>();
        if (b[2] < 200 || b[3] < 30) {
            continue;
        }
        const auto crop = osd::crop(image.get(), b[0], b[1], b[2], b[3]);
        const auto found = engine.detect(crop.get());
        if (!found.ok || found.script != "Cyrillic") {
            continue;
        }
        for (const auto &line : block.at("lines")) {
            const auto l = line.at("bbox").get<std::array<int, 4>>();
            s.lines.emplace_back(l[0], l[1], l[2], l[3]);
        }
    }
}

// Linhas que o lote já leu com o modelo desta escrita e cujo texto a confirma.
void classified_lines(Source &s) {
    const fs::path root = fs::path(".work/ocr-blocos") / s.volume / s.id;
    if (!fs::is_directory(root)) {
        return;
    }
    // A versão reclassificada fica um nível abaixo e é gravada depois da base.
    std::vector<std::pair<std::int64_t, fs::path>> versions;
    for (const auto &parent : {root, root / "reclassified"}) {
        if (!fs::is_directory(parent)) {
            continue;
        }
        for (const auto &run : fs::directory_iterator(parent)) {
            const fs::path file = run.path() / "page.json";
            if (fs::exists(file)) {
                versions.emplace_back(
                    fs::last_write_time(file).time_since_epoch().count(), file);
            }
        }
    }
    if (versions.empty()) {
        return;
    }
    s.blocks = std::ranges::max(versions).second;
    std::ifstream in(s.blocks);
    const auto page = openai::Json::parse(in);
    const auto code = lt::script_code(s.script);
    if (s.script == "Cyrillic") {
        slavonic_lines(s, page);
        return;
    }
    for (const auto &block : page.at("blocks")) {
        for (const auto &line : block.at("lines")) {
            if (!line.at("profile").is_string()) {
                continue;
            }
            const std::string profile = line.at("profile").get<std::string>();
            if (profile.substr(0, profile.find('+')) != profiles.at(s.script)) {
                continue;
            }
            int total = 0, own = 0;
            for (const auto &[script, n] :
                 lt::script_counts(line.at("text").get<std::string>())) {
                total += n;
                own += script == code ? n : 0;
            }
            if (own >= 6 && own * 10 >= total * 7) {
                const auto b = line.at("bbox").get<std::array<int, 4>>();
                s.lines.emplace_back(b[0], b[1], b[2], b[3]);
            }
        }
    }
}

std::vector<Source> transcribed_pages(const fs::path &root, int jobs) {
    std::vector<fs::path> files;
    for (const auto &volume : fs::directory_iterator(root)) {
        const fs::path text = volume.path() / "text";
        const std::string name = volume.path().filename().string();
        if ((!group_of(name).empty() || name == georgian_volume) &&
            fs::is_directory(text)) {
            for (const auto &file : fs::directory_iterator(text)) {
                files.push_back(file.path());
            }
        }
    }
    std::ranges::sort(files);
    std::vector<Source> all;
    std::mutex lock;
    std::atomic<std::size_t> next = 0;
    {
        benchmark_pages(); // lido antes das threads
        std::vector<std::jthread> pool;
        for (int t = 0; t < jobs; ++t) {
            pool.emplace_back([&] {
                for (std::size_t i; (i = next++) < files.size();) {
                    std::ifstream in(files[i], std::ios::binary);
                    std::string text(std::istreambuf_iterator<char>(in), {});
                    for (const auto &[code, n] : lt::script_counts(text)) {
                        const std::string script = uscript_getName(code);
                        // Latim e grego já sobram no banco.
                        if (n < min_page_letters || script == "Latin" ||
                            script == "Greek" || !profiles.contains(script)) {
                            continue;
                        }
                        // Fora da PO é o aviso do Google Books em russo.
                        if (script == "Cyrillic" &&
                            !files[i].string().contains("/PO")) {
                            continue;
                        }
                        Source s;
                        s.script = script;
                        s.volume = files[i]
                                       .parent_path()
                                       .parent_path()
                                       .filename()
                                       .string();
                        s.group = group_of(s.volume);
                        if (s.volume == georgian_volume &&
                            script != "Georgian") {
                            continue;
                        }
                        s.text = text;
                        const std::string stem = files[i].stem().string();
                        s.id = s.volume + stem.substr(stem.rfind('-'));
                        if (benchmark_pages().contains(s.id)) {
                            continue;
                        }
                        s.order = order_key(s.id);
                        if (s.volume == georgian_volume) {
                            s.group =
                                s.order >> 32 & 1 ? "RealPO019a" : "RealPO019b";
                        }
                        const std::scoped_lock guard(lock);
                        all.push_back(std::move(s));
                    }
                }
            });
        }
    }
    all = limited(std::move(all));
    for (auto &s : all) {
        const std::string tail = s.id.substr(s.id.rfind('-')) + ".png";
        std::vector<fs::path> found;
        for (const auto &file :
             fs::directory_iterator(root / s.volume / "images")) {
            if (file.path().filename().string().ends_with(tail)) {
                found.push_back(file.path());
            }
        }
        if (found.size() == 1) {
            s.image = found[0];
        }
    }
    for (auto &s : all) {
        if (s.volume.starts_with("PO")) {
            classified_lines(s);
        }
    }
    std::erase_if(all, [](const Source &s) {
        return s.image.empty() ||
               (s.volume.starts_with("PO") && s.lines.empty());
    });
    return all;
}

struct Result {
    std::vector<lt::Sample> samples;
    int lines = 0, checked = 0, reader = 0, letters = 0, matched = 0;
};

// Junta as letras em páginas binárias no formato do sintetizador.
void write_pack(const fs::path &base, const std::vector<lt::Sample> &samples) {
    constexpr int width = 2400, gap = 14, margin = 30;
    int x = margin, y = margin, tallest = 0;
    std::vector<cv::Point> at;
    for (const auto &s : samples) {
        if (x + s.ink.cols + margin > width) {
            x = margin;
            y += std::exchange(tallest, 0) + gap;
        }
        at.emplace_back(x, y);
        x += s.ink.cols + gap;
        tallest = std::max(tallest, s.ink.rows);
    }
    cv::Mat1b page(y + tallest + margin, width, uchar(255));
    std::ofstream table(base.string() + ".tsv");
    for (std::size_t i = 0; i < samples.size(); ++i) {
        const cv::Rect box(at[i], samples[i].ink.size());
        page(box).setTo(0, samples[i].ink);
        std::println(table, "{}\t{}\t{}\t{}\t{}", box.x, box.y, box.width,
                     box.height, samples[i].label);
    }
    cv::imwrite(base.string() + ".png", page, {cv::IMWRITE_PNG_BILEVEL, 1});
}

int run(const fs::path &out, int jobs) {
    std::vector<Source> sources = database_lines("ocr.db");
    const std::size_t lines = sources.size();
    std::ranges::move(transcribed_pages("teste", jobs),
                      std::back_inserter(sources));
    std::println(std::cerr, "linhas {} | páginas {}", lines,
                 sources.size() - lines);
    std::vector<Result> results(sources.size());
    // As páginas são as tarefas longas e vêm primeiro.
    std::atomic<std::size_t> next = 0;
    std::exception_ptr failure;
    std::mutex lock;
    {
        std::vector<std::jthread> pool;
        for (int t = 0; t < jobs; ++t) {
            pool.emplace_back([&] {
                std::map<std::string, std::unique_ptr<lt::Reader>> readers;
                for (std::size_t k; (k = next++) < sources.size();) {
                    const std::size_t i = sources.size() - 1 - k;
                    try {
                        const Source &s = sources[i];
                        const cv::Mat1b gray =
                            s.row
                                ? cv::imdecode(std::vector<char>(s.png.begin(),
                                                                 s.png.end()),
                                               cv::IMREAD_GRAYSCALE)
                                : cv::imread(s.image.string(),
                                             cv::IMREAD_GRAYSCALE);
                        if (gray.empty()) {
                            continue;
                        }
                        auto &reader = readers[profiles.at(s.script)];
                        if (!reader) {
                            reader = std::make_unique<lt::Reader>(
                                profiles.at(s.script));
                        }
                        const auto code = lt::script_code(s.script);
                        std::vector<lt::Letter> reference;
                        for (auto &letter : lt::letters_of(s.text)) {
                            // A página traz também a tradução.
                            UErrorCode status = U_ZERO_ERROR;
                            if (s.row || uscript_getScript(UChar32(letter.base),
                                                           &status) == code) {
                                reference.push_back(std::move(letter));
                            }
                        }
                        const bool cursive =
                            s.script == "Arabic" || s.script == "Syriac";
                        Result &r = results[i];
                        std::vector<std::pair<cv::Mat1b, lt::Line>> work;
                        if (s.lines.empty()) {
                            for (auto &line : reader->read(gray, s.row != 0)) {
                                work.emplace_back(gray, std::move(line));
                            }
                        }
                        for (const auto &box : s.lines) {
                            const int pad = box.height / 3 + 4;
                            const cv::Rect area =
                                cv::Rect(box.x - pad, box.y - pad,
                                         box.width + 2 * pad,
                                         box.height + 2 * pad) &
                                cv::Rect(0, 0, gray.cols, gray.rows);
                            if (area.width < 30 || area.height < 15) {
                                continue;
                            }
                            const cv::Mat1b crop = gray(area).clone();
                            for (auto &line : reader->read(crop, true)) {
                                work.emplace_back(crop, std::move(line));
                            }
                        }
                        for (const auto &[image, line] : work) {
                            auto e = lt::extract(image, line, reference, code,
                                                 cursive, !s.lines.empty());
                            ++r.lines;
                            r.checked +=
                                e.evidence == lt::Evidence::transcription;
                            r.reader += e.evidence == lt::Evidence::reader;
                            r.letters += e.letters;
                            r.matched += e.matched;
                            std::ranges::move(e.samples,
                                              std::back_inserter(r.samples));
                        }
                    } catch (...) {
                        const std::scoped_lock guard(lock);
                        failure = std::current_exception();
                        next = sources.size();
                    }
                }
            });
        }
    }
    if (failure) {
        std::rethrow_exception(failure);
    }

    fs::create_directories(out / "pages");
    for (const auto &old : fs::directory_iterator(out / "pages")) {
        fs::remove(old.path());
    }
    struct Total {
        int sources = 0, lines = 0, checked = 0, reader = 0;
        std::size_t found = 0, kept = 0;
        std::map<std::string, std::vector<lt::Sample>> by_label;
    };
    std::map<std::pair<std::string, std::string>, Total> totals;
    std::ofstream used(out / "sources.tsv");
    std::println(
        used, "id\tscript\tvolume\tlines\tchecked\treader\tletters\tmatched\t"
              "samples\tblocks");
    for (std::size_t i = 0; i < sources.size(); ++i) {
        const Source &s = sources[i];
        Result &r = results[i];
        std::println(used, "{}\t{}\t{}\t{}\t{}\t{}\t{}\t{}\t{}\t{}", s.id,
                     s.script, s.volume, r.lines, r.checked, r.reader,
                     r.letters, r.matched, r.samples.size(), s.blocks.string());
        Total &t = totals[{s.script, s.group}];
        ++t.sources;
        t.lines += r.lines;
        t.checked += r.checked;
        t.reader += r.reader;
        t.found += r.samples.size();
        for (auto &sample : r.samples) {
            // As fontes já estão em ordem sorteada pela chave.
            auto &list = t.by_label[sample.label];
            if (list.size() < 2 * per_label) {
                list.push_back(std::move(sample));
            }
        }
    }
    std::ofstream summary(out / "summary.tsv");
    std::println(summary,
                 "script\tgroup\tsources\tlines\tchecked\treader\tfound\tkept"
                 "\tlabels");
    for (auto &[key, t] : totals) {
        std::vector<lt::Sample> pack;
        int shard = 0;
        auto flush = [&] {
            if (!pack.empty()) {
                write_pack(out / "pages" /
                               std::format("{}_{}.{:03}", key.first, key.second,
                                           shard++),
                           pack);
                pack.clear();
            }
        };
        lt::keep_consistent(t.by_label);
        // Poucos rótulos sem conferência indicam bloco mal classificado.
        if (t.by_label.size() < 10 && t.checked < t.reader) {
            t.by_label.clear();
        }
        for (auto &[label, list] : t.by_label) {
            if (list.size() > per_label) {
                list.resize(per_label);
            }
            t.kept += list.size();
            for (auto &sample : list) {
                pack.push_back(std::move(sample));
                if (pack.size() == 4000) {
                    flush();
                }
            }
        }
        flush();
        std::println(summary, "{}\t{}\t{}\t{}\t{}\t{}\t{}\t{}\t{}", key.first,
                     key.second, t.sources, t.lines, t.checked, t.reader,
                     t.found, t.kept, t.by_label.size());
    }
    return 0;
}

int main(int argc, char **argv) try {
    if (argc < 2 || argc > 3) {
        std::println(std::cerr, "uso: ocr-letters.cpp SAIDA [PROCESSOS]");
        return 2;
    }
    // O OpenMP do Tesseract lê o limite ao carregar. Sem ele as threads
    // disputam os mesmos núcleos.
    if (!getenv("OMP_THREAD_LIMIT")) {
        setenv("OMP_THREAD_LIMIT", "1", 1);
        execv("/proc/self/exe", argv);
        throw std::runtime_error("Não foi possível reiniciar o programa");
    }
    cv::setNumThreads(1);
    return run(argv[1], argc == 3 ? std::stoi(argv[2]) : 12);
} catch (const std::exception &e) {
    std::println(std::cerr, "Erro: {}", e.what());
    return 1;
}
