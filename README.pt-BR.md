# Projeto Patrística Digital (PT-BR)

Digitalização, enriquecimento e publicação das coleções *Patrologia Graeca*, *Patrologia Latina* e *Patrologia Orientalis*. O projeto transforma as páginas em texto OCR pesquisável, resumos, palavras-chave e índices para consulta acadêmica, teológica e devocional.

## Consulte o acervo

**[Abrir a BibliothecaPatristica](https://fabio3rs.github.io/BibliothecaPatristica/)**

O site estático publicado oferece:

- busca por autor, obra, tema e termos em latim ou grego;
- navegação pelas coleções PG, PL e PO, por volumes e por índices;
- resumos e palavras-chave em português, com acesso ao texto OCR;
- interface em português, inglês e italiano.

Os PDFs e as imagens originais **não** são versionados; apenas os textos OCR e seus derivados são mantidos neste repositório.

## Onde estão os textos OCR

O material textual efetivamente digitalizado está versionado em [`teste/`](teste/). Cada coleção e volume possui seus arquivos de página em diretórios como `teste/PG001/text/`, `teste/PL001/text/` e `teste/PO002/text/`. O site é a camada de busca e navegação construída sobre esse corpus.

## Jacques-Paul Migne e as coleções

As siglas **PL** e **PG** remetem à *Patrologia Latina* e à *Patrologia Graeca*, reunidas e publicadas no século XIX pelo sacerdote, impressor e editor francês [Jacques-Paul Migne (1800–1875)](https://catalogue.bnf.fr/ark:/12148/cb119160622). Seu projeto editorial colocou em circulação, em escala até então inédita, escritos dos Padres da Igreja e de outros autores cristãos antigos e medievais: a PL foi publicada entre 1844 e 1855, com índices posteriores, e a PG compreende 161 volumes publicados entre 1857 e 1866.

Migne não foi o autor desses textos nem produziu edições críticas no sentido moderno. Ele compilou e reimprimiu edições disponíveis em sua época. Embora contenham limitações textuais e devam ser confrontadas com edições críticas mais recentes quando elas existirem, suas coleções continuam sendo referências históricas fundamentais e, em alguns casos, preservam textos sem outra edição completa facilmente acessível.

A **Patrologia Orientalis (PO)** não pertence à obra de Migne. É uma coleção posterior e independente, fundada em Paris por René Graffin e François Nau para publicar textos das tradições cristãs orientais, muitas vezes em seus idiomas originais acompanhados de tradução. Ela complementa historicamente as patrologias grega e latina.

Fontes: [Bibliothèque Interuniversitaire de la Sorbonne — PL](https://www.bis-sorbonne.fr/patrologia-latina), [PG](https://www.bis-sorbonne.fr/patrologia-graeca) e [Persée — René Graffin](https://www.persee.fr/authority/175035).

> Nota de proveniência: a maior parte dos prompts, resumos e keywords foi criada em PT-BR e esses artefatos ainda não têm versão em inglês; o README em inglês é apenas uma tradução de referência. Os arquivos de OCR já estão versionados em `teste/`, e a limpeza/melhoria desses textos permanece em andamento.

## Escopo e volume de dados
- Corpus OCR versionado em `teste/P*/text/*`: ~289.852 arquivos de página (~1 bilhão de tokens).
- PDFs/imagens ficam fora do repositório por tamanho e direitos autorais.

## Scripts essenciais
- `main2.py` — OCR página a página com Tesseract, OpenCV e VLM, incluindo validação e reconciliação tripla em duas passagens visuais, com paralelismo limitado por OMP.
- `resumo_serial.py` — Gera resumos/keywords por página a partir dos `.txt` (Ollama padrão ou OpenAI).
- `download/` — Ver `download/README.md` para baixar PDFs (`download.py`) e checar faltantes (`checkfaltantes.py`).
- `web/` — Site estático Astro com busca PatrologiaIndexer (WASM) e navegação multilíngue.
- `requirements.txt` — Dependências mínimas: numpy, opencv-python, Pillow, pytesseract, pdf2image.

## Como rodar (rápido)
- OCR: `python main2.py <arquivo.pdf> --lang lat` (ajuste idioma; configs internas setam DPI/threshold).
- Resumo: `python resumo_serial.py --volume-dir teste/PL001` (Ollama). Para OpenAI: `--provider openai --model gpt-5-mini`.
- Download: siga o guia em `download/README.md`.
- Site: `cd web && npm install && npm run build`; para desenvolvimento local, `npm run dev`.

## VLM em duas passagens com reconciliação tripla de OCR

O fluxo multimodal não é uma simples escolha entre Tesseract e uma LLM. Primeiro,
a VLM (*Vision-Language Model*, ou LLM com visão) transcreve o fac-símile sem ver
nenhum OCR auxiliar. Em paralelo lógico, o Tesseract produz uma leitura textual
independente da mesma imagem. As duas saídas são comparadas por validações de XML,
tokens, cobertura, ruído e classificação visual. Se a página for reprovada, a
VLM recebe obrigatoriamente o fac-símile novamente, agora acompanhado pelo texto
do Tesseract e pelo seu XML anterior, e produz uma transcrição corretiva. Assim,
há duas passagens visuais; o Tesseract é a testemunha independente entre elas. A
imagem nunca é substituída pelos rascunhos textuais, inclusive no LLM judge. Isso
não é *two-shot* ou *three-shot prompting*: esses termos contam demonstrações no
prompt, enquanto aqui existem três evidências da mesma página — fac-símile,
Tesseract e XML anterior — reconciliadas na segunda passagem da VLM.

O desenho e os limiares desse fluxo foram obtidos empiricamente, por inspeção
exploratória de páginas escolhidas informalmente em diferentes pontos do corpus,
sem desenho formal de amostragem, e por comparação visual entre texto e
fac-símile. Não houve uma avaliação matemática formal de BCER ou benchmark com
*ground truth* alinhado; portanto, os thresholds são heurísticas operacionais,
não estimativas estatísticas de qualidade.

A segunda passagem é seletiva e ocorre em `--verify-fix`. `--algorithm` escolhe
o provedor VLM (`ollama`, padrão, ou `openai`); Tesseract é somente um estágio
auxiliar, não um backend final. O LLM judge é outra camada:
ele avalia fidelidade/usabilidade e encaminha avaliações `baixa` ou `descartar`
para reprocessamento. Veja o diagrama, os comandos e as exceções no
[pipeline técnico](docs/PIPELINE.md#ocr-three-way).

## Documentação relacionada
- VLM em duas passagens com reconciliação tripla: `docs/PIPELINE.md#ocr-three-way`
- Paper: "Unificação Semântica para Saídas de LLMs" (Português): `docs/artigos/LLM_unification_paper.md`
- English version: `docs/artigos/LLM_unification_paper_en.md`

## Pré-requisitos rápidos
- Python 3.10+, Tesseract (lat/grc) e Poppler (`pdftocairo`).
- `pip install -r requirements.txt`.
- OpenAI: `OPENAI_API_KEY` definido. Ollama: serviço local (ex.: `qwen3:30b`).
- Dados linguísticos (verificador de keywords):
  - NLTK: `python - <<'PY'\nimport nltk\nfor pkg in ['punkt','stopwords','floresta','words','omw-1.4']:\n    nltk.download(pkg)\nPY`
  - CLTK: `cltk download lat grc syr hye ara hbo gez`

## Smoke test
- OCR: rodar `python main2.py` em um PDF pequeno e conferir `.txt` gerado.
- Resumo: `python resumo_serial.py --volume-dir <dir>` e verificar escrita em `data/patristica_resumos.db`.
- Download: executar README em `download/` e checar nomes `PL/PG/PO###.pdf`.

## Dados publicados
- OCR completo disponível em `teste/` (páginas `P*/text/*`).
- `ocr_out/` e `pages/` guardam intermediários; `data/` mantém índices enriquecidos.
- Resumos/keywords em PT-BR estão nos bancos e artefatos do repositório (não há variante em inglês); a limpeza dos textos ainda é trabalho em progresso.

## Estado / Roadmap
- OCR estável; resumos/keywords em produção.
- Site Astro + PatrologiaIndexer publicado no GitHub Pages.
- Melhorias em limpeza/normalização de OCR e fix de lacunas seguem em progresso.
- Ampliação dos índices editoriais e alfabéticos e refinamentos da busca seguem em progresso.

## Aviso sobre IA, cobertura e revisão humana
- **Cobertura incompleta**: nem todo o corpus está processado; páginas ou volumes podem faltar.
- **Erros de OCR**: ruído, diacríticos ou colunas podem degradar o texto e afetar resumos/keywords.
- **Falsos negativos**: se a busca não retorna um tema, ele pode existir — confira o original.
- **Falsos positivos**: uma keyword sugerida pode não refletir fielmente o texto; valide antes de usar.
- **Interpretação automática**: modelos podem introduzir anacronismos ou simplificações teológicas. Metadados registram data/modelo/provedor para transparência.

## Aviso sobre a Patrologia Orientalis
Volumes da *Patrologia Orientalis* combinam várias línguas (francês, siríaco, grego etc.) e aparato crítico denso, o que torna o OCR tradicional menos confiável. Este projeto usa um modelo multimodal para transcrição inicial e segmentação; o Tesseract é reservado para trechos específicos. O `main2.py` aplica checagens de integridade do XML, validação visual (vazia/capa/texto), comparação token a token e por bloco com o Tesseract e reruns seletivos para reduzir alucinações e omissões. Ainda assim, sempre valide contra o original, especialmente para uso acadêmico.

## Citações bíblicas
Seguem o padrão em português: vírgula separa capítulo e versículo (ex.: `João 3,16`), hífen para intervalos (`Mateus 5,3-12`), ponto e vírgula para múltiplas referências (`João 3,16; 4,1-3; 5,24`).
