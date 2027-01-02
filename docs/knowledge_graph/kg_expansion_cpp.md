# Quanto espaço o KG precisa na resposta?

O [teste de posição](kg_contexto_posicao.md) mede a recuperação de uma citação.
Aqui cada pedido extrai conceitos, argumentos atribuídos e evidências com
[kg-work-v1](../../tools/knowledge_graph/prompts/extract_work_v1.system.txt)
e escopo `all`. Uma janela maior pode comprimir a extração mesmo quando o JSON
termina normalmente. Compare a densidade junto com o consumo.

## Piloto no PL010

Na raiz, com o [tokenizador nativo do SDK](kg_volume_cpp.md) disponível, gere o relatório
de fronteiras e confira o plano offline. O exemplo usa o run local 22.

```bash
dir=$(mktemp -d)
./tools/ocr/cli/kg-boundaries-v2.cpp --volume PL010 --run 22 --dry-run > "$dir/bounds.json"
bench=./tools/ocr/cli/kg-expansion.cpp
"$bench" "$dir/bounds.json" > "$dir/plan.json"
jq '.samples[] | {target,ocr_tokens,estimated_prompt_tokens,first,last,partial_end}' "$dir/plan.json"
```

| Alvo de OCR | OCR em Fragmenta historica | Entrada estimada | OCR em Epistola seu libellus |
|---:|---:|---:|---:|
| 8.000 | 7.510 | 10.026 | 7.953 |
| 16.000 | 15.996 | 19.170 | 15.369 |
| 24.000 | 23.816 | 27.345 | 23.756 |
| 32.000 | 31.225 | 35.398 | 31.256 |

A entrada estimada soma os conteúdos das mensagens e o formato estruturado
serializado com `o200k_base`. A API pode contabilizar o pedido de outra forma.
Os alvos usam a soma dos tokens dos trechos de OCR individuais. O planejador
valida os hashes e limites UTF-8 do manifesto candidato sem bloqueios, preserva
cada trecho e marca como `undersized` os recortes abaixo de 90% do alvo.
As fronteiras bibliográficas continuam experimentais. Uma seção pode ficar
incompleta no fim do recorte.

## Executar por etapas

Os dois comandos com `--execute` podem gerar cobrança. O padrão usa
`OPENAI_API_KEY`, GPT-6.2 Sol, esforço baixo, 128.000 tokens máximos de saída
por pedido e timeout de 900 segundos. Comece com uma chamada.

```bash
"$bench" "$dir/bounds.json" --db "$dir/sol.db" --execute --limit 1 > "$dir/primeiro.json"
jq '.samples[0]' "$dir/primeiro.json"
```

Para completar os demais tamanhos e consultar o histórico localmente depois, use

```bash
"$bench" "$dir/bounds.json" --db "$dir/sol.db" --execute > "$dir/sol.json"
"$bench" "$dir/bounds.json" --db "$dir/sol.db" --dry-run |
  jq '{usage,largest_valid_target_with_25pct_margin,samples:[.samples[] |
    {target,status,completion_tokens,reasoning_tokens,visible_tokens,
     completion_per_ocr,cap_fraction,arguments_per_1k,evidence_per_1k,coverage_limit}]}'
```

O SQLite conserva os pedidos e respostas. `usage` inclui resultados em cache
com ambas as contagens disponíveis. `submitted` conta os novos envios.
O primeiro resultado truncado, recusado, inválido para leitura ou ainda em
execução bloqueia novos envios maiores. `review` permite continuar a medição.
Se um processo foi interrompido, verifique que já encerrou antes de usar
`--execute --resume-run ID`, que reenvia apenas aquele pedido e pode gerar nova
cobrança. Alterar o modelo, esforço ou limite de saída muda o pedido e o cache.

## Interpretação

- `completion_tokens` mede o consumo informado pelo provedor, incluindo raciocínio.
  `reasoning_tokens` fica nulo quando indisponível. `visible_tokens` mede o conteúdo
  textual recebido, inclusive JSON parcial. A expansão de uma resposta truncada
  indica apenas um limite inferior para aquela tentativa.
- `largest_valid_target_with_25pct_margin` escolhe o maior alvo observado com
  validação local aprovada, sem aviso de omissão e com até 75% da saída usada.
  Essa margem experimental deixa 32.000 tokens livres no teto padrão.
  A validação local não garante exatidão factual nem cobertura completa.
- Compare conceitos, argumentos e evidências por mil tokens de OCR. Uma queda
  pode refletir mudança de assunto, repetição ou perda de cobertura. Inspecione
  as citações e as vozes no trecho comum antes de concluir.
- Os quatro recortes compartilham o início. Para variar a densidade, repita com
  `--work PL010_epistola_seu_libellus` ou `--start-span N` (índice a partir de zero).
  Use as mesmas opções ao reler o banco. Reavalie o tamanho se trocar de contrato.
