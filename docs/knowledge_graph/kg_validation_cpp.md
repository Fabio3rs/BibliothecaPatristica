# Validação de navegação em C++23

A [CLI kg-validate](../../tools/ocr/cli/kg-validate.cpp) verifica respostas do contrato [kg-navigation-v1](../../tools/knowledge_graph/schemas/kg-navigation-v1.schema.json). Aceita texto já preparado. O processamento ocorre localmente, sem chamadas a modelos, SQLite ou dependência de execução do chunker.

## Uso

Execute da raiz do pdfocr com o mesmo ambiente de [kg-prompts](kg_prompts_cpp.md).

```bash
./tools/ocr/tests/kg-validate.cpp
./tools/ocr/tests/kg-prompts.cpp
./tools/ocr/cli/kg-validate.cpp pagina.json resposta.json
./tools/ocr/cli/kg-validate.cpp --concepts-only pagina.json - < resposta.json
```

A página pode conter `ocr.blocks` e `v2.segments`, ou `blocks` na raiz. Também é aceita uma linha de `kg-prompts.cpp --full` com o campo `user_prompt`. Use a exata versão do texto enviada ao modelo. Os resultados refletem as posições nessa versão. A resposta avulsa deve ser um objeto JSON da extração. Para saídas brutas com Markdown, envelope HTTP ou JSON truncado, preserve o original para diagnóstico antes de qualquer conversão.

O comando emite um objeto JSONL por resposta. O código de saída 0 indica aprovação automática de todas as respostas. O código 1 indica pelo menos uma resposta inválida ou pendente de revisão. O código 2 indica erro de uso, leitura, JSON ou incompatibilidade de arquivo. Num lote, linhas já emitidas pertencem às respostas anteriores.

## Módulos

- [kg_contract](../../tools/ocr/modules/pdfocr.ocr.kg_contract.cppm) implementa os tipos, leitura e escrita do contrato atual. Confere campos obrigatórios, campos adicionais, tipos, enums, listas e referências repetidas. Rejeita chaves JSON duplicadas. As regras são específicas desta versão e devem acompanhar mudanças no schema.
- [kg_unicode](../../tools/ocr/modules/pdfocr.ocr.kg_unicode.cppm) compartilha as fronteiras de grafemas do ICU com a preparação dos prompts. Aplica NFC e comparação sem distinção de caixa em uma cópia. A validação sinaliza controles ASCII inesperados e o caractere de substituição U+FFFD.
- [kg_evidence](../../tools/ocr/modules/pdfocr.ocr.kg_evidence.cppm) separa blocos OCR de segmentos de resumo. Verifica primeiro a fonte declarada. Se a citação do OCR estiver em outro bloco, registra o desvio e preserva o localizador solicitado. Candidatos múltiplos ficam sem posição única. Cada trecho recuperado contém o texto original e um intervalo de bytes UTF-8 `[start_byte, end_byte)` relativo ao bloco ou segmento. A distância de edição só tem interpretação para o método `fuzzy`.
- [kg_validation](../../tools/ocr/modules/pdfocr.ocr.kg_validation.cppm) verifica IDs globais na página, referências tipadas, modo de conceitos, limites de saída conhecidos e integridade textual. Rótulos repetidos após normalização e sustentação exclusiva em resumo geram avisos.

A política experimental `kg-local-cpp-v1` mantém separadas a forma do JSON (`schema_valid`), a integridade estrutural e das referências (`structural_valid`), a aprovação das citações (`source_valid`) e a decisão conjunta (`valid`). O valor `semantic_support=not_evaluated` permanece mesmo quando a localização é exata. Uma citação presente na página pode omitir uma condição ou ser interpretada de forma invertida.

### Diferenças de política

A aprovação automática de uma evidência exige uma única localização exata ou normalizada na fonte indicada. A normalização cobre espaços, caixa, NFC, alguns espaços antes da pontuação e hífen de quebra de linha entre letras. A remoção de possíveis marcadores sobrescritos é uma heurística para revisão. A versão C++ não reconstrói a correspondência com as definições das notas.

Uma busca de Levenshtein sobre grafemas propõe trechos para revisão a partir de 24 grafemas, com orçamento de 5% limitado a oito edições e quatro milhões de células por comparação. O resultado é uma sugestão mesmo quando há somente um candidato. Uma omissão explícita exige de dois a doze fragmentos ordenados e separados, cada um com pelo menos seis letras ou dígitos. A busca limita a 128 as combinações de fragmentos. As citações descontínuas nunca ganham uma posição contínua inventada. O filtro de segurança de tamanho é de 48.000 bytes por citação.

## Regressão com PG026:72

Os arquivos locais em `.work/` são ignorados pelo Git. Com os arquivos presentes, o comando a seguir usa o texto congelado da execução 1715 como fonte para outras 12 execuções. Para validar apenas a própria execução 1715, informe só o primeiro arquivo. Os relatórios precisam declarar os mesmos hashes de caso e esquema do snapshot. A CLI compara esses identificadores declarados, sem autenticar os arquivos.

```bash
base=.work/kg_navigation_v1
work=$(mktemp -d)
./tools/ocr/cli/kg-validate.cpp "$base/run_1715.json" \
    "$base/multimodel_results.json" "$base/ollama_three_models_v6_results.json" \
    > "$work/report.jsonl"
```

Na amostra, o código esperado é 1. As 12 respostas passaram na estrutura. Todas tiveram pelo menos uma evidência para revisão. A execução 1740 usou entrada sem imagem e aparece com `same_user_hash=false`. O mesmo caso e esquema não implicam prompts de usuário idênticos.

| Classificação | Histórico Python | C++ |
|---|---:|---:|
| Exata | 48 | 48 |
| Normalizada | 8 | 2 |
| Marcador editorial | 6 | 9 |
| Aproximada | 16 | 13 |
| Ambígua | 1 | 2 |
| Descontínua | 1 | 1 |
| Não encontrada | 2 | 0 |
| Controle indevido, categoria separada | — | 7 |
| Total | 82 | 82 |

O [relatório local](../../.work/kg_navigation_v1/cpp_validation/report.jsonl) contém 50 evidências aceitas e 32 para revisão. Os sete controles indevidos ocorreram na execução 1716. Na 1739/e6 o primeiro trecho apresenta a variante “neque” onde o OCR traz “nec”. O segundo é literal. A classificação agregada é descontínua. Na 1740, mudanças na pontuação terminal produziram candidatos empatados. Alterações de categoria refletem diferenças de algoritmo e tolerância. Esta amostra de uma página não estabelece equivalência com o localizador Python v6 nem precisão no corpus.
