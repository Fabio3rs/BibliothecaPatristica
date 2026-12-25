# BibliothecaPatristica

## Scripts C++ e módulos

- Use C++23 para novos utilitários de OCR e seus testes. Siga o fluxo do [cxx_execute](https://github.com/Fabio3rs/cxx_execute) a partir da raiz do projeto.
- Mantenha `tsv.cpp`, `dewarp.cpp`, `detect-languages.cpp` e `ocr-regions.cpp` na raiz. Coloque as CLIs auxiliares em `tools/ocr/cli/` e os experimentos C++ genéricos em `scripts/playgrounds/cpp/`. As interfaces próprias `pdfocr.ocr.*` ficam em `tools/ocr/modules/`, as regressões C++ em `tools/ocr/tests/` e os experimentos Gemma em `scripts/playgrounds/gemma4-languages/`. Preserve os prompts e opções desses experimentos como referências.
- Em scripts executáveis, comece no primeiro byte com `#!/usr/bin/env -S cxx_execute`. Use LF, sem BOM. Preserve argumentos existentes, inclusive `--package=openssl`, o bloco de proteção contra execução pelo shell quando presente e o bit executável. Em scripts novos, use `chmod +x`.
- Após formatar, confira a primeira linha e execute o script por `./nome.cpp`. Essa forma também testa o shebang e as permissões. Não aplique correções automáticas que transformem `#!` em `# !`.
- Use `import std;` e os módulos disponíveis, como `import tesseract;` e `import leptonica;`. Para código compartilhado, use interfaces `.cppm` sem shebang, com nome correspondente ao módulo. Exporte apenas a API necessária.
- Quando precisar adaptar uma biblioteca com headers, isole os includes no fragmento global do módulo, entre `module;` e `export module nome;`. Macros não atravessam o import. Exponha constantes tipadas quando aplicável.
- Use sempre chaves em if, else, for, while e do/while, inclusive em retornos antecipados e corpos de uma linha. Siga a indentação de quatro espaços e o estilo do arquivo. Evite reformatação fora do escopo.

## Compilação e análise

- Preserve `standard = "c++23"`, módulos, linkagem automática e geração da base de compilação em `.cxx.conf`. O launcher lê a configuração ao lado do script, mesmo quando chamado da raiz. Para scripts em subdiretórios, configure `workspace` apontando para a raiz e `module_paths` quando houver imports próprios. Confira o padrão efetivo na linha de compilação.
- No NativeLab MCP, confira `CXX` dentro do shell que executará o script. Se estiver vazio, selecione explicitamente o `clang++` do toolchain de referência (Clang 23.1.2 com `clang-scan-deps` correspondente) e inclua o diretório `lib/pkgconfig` do SDK em `PKG_CONFIG_PATH` quando necessário. Se a descoberta falhar, confira com `ls` o toolchain, o SDK, o registro dos módulos Tesseract e Leptonica e o diretório do cache antes de alterar a configuração.
- Execute o script afetado com uma amostra pequena para atualizar a base. Espere encontrá-la em `.cxxexecute/compile_commands.json`. Confira se há uma entrada correspondente à unidade processada pelo launcher.
- O `.clangd` da raiz aponta para `.cxxexecute` e suprime `pp_invalid_directive` apenas para os caminhos dos scripts C++ identificados. Ao adicionar ou mover um script, confira se ele está coberto pelo `PathMatch`. O launcher trata o shebang durante a compilação. Valide o LSP com `clangd --enable-config --check="$PWD/tsv.cpp"`.
- Para clang-tidy, use `-p .cxxexecute` e a configuração `.clang-tidy` da raiz. O filtro do clangd só se aplica ao LSP. Se a análise direta acusar o shebang, preserve a primeira linha do script e confira se a unidade analisada corresponde ao fonte processado pelo launcher antes de aplicar alterações.
- Se houver divergência, verifique a versão do compilador, os caminhos dos módulos e as opções da entrada. Corrija o fonte ou a configuração de origem. Nunca edite ou versione a base, cópias geradas, caches ou artefatos de módulos.

## OCR e dados

- Use RAII com o destrutor correto para cada recurso. Em Leptonica, use a função Destroy correspondente. Para buffers de texto próprios retornados pelo Tesseract, use `std::unique_ptr<char[]>`. Copie dados emprestados do iterador antes de alterar a página ou reiniciar a API.
- Reaproveite o reconhecimento da mesma página para TSV, hOCR e iteração quando imagem e parâmetros forem iguais. Preserve UTF-8, hierarquia, coordenadas e ordem de leitura. Ao mudar a geometria da imagem, registre a qual imagem pertencem as coordenadas.
- No OCR regional, use o PNG e a sequência de caixas que originaram a classificação. O `ocr-regions.cpp` lê o layout do cache em modo somente leitura por padrão. Use `--layout` para fornecer o TSV original ou `--regenerate-layout` para recriar a geometria em memória. O comando escreve JSONL em stdout e diagnósticos em stderr.
- Para inspecionar colunas, use `./tools/ocr/cli/xml-from-tsv.cpp <tsv|-> <largura> <altura>` com as dimensões do raster que originou o TSV. O comando depende do módulo `xml2`, escreve XML experimental em stdout e indica linhas a revisar em stderr. Use `--store <banco> <volume> <página> <sha256-do-raster> <perfil> <psm>` para gravar o TSV, a revisão e a relação com as palavras físicas num banco experimental já inicializado com `ocr-blocos-v1.sql`. Use `./tools/ocr/cli/xml-from-tsv.cpp --stored <banco> <p> <r> <run>` para regenerar o XML de uma execução registrada. Os IDs internos saem em stderr. Quando houver indícios de três ou mais colunas, preserve a ordem do TSV e encaminhe a página para revisão.
- Use `migne` para regiões com latim e grego patrístico, inclusive quando os dois aparecem na mesma linha. A opção `--compare-lat-grc` compara os perfis nas mesmas caixas. Não agrupe regiões atravessando colunas ou blocos de layout.
- Preserve o contrato de cada CLI. Mantenha dados em stdout e diagnósticos em stderr. Ao processar TSV, preserve campos vazios finais e teste entradas com e sem cabeçalho. Em JSON Lines, emita um objeto por linha.
- Trabalhe com uma página ou um volume delimitado. O corpus em `teste/P*/text/` contém centenas de milhares de arquivos. Evite varreduras completas. Preserve os originais e use um diretório novo para comparações.
- Versione textos e metadados destinados ao corpus. Mantenha PDFs, imagens, bancos de cache, arquivos temporários, .env e credenciais fora do Git. Use variáveis de ambiente para chaves. Evite chamadas externas nos testes locais.

## Validação focada

Escolha os comandos pertinentes à alteração. Execute da raiz com uma imagem local disponível. O exemplo de TSV sobrescreve `/tmp/po771.tsv` e `/tmp/po771.hocr`. Confira esses destinos antes de rodar.

```bash
img=./teste/PO023/images/PO023-771.png
work=$(mktemp -d)
./tsv.cpp "$img" > "$work/page.tsv"
./dewarp.cpp "$img" "$work/adaptive" --adaptive
./detect-languages.cpp "$img" "$work/page.tsv" --dry-run --no-cache
./tools/ocr/tests/layout.cpp
./tools/ocr/tests/language_ranges.cpp
./tools/ocr/tests/language_cache.cpp
./tools/ocr/tests/regions.cpp
./tools/ocr/tests/region_store.cpp
./tools/ocr/tests/columns.cpp
./tools/ocr/tests/storage.cpp
```

- Para OCR, confira dimensões, caixas, texto multilíngue e formato da saída. Para dewarp, compare a mesma página antes e depois e confira se houve correção efetiva. Para detecção de idiomas, valide o prompt localmente com `--dry-run`.
- Inclua regressões pequenas para parsing, indexação ou I/O alterados. Verifique também uma entrada inválida e o código de saída. Relate comandos, amostras, resultados e limitações. Diferencie compilação de execução com dados reais.

## Pipelines Python e site

- Preserve os fluxos existentes em `main2.py`, `resumo_serial.py`, `kraken_pipeline.py`, `patristica_pipeline/` e `tools/`. Use Python 3.10+, quatro espaços e snake_case. Instale dependências com `pip install -r requirements.txt`.
- Para OCR legado, use `python main2.py <arquivo.pdf> --lang lat`. Para regressões pertinentes, use `pytest test_gaps_files.py test_process_index.py test_stream_pg002_630.py`.
- Em `web/`, mantenha Astro estático, HTML semântico, componentes pequenos e estilos em `src/styles/`. Preserve links aos textos brutos e a busca local via PatrologiaIndexer. Use `npm install`, `npm run dev`, `npm run check`, `npm run build` e `npm run preview` conforme a tarefa. Ao alterar conteúdo ou busca, gere os índices com `npm run build:search-indexador` e `npm run build:indices-indexador` antes de `npm run build`; na publicação, o workflow do GitHub Pages os gera novamente.
- Para mudanças de UI, CSS, layout, componentes, templates, rotas ou comportamento visual, use `$playwright-local-browser-validation` antes de finalizar. Abra a aplicação local quando possível, confira console e rede para assets e APIs, capture desktop e também mobile quando houver impacto responsivo. Execute build, lint e testes disponíveis.

## Entrega

Mantenha commits curtos e focados. Em PRs, descreva escopo, testes e amostras usadas, vincule issues pertinentes e inclua capturas para mudanças visuais. Confira o diff e as permissões dos scripts antes de concluir.
