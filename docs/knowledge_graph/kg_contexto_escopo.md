# Contexto de leitura e escopo de extração

A pergunta experimental é se ler o contexto completo ajuda a atribuir posições
sem reduzir o detalhe das citações na unidade solicitada. O piloto usa o
[contrato de extração por obra](../../tools/knowledge_graph/prompts/extract_work_v1.system.txt)
e os mesmos cortes cumulativos do [benchmark de expansão](kg_expansion_cpp.md).

## Casos

| Série | Texto fornecido | Escopo solicitado |
|---|---|---|
| A1–A4 | Uma unidade | Unidade inteira |
| B1–B4 | As quatro unidades | Somente a unidade indicada |
| C1 | As quatro unidades | Todo o recorte |
| D1–D4, opcionais | Unidade mais vizinhança local | Somente a unidade indicada |

Em PL010, com o run de fronteiras 22 e o início padrão de
`PL010_fragmenta_historica`, os 113 trechos formam um recorte de 31.225 tokens.
“Integral” aqui se refere ao recorte. A obra continua além dele.

| Unidade | Trechos, fim exclusivo | Tokens OCR | Primeira âncora | Última âncora |
|---|---|---:|---|---|
| 1 | [0, 46) | 7.510 | p318:b2@0 | p323:b7@0 |
| 2 | [46, 73) | 8.486 | p324:b2@0 | p331:b12@0 |
| 3 | [73, 87) | 7.820 | p332:b2@0 | p338:b4@0 |
| 4 | [87, 113) | 7.409 | p338:b5@0 | p343:b7@1461 |

Cada corte usa o maior prefixo de trechos inteiros até 8k, 16k, 24k ou 32k,
contados em `o200k_base`. Cada prefixo deve atingir 90% do respectivo orçamento.
A integridade dos hashes e dos limites UTF-8 é verificada antes dos pedidos.
Os cortes podem cair dentro de seções bibliográficas.

O sistema e o schema permanecem iguais em todas as séries. A e C preservam
as seções originais e usam `target=all`. B e D identificam as unidades como
`s1` a `s4` numa cópia do manifesto para usar o seletor de seção de kg-work-v1.
Isso muda a rotulagem estrutural e deve ser considerado na análise. O texto e
os localizadores permanecem iguais. Em B, somente o alvo ao fim da mensagem
varia. Confira `cached_tokens` para saber se o provedor reutilizou o prefixo.
O cache SQLite local é indicado separadamente em `cached`.

## Execução na raiz

Para reproduzir do zero, use um diretório novo. Para o piloto já preparado,
use `dir=.work/kg_benchmark_v1/PL010-scope` e pule a criação do diretório,
a geração das fronteiras e a cópia do histórico.

```bash
dir=$(mktemp -d)
./tools/ocr/cli/kg-boundaries-v2.cpp --volume PL010 --run 22 --dry-run > "$dir/bounds.json"
# Opcional, quando existe o banco do benchmark anterior
sqlite3 -readonly .work/kg_benchmark_v1/PL010-expansion/sol.db ".backup '$dir/sol.db'"
```

O planejamento é offline. Omita `--db` no planejamento se o arquivo ainda
não existir. O envio requer `--execute`, `--db` e as credenciais do provedor.
O padrão usa GPT-6.2 Sol, esforço baixo, saída máxima de 128.000 tokens e
timeout de 900 segundos. Os comandos com `--execute` podem gerar cobrança.

```bash
bench=./tools/ocr/cli/kg-scope.cpp
compare=./tools/ocr/cli/kg-scope-compare.cpp
"$bench" "$dir/bounds.json" --db "$dir/sol.db" --dry-run > "$dir/plan.json"
jq '{order,cached,selected,estimated_selected_input}' "$dir/plan.json"

"$bench" "$dir/bounds.json" --db "$dir/sol.db" --execute --limit 1 > "$dir/first.json"
"$compare" "$dir/first.json" | jq '.pairs'

"$bench" "$dir/bounds.json" --db "$dir/sol.db" --execute > "$dir/results.json"
"$compare" "$dir/results.json" > "$dir/comparison.json"
jq '.pairs[] | {isolated,other,argument_count_ratio,retention,jaccard,coverage_warning}' "$dir/comparison.json"
```

A ordem começa com A1 e B1 e agrupa B1–B4 para favorecer o cache de prefixo.
O piloto reaproveita A1 e C1 pelos pedidos e manifestos idênticos. Com esse
histórico, a primeira nova chamada é B1. A estimativa inicial das sete novas
chamadas é 171.280 tokens de entrada antes de descontos de cache.
`usage` inclui respostas do histórico. Filtre `.cases[] | select(.cached == false)`
para examinar apenas novos resultados.

Repita com `--local-tokens 2000` para incluir D1–D4. O orçamento se aplica a
cada lado separadamente, até o limite do recorte, mantendo os trechos inteiros.
A opção exige algum contexto adicional e rejeita uma janela idêntica à global.
Use as mesmas opções para reler os resultados com `--dry-run`. Em caso de
interrupção, confirme o encerramento do processo antes de reenviar somente
o pedido pendente com `--execute --resume-run ID`. O reenvio pode gerar cobrança.

## Leitura dos resultados

O comparador lê apenas o JSON salvo. Os pares sem duas respostas válidas ficam
em `unavailable`. Consulte `cases` para ver status, erros, avisos e duração.
O validador exige que cada argumento e conceito tenha evidência literal no alvo.
Citações adicionais de contexto são contadas em `outside_evidence`.

Cada perfil usa a união das evidências aceitas sobre os bytes do OCR preparado.
Os intervalos em `ranges` são locais à concatenação dos trechos da unidade,
sem separador, com fim exclusivo. Sobreposições contam uma vez.
`covered_codepoints` conta pontos de código Unicode. `longest_gap_bytes` inclui
as lacunas nas extremidades. Um argumento de C1 com apoio em duas unidades
entra em ambos os perfis, portanto os totais locais podem se sobrepor.

- `retention` divide os bytes em comum pelos bytes citados em A.
- `jaccard` divide os bytes em comum pela união das citações.
- `argument_count_ratio` compara quantidades. Argumentos diferentes podem ter contagens iguais.
- `only_isolated` e `only_other` identificam blocos físicos exclusivos.
- `meets_experimental_thresholds` testa 90% na razão de contagens e 80% na retenção
  de bytes. Denominadores nulos deixam a razão indefinida e o critério sem aprovação.
- `coverage_warning` aponta avisos de omissão em qualquer lado do par. Examine
  `warnings` para distinguir cortes da fonte e escolhas de síntese.

No par real A1 × C1, 2.186 dos 7.098 bytes citados em A1 reapareceram em C1
(30,8%). C1 citou ainda 306 bytes novos na unidade 1. Foram 36 e 21 argumentos
ancorados, respectivamente. Essas métricas descrevem coincidência literal.
Citações distintas podem apoiar a mesma tese. Uma queda em `unknown` ou
`uncertain` exige revisão das atribuições. Para estudar o efeito da posição,
repita com outros inícios ou obras, pois o conteúdo também varia entre unidades.

A regressão `./tools/ocr/tests/kg-scope.cpp` usa respostas simuladas e SQLite temporário.
