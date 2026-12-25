export module pdfocr.ocr.dewarp;

import std;
import leptonica;

namespace pdfocr::ocr::dewarp {
namespace fs = std::filesystem;
using namespace std::literals;

export struct Settings {
    fs::path input, out;
    int slices = 10, threshold = 140;
    bool adaptive = false;
};

namespace {
template <auto destroy> struct Release {
    template <class T> void operator()(T *p) const noexcept { destroy(&p); }
};
using Image = std::unique_ptr<PIX, Release<pixDestroy>>;
using Angles = std::unique_ptr<NUMA, Release<numaDestroy>>;
using Model = std::unique_ptr<L_DEWARPA, Release<dewarpaDestroy>>;

struct Profile {
    std::string name;
    std::vector<float> degrees;
};

// O NUMA contém um ajuste linear em y, não amostras independentes de curvatura.
Profile measure(PIX *page, const Settings &s, std::string name) {
    Profile profile{std::move(name), {}};
    Image gray{pixConvertTo8(page, 0)};
    if (!gray) {
        throw std::runtime_error("Falha na conversão para cinza");
    }
    Image binary{pixGetDepth(page) == 1 ? pixClone(page)
                 : s.adaptive           ? pixAdaptThresholdToBinary(gray.get(), nullptr, 1.0f)
                                        : pixThresholdToBinary(gray.get(), s.threshold)};
    if (!binary) {
        throw std::runtime_error("Falha na binarização");
    }
    float a{}, b{};
    Angles angles{pixGetLocalSkewAngles(binary.get(), s.slices, 0, 0, 0, 0, 0, &a, &b, 0)};
    std::cout << profile.name;
    if (!angles || numaGetCount(angles.get()) != pixGetHeight(page)) {
        std::cout << " | inclinação local indisponível\n";
        return profile;
    }
    for (int y = 0; y < numaGetCount(angles.get()); ++y) {
        float v{};
        if (numaGetFValue(angles.get(), y, &v)) {
            throw std::runtime_error("NUMA inválido");
        }
        profile.degrees.push_back(v);
    }
    const auto &d = profile.degrees;
    std::cout << " | graus (topo, centro, base): " << d.front() << ", " << d[d.size() / 2]
              << ", " << d.back() << " | variação: " << d.back() - d.front() << "°\n";
    return profile;
}

void save(PIX *page, const fs::path &path) {
    if (pixWrite(path.c_str(), page, IFF_PNG)) {
        throw std::runtime_error("Falha ao salvar " + path.string());
    }
}

Image correct(PIX *original, const Settings &s, bool both) {
    PIX *raw = nullptr;
    L_DEWARPA *model = nullptr;
    // Mantém a verificação de colunas. Cada variante parte da imagem original.
    int rc = dewarpSinglePage(original, s.threshold, s.adaptive, both, 1, &raw, &model, 0);
    Image output{raw};
    Model owner{model};
    const auto *d = model ? dewarpaGetDewarp(model, 0) : nullptr;
    if (rc || !output || !d || !d->vsuccess || !d->vvalid) {
        std::cerr << "Sem modelo vertical válido. Variante ignorada.\n";
        return {};
    }
    int same = 0;
    if (pixEqual(original, output.get(), &same)) {
        throw std::runtime_error("Falha ao comparar os pixels");
    }
    std::cout << "Linhas longas: " << d->nlines << " | vertical válido: sim"
              << " | horizontal válido: " << (d->hvalid ? "sim" : "não")
              << " | omitir horizontal: " << ((!both || d->skip_horiz) ? "sim" : "não")
              << '\n';
    if (same) {
        std::cerr << "Saída idêntica ao original. Nenhuma correção salva.\n";
        return {};
    }
    if (both && (!d->hsuccess || !d->hvalid || d->skip_horiz)) {
        std::cerr << "Sem ajuste horizontal utilizável. Mantendo só a vertical.\n";
        return {};
    }
    return output;
}

void report(const Settings &s, const std::vector<Profile> &data, int height) {
    std::ofstream csv(s.out / "skew.csv");
    csv.exceptions(std::ios::badbit | std::ios::failbit);
    csv << "y_px" << std::setprecision(9);
    for (const auto &p : data) {
        csv << ',' << p.name << "_deg";
    }
    csv << '\n';
    for (int y = 0; y < height; ++y) {
        csv << y;
        for (const auto &p : data) {
            csv << ',';
            if (std::size_t(y) < p.degrees.size()) {
                csv << p.degrees[y];
            }
        }
        csv << '\n';
    }
    csv.close();
}

void viewer(const Settings &s, const std::vector<Profile> &data) {
    std::ofstream html(s.out / "comparar.html");
    html.exceptions(std::ios::failbit | std::ios::badbit);
    html << R"HTML(<!doctype html>
<html lang="pt-BR"><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Comparação de página · Leptonica</title>
<style>
*{box-sizing:border-box}body{margin:0;font:15px system-ui;background:#202629;color:#f7f4ec}
header{position:sticky;top:0;z-index:2;padding:12px 3vw;background:#101719;display:flex;gap:12px;align-items:center;flex-wrap:wrap}
b{margin-right:auto}select,button{font:inherit;background:#304045;color:white;border:1px solid #667b7e;border-radius:5px;padding:5px}
nav{display:flex;align-items:center;gap:15px;width:100%}input{flex:1;min-width:55px;accent-color:#efac63}
main{overflow:auto;height:75vh;position:relative}figure{position:relative;margin:auto;width:min(100%,960px);touch-action:pan-y}
img{display:block;width:100%;user-select:none}#after,#line{position:absolute;top:0;left:0}#line{width:2px;background:#dc6231;height:100%;pointer-events:none}
footer{color:#c4d2d0;text-align:center;padding:12px}
</style>
<header><b>Leptonica · Comparação da página</b>
<select id="variant" aria-label="Correção">)HTML";
    for (std::size_t i = 1; i < data.size(); ++i) {
        html << "<option value=\"" << data[i].name << ".png\">"
             << (data[i].name == "vertical" ? "Vertical" : "Vertical + horizontal")
             << "</option>";
    }
    html << R"HTML(</select>
<select id="zoom" aria-label="Zoom"><option value="0">Ajustar largura</option>
<option value="1">100%</option><option value="2">200%</option></select>
<button id="toggle">Alternar imagens</button>
<nav>Original<input type="range" id="slider" aria-label="Divisão da imagem" value="50">Correção</nav></header>
<main><figure id="page"><img id="before" src="original.png" draggable="false" alt="Original">
<img id="after" draggable="false" alt="Correção"><div id="line"></div></figure></main>
<footer>Arraste a divisão ou use as setas no controle. Alterne as imagens para conferir a mesma palavra.</footer>
<script>
const el=id=>document.getElementById(id),v=el('variant'),z=el('zoom'),p=el('page'),r=el('slider');
function split(n){ r.value=n; el('after').style.clipPath='inset(0 0 0 '+r.value+'%)';
 el('line').style.left=r.value+'%';el('line').hidden=+r.value===0||+r.value===100 }
function scale(){ p.style.width=+z.value?el('before').naturalWidth*z.value+'px':'min(100%,960px)' }
function slide(e){ const box=p.getBoundingClientRect();split((e.clientX-box.left)*100/box.width) }
p.onpointerdown=e=>{p.setPointerCapture(e.pointerId);slide(e)};
p.onpointermove=e=>{if(p.hasPointerCapture(e.pointerId))slide(e)};
v.onchange=()=>el('after').src=v.value;v.onchange();
z.onchange=scale;el('before').onload=scale;r.oninput=()=>split(r.value);split(50);
el('toggle').onclick=()=>split(+r.value===100?0:100);
</script></html>)HTML";
    html.close();
}

} // namespace

export int run(const Settings &s) {
    Image original{pixRead(s.input.c_str())};
    if (!original) {
        throw std::runtime_error("Não foi possível ler a imagem");
    }
    if (!fs::create_directories(s.out)) {
        throw std::runtime_error(
            "Pasta já existe. Escolha outra para preservar os resultados.");
    }
    std::cout << std::fixed << std::setprecision(6) << pixGetWidth(original.get()) << " x "
              << pixGetHeight(original.get()) << " | faixas: " << s.slices
              << " | limiar: " << (s.adaptive ? "adaptativo" : std::to_string(s.threshold))
              << " | saída: " << s.out << '\n';
    save(original.get(), s.out / "original.png");
    std::vector<Profile> profiles;
    profiles.push_back(measure(original.get(), s, "original"));
    for (bool both : {false, true}) {
        const std::string name = both ? "vertical-horizontal" : "vertical";
        std::cout << "Modelo: " << name << '\n';
        auto page = correct(original.get(), s, both);
        if (!page) {
            continue;
        }
        save(page.get(), s.out / (name + ".png"));
        profiles.push_back(measure(page.get(), s, name));
    }
    report(s, profiles, pixGetHeight(original.get()));
    if (profiles.size() > 1) {
        viewer(s, profiles);
    }
    return profiles.size() == 1 ? 2 : 0;
}

} // namespace pdfocr::ocr::dewarp
