#!/usr/bin/env -S cxx_execute
// Métricas do benchmark OSD em casos calculados à mão.
import std;
import pdfocr.ocr.osd_benchmark;

namespace bench = pdfocr::ocr::osd_benchmark;

void require(bool condition, std::string_view message) {
    if (!condition) {
        throw std::runtime_error(std::string(message));
    }
}

bool near(double a, double b) { return std::abs(a - b) < 1e-9; }

bench::Truth truth(std::string script, std::string volume = "PO001") {
    return {.script = std::move(script),
            .flag = "single",
            .volume = std::move(volume)};
}

bench::Prediction answer(std::string script, int orientation = 0,
                         int rotation = 0) {
    return {.rotation = rotation,
            .ok = true,
            .script = std::move(script),
            .orientation = orientation};
}

void metrics() {
    bench::Metrics m;
    bench::add(m, truth("Latin"), answer("Latin"));
    bench::add(m, truth("Latin"), answer("Greek"));
    bench::add(m, truth("Latin"), {}); // falha conta como erro
    bench::add(m, truth("Greek"),
               answer("Greek", 180)); // escrita certa, girada
    bench::add(m, truth("Syriac"),
               answer("Arabic", 90, 90)); // girada e detectada
    require(m.total == 5 && m.answered == 4 && m.hit == 2, "contagem");
    require(m.upright == 3 && m.joint == 1 && m.turned == 1, "orientação");
    require(near(m.scripts.at("Latin").recall(), 1. / 3) &&
                near(m.scripts.at("Latin").precision(), 1),
            "latim");
    require(near(m.scripts.at("Greek").f1(), 2. / 3), "F1 grego");
    // Arabic só aparece como resposta e não entra nas médias.
    require(near(m.balanced(), (1. / 3 + 1 + 0) / 3), "acerto balanceado");
    require(near(m.macro_f1(), (.5 + 2. / 3 + 0) / 3), "macro-F1");
    require(m.confusion.at({"Latin", "FALHA"}) == 1 &&
                m.confusion.at({"Syriac", "Arabic"}) == 1,
            "confusão");
}

void intervals() {
    std::vector<bench::Paired> pairs;
    for (int v = 0; v < 6; ++v) {
        for (int k = 0; k < 20; ++k) {
            const std::string volume = std::format("PO{:03}", v);
            pairs.push_back({volume, truth("Latin", volume), answer("Greek"),
                             answer(k % 2 ? "Latin" : "Greek")});
        }
    }
    auto gain = [](const bench::Metrics &a, const bench::Metrics &b) {
        return b.rate(b.hit) - a.rate(a.hit);
    };
    // Todos os volumes têm o mesmo ganho, logo a reamostragem por volume não
    // varia.
    const auto same = bench::bootstrap(pairs, gain, 200);
    require(near(same.low, .5) && near(same.high, .5),
            "ganho constante entre volumes");
    // O ganho concentrado em um volume precisa abrir o intervalo até zero.
    for (auto &p : pairs) {
        p.second.script = p.volume == "PO000" ? "Latin" : "Greek";
    }
    const auto wide = bench::bootstrap(pairs, gain, 1000);
    require(near(wide.low, 0) && wide.high >= .3, "ganho de um só volume");
    const auto again = bench::bootstrap(pairs, gain, 1000);
    require(near(again.high, wide.high), "bootstrap reproduzível");
    require(near(bench::bootstrap({}, gain).high, 0), "sem pares");
}

void parsing() {
    require(bench::split("a\t\tb", '\t') ==
                std::vector<std::string>{"a", "", "b"},
            "campo vazio preservado");
    require(near(bench::percentile({3, 1, 2, 4}, .5), 3) &&
                near(bench::percentile({}, .5), 0),
            "percentil");
    const auto file = std::filesystem::temp_directory_path() /
                      std::format("osd-{}.tsv", std::random_device{}());
    std::ofstream(file) << "a\tb\n1\t2\n1\n";
    bool refused = false;
    try {
        bench::read_tsv(file, 2);
    } catch (const std::runtime_error &) {
        refused = true;
    }
    std::filesystem::remove(file);
    require(refused, "linha truncada recusada");
}

int main() try {
    metrics();
    intervals();
    parsing();
    std::println("ok");
} catch (const std::exception &e) {
    std::println(std::cerr, "Falhou: {}", e.what());
    return 1;
}
