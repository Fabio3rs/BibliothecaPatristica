# Comparação offline de prompts em C++23

A [CLI kg-prompts](../../tools/ocr/cli/kg-prompts.cpp) lê uma única página estrutural `chunk-page-v1`, valida os intervalos das unidades e prepara dez entradas para o contrato `kg-navigation-v1`. Funciona sem Python, resumo v2, banco de dados, imagens ou chamadas de rede. O [módulo](../../tools/ocr/modules/pdfocr.ocr.kg_prompts.cppm) usa `std`, `icu_uc`, `nlohmann_json` e `pdfocr.ocr.cache_digest` com OpenSSL.

O ICU lê o UTF-8 do bloco diretamente com `UText`. Cada intervalo precisa começar e terminar em uma fronteira de grafema. Se o limite de 48 bytes do prefixo cair entre uma letra e um acento combinante, a CLI recua até o início do grafema. O bloco completo mantém todos os bytes originais.

### Módulos locais

Neste ambiente, o `cxx_execute` encontra `icu_uc` e `nlohmann_json` em `~/.local/share/cxx_execute/packages/`. Para os utilitários que usam o SDK, inclua `~/.local/sdk/lib/pkgconfig` em `PKG_CONFIG_PATH`. Os nomes de pacote e de importação podem diferir.

| Pacote do SDK | Importação | Uso |
|---|---|---|
| `openai-cpp` | `import openai;` | Cliente e tipos JSON usados pelo detector de idiomas |
| `sqlite3cpp` | `import sqlite3;` | Conexões e consultas com RAII |
| `cpprequests` | `import cpprequests;` | Transporte HTTP |
| `argparse` | `import argparse;` | Argumentos de CLI |
| `dotenv` | `import dotenv;` | Configuração local |

Os testes `./tools/ocr/tests/language_cache.cpp` e `./tools/ocr/tests/language_ranges.cpp` exercitam os módulos do detector sem chamar o provedor.

## Reprodução

Execute na raiz do pdfocr com `CPPSEMANTICCHUNKER` apontando para o binário compilado pelo projeto externo.

```bash
work=$(mktemp -d)
"$CPPSEMANTICCHUNKER" --mode structural --volume PG026 --page 72 \
    --input teste/PG026/text/1b132de1-447b-40a8-9de4-e57e20a4d01b-072.txt \
    > "$work/page.json"
./tools/ocr/cli/kg-prompts.cpp "$work/page.json" > "$work/manifest.jsonl"
./tools/ocr/cli/kg-prompts.cpp - --full < "$work/page.json" > "$work/prompts.jsonl"
./tools/ocr/tests/kg-prompts.cpp
```

A segunda amostra usa `--volume PO002 --page 579` e `teste/PO002/text/3a441df3-4fd8-43ea-8009-0db01b8869dc-579.txt`. Serve para verificar a preparação quando faltam resumos v2.

O manifesto contém a página, o hash de origem declarado pelo chunker, a versão do algoritmo, os tamanhos em **bytes** e os hashes SHA-256 dos prompts e do esquema. A opção `--full` inclui também `system_prompt` e `user_prompt` como strings UTF-8. Para verificar os hashes, usar essas strings após decodificar o JSONL, sem reformatar o JSON interno. O texto de cada bloco é verificado contra `text_sha256`. A CLI não relê o arquivo que originou a página para conferir `source_sha256`.

## Comparação

| Valor de `arm` | Instrução avaliada | Referência |
|---|---|---|
| `direct` | Navegação com Unicode e evidência exclusiva do OCR | Controle deste experimento |
| `support` | Conferência de evidências por item | `direct` |
| `ordered` | Interpretação ordenada no idioma de origem e conferência | `support` |
| `english` | Mesmas etapas com tradução contextual para inglês | `ordered` |
| `portuguese` | Mesmas etapas com tradução contextual para português brasileiro | `ordered` e `english` |

Para cada linha comparar `structured=true` e `structured=false` na mesma página, com o mesmo modelo e parâmetros. A estrutura inclui o tipo de unidade, a seção quando conhecida e um prefixo literal para blocos subdivididos. O prefixo pode repetir e serve apenas para orientação. Os blocos, o script declarado, as escritas observadas e o esquema permanecem iguais. Sempre citar o ID do bloco e o texto exato recebido.

A comparação trata da instrução de tradução. O JSON final não registra traduções intermediárias. Os resultados não permitem deduzir em qual idioma o modelo realizou suas operações internas. O controle também difere do playground Python com resumos e fac-símile. Manter os experimentos separados.

Saída JSONL em stdout e diagnósticos em stderr. Código 2 indica uso inválido e 1 indica erro de leitura ou processamento. Uma página com lacuna, sobreposição, corte de UTF-8, hash divergente de bloco ou ID de unidade repetido é rejeitada antes da primeira linha.
