export module pdfocr.ocr.editorial_view;

import std;
import openai;
import openssl;
import pdfocr.ocr.png;
import pdfocr.ocr.cache_digest;

namespace pdfocr::ocr {
namespace {
std::string encode(std::string_view bytes) {
    if (bytes.size() > 1'000'000'000) {
        throw std::invalid_argument("Dados grandes demais para o relatório");
    }
    std::string result(4 * ((bytes.size() + 2) / 3) + 1, '\0');
    const int size = EVP_EncodeBlock(reinterpret_cast<unsigned char *>(result.data()),
                                    reinterpret_cast<const unsigned char *>(bytes.data()),
                                    static_cast<int>(bytes.size()));
    if (size < 0) {
        throw std::runtime_error("Erro ao codificar relatório");
    }
    result.resize(size);
    return result;
}
}

export std::string editorial_html(const openai::Json &plan) {
    const auto png = read_png(plan.at("image").get<std::string>());
    if (sha256_hex(png.bytes) != plan.at("png_sha256").get<std::string>()) {
        throw std::runtime_error("O PNG mudou após o reconhecimento");
    }
    return std::string(R"HTML(<!doctype html>
<html lang="pt-BR"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Revisão editorial · Bibliotheca Patristica</title><link rel="icon" href="data:,">
<style>
*{box-sizing:border-box}body{margin:0;color:#1c3641;background:#edf1ef;font:16px/1.45 system-ui}
main{display:grid;grid-template-columns:350px minmax(0,1fr);max-width:1410px;margin:auto}
aside{padding:26px;position:sticky;top:0;max-height:100vh;overflow:auto;background:#fff}
h1{font:normal 32px Georgia;margin:6px 0}small{font-size:11px;letter-spacing:2px;font-weight:bold}
p{font-size:14px}label{display:block;padding:6px 0}input{accent-color:#14635e}
select,button{border:1px solid #b2c3c3;padding:10px;border-radius:5px;background:white;color:inherit;font:inherit}
select{width:100%;margin-bottom:10px}button{cursor:pointer;font-size:14px}button:hover{background:#dcebe7}
section{margin-top:18px;border-top:1px solid #ccd4d2;padding-top:15px}
figure{margin:0;padding:20px;overflow:auto;max-height:100vh;text-align:center}
.sheet{position:relative;margin:auto;width:min(100%,var(--fit));box-shadow:0 6px 20px #15334024}
.large{width:var(--actual)}img,svg{display:block;width:100%}svg{position:absolute;inset:0;height:100%;pointer-events:none}
rect{vector-effect:non-scaling-stroke;stroke-width:2;fill-opacity:.045}
.llm{stroke:#6f36b3;stroke-dasharray:7 4;fill:#6f36b3}.region{stroke:#007468;fill:#007468}
.retry{stroke:#b9390b;fill:#fa7218;fill-opacity:.17;stroke-width:1.2}
i{display:inline-block;width:22px;margin:0 7px 4px;border-top:3px solid #007468}
i.a{border-top:dashed #6f36b3}i.b{border-color:#b9390b}
#detail{padding:12px;background:#eff5f3;overflow-wrap:anywhere}summary{cursor:pointer;font-weight:600;font-size:14px}
li{font-size:13px;overflow-wrap:anywhere;margin-bottom:10px}ol{padding-left:18px}
@media(max-width:760px){main{display:block}aside{position:static;max-height:none;padding:16px}
figure{padding:12px;max-height:none}.sheet:not(.large){width:100%}label{display:inline-block;font-size:14px}
section{margin-top:10px;padding-top:10px}h1{font-size:26px}p{margin:8px 0}}
</style>
<main><aside><small>BIBLIOTHECA PATRISTICA</small><h1 id="title"></h1>
<p id="stats"></p>
<label for="filter">Bloco editorial</label><select id="filter"><option value="0">Página inteira</option></select>
<label><input type="checkbox" id="llm" checked><i class="a"></i>Caixas da LLM</label>
<label><input type="checkbox" id="region" checked><i></i>Regiões pelas âncoras</label>
<label><input type="checkbox" id="retry"><i class="b"></i>Linhas para revisão</label>
<section><button id="zoom">Tamanho real</button> <button id="save">Salvar plano JSON</button>
<p id="detail" aria-live="polite"></p>
<details><summary>Inspecionar linhas</summary><ol id="rows"></ol></details></section>
</aside><figure><div class="sheet" id="sheet"><img alt="Fac-símile da página" src="data:image/png;base64,)HTML") +
           encode(png.bytes) + R"HTML("><svg id="boxes" aria-hidden="true"></svg></div></figure></main>
<script>
const plan=JSON.parse(new TextDecoder().decode(Uint8Array.from(atob(')HTML" +
           encode(plan.dump()) + R"HTML('),c=>c.charCodeAt(0))));
const el=id=>document.getElementById(id), sheet=el('sheet'), svg=el('boxes'), filter=el('filter');
const name=plan.image.split('/').pop().replace(/\.png$/i,'');
el('title').textContent=name;
document.title=name+' · Revisão editorial';
el('stats').textContent=plan.summary.anchors+' de '+plan.lines.length+' linhas alinhadas · '+plan.summary.outside_llm+' centros fora das caixas da LLM';
sheet.style.setProperty('--fit','calc((100vh - 40px) * '+(plan.width/plan.height)+')');
sheet.style.setProperty('--actual',plan.width+'px');
svg.setAttribute('viewBox','0 0 '+plan.width+' '+plan.height);
for(const b of plan.blocks){
    filter.add(new Option(b.id+' · '+b.tipo.replaceAll('_',' ')+(b.regions.length?'':' · sem âncoras'),b.id));
}
function rect(box,kind){
    if(!box || !el(kind).checked) return;
    const r=document.createElementNS(svg.namespaceURI,'rect');
    const [x,y,right,bottom]=box;
    for(const [k,v] of Object.entries({x,y,width:right-x,height:bottom-y,class:kind})) r.setAttribute(k,v);
    svg.append(r);
}
function render(){
    svg.replaceChildren();
    el('rows').replaceChildren();
    const b=plan.blocks[Number(filter.value)-1], ids=new Set();
    for(const block of b?[b]:plan.blocks){
        rect(block.llm_box,'llm');
        for(const r of block.regions){
            rect(r.box,'region');
            for(const id of [...r.anchors,...r.foreign,...r.unresolved]) ids.add(id);
        }
    }
    for(const line of plan.lines){
        if(b && !ids.has(line.id)) continue;
        if(line.noisy || !line.source) rect(line.box,'retry');
        const item=document.createElement('li');
        item.textContent='TSV '+line.source_row+' · '+(line.source?'Bloco '+line.source:'Sem vínculo')+(line.noisy?' · OCR fraco':'')+' — '+(line.text||'Sem leitura');
        el('rows').append(item);
    }
    el('detail').textContent=b?(b.regions.length?b.regions.length+' região(ões) · '+b.outside_llm.length+' âncora(s) fora da caixa. '+(b.partial_edges?'Extremidades incompletas. ':'')+b.uncovered.length+' intervalo(s) sem cobertura.':'Sem âncoras. A posição indicada pela LLM precisa de revisão.'):
        plan.summary.unanchored_blocks+' de '+plan.blocks.length+' blocos sem âncoras. '+plan.retry_candidates.length+' linhas para revisão. As caixas verdes delimitam somente as linhas alinhadas.';
}
for(const id of ['filter','llm','region','retry']) el(id).onchange=render;
el('zoom').onclick=()=>el('zoom').textContent=sheet.classList.toggle('large')?'Ajustar à tela':'Tamanho real';
el('save').onclick=()=>{
    const a=document.createElement('a');
    a.href=URL.createObjectURL(new Blob([JSON.stringify(plan,null,2)],{type:'application/json'}));
    a.download=name+'.json';a.click();setTimeout(()=>URL.revokeObjectURL(a.href),1000);
};
render();
</script></html>)HTML";
}
}
