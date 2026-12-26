# Resumos v2 como pistas de delimitação e controle de cobertura

Inspeção de 26/12/2026 em modo somente leitura. O [playground por obra](kg_work_cpp.md)
pode aproveitar os resumos antes da extração, para localizar transições, e depois,
para levantar possíveis omissões. Preservar o OCR literal como fonte das citações.

## Disponibilidade

Em `data/patristica_resumos.db`, a tabela legada `resumos` contém 288.278 linhas
em 407 volumes. Há 275.130 registros em `resumo_generations` para 270.229 pares
distintos de volume e página. Desses pares, 270.206 têm alguma geração com status
`valid` ou `metadata_pending` e `tainted_by_page IS NULL`. A elegibilidade pelo
status precede a conferência dos arquivos e hashes.

Nenhuma geração estava marcada `is_current=1`. A projeção híbrida de
[resumo_v2.py](../../resumo_v2.py) recai assim nos resumos legados.
[resumo_serial.py](../../resumo_serial.py) separa a conclusão de uma execução
da promoção opcional de segmentos. Para estudos, usar a política de
[snapshot_v2.py](../../tools/knowledge_graph/playground/snapshot_v2.py).
Fixar um run elegível para o intervalo ao comparar páginas consecutivas.
Na ausência de uma seleção explícita, o leitor por página prefere a versão
atual elegível e depois a mais recente elegível ainda sem promoção. Registrar
mudanças de run e lacunas para evitar interpretar uma troca de versão como
fronteira da obra.

## Caso PL010

Conferi as páginas 306–314 do run 22, modelo `gemma4:cloud`, com
`snapshot_v2.load_page` e `data/ocr_versions.db`. Em todas as nove páginas o
OCR histórico coincidiu com o atual e a verificação de `output_hash` passou.
O campo `source_hash` inclui também contexto, índice e parâmetros de geração.
Para os recortes do manifesto verificar separadamente o SHA-256 do bloco preparado.

| Página | Sinal v2 | Decisão a verificar no OCR |
|---|---|---|
| 306–307 | Obra anterior, transição, reinício de contexto e início de *Admonitio* | Separar a introdução editorial do tratado. |
| 308 | Análise cronológica rotulada como corpo | Continuar a revisão da introdução. |
| 309 | Segundo `work_start` com a mesma chave e alerta `possible_work_transition_unresolved` | Preservar o alerta. O título do tratado aparece em b6. |
| 310–312 | Corpo da mesma obra | Procurar argumentos que atravessam páginas. |
| 313 | Um único segmento válido resume Hilário e a carta de Auxêncio | Conservar a divisão de b4 no byte 263 e o restante do anexo em b6. |
| 314 | Novo prefácio e reinício do contexto | O cabeçalho e o título do OCR apontam para os *Fragmenta*. |

Em PG016.02, página 13, a geração v2 classifica como `title_page` a entrada
que ficou com zero tokens na [contagem limpa](kg_delimitacao_indices.md).
Encaminhar esses casos para inspeção antes de descartar cabeçalhos.

## Consulta reproduzível

```bash
sqlite3 -readonly -header data/patristica_resumos.db <<'SQL'
SELECT g.pagina_num, g.id, g.status, g.context_reset, g.validation_issues_json,
       j.value ->> '$.kind' AS tipo, j.value ->> '$.work_key' AS obra,
       j.value ->> '$.summary' AS resumo
FROM resumo_generations AS g LEFT JOIN json_each(g.segments_json) AS j
WHERE g.documento='PL010' AND g.run_id=22 AND g.pagina_num BETWEEN 306 AND 314
  AND g.status IN ('valid','metadata_pending') AND g.tainted_by_page IS NULL
ORDER BY g.pagina_num, j.key;
SQL
```

## Aplicação proposta

1. Cruzar intervalos de `works` com os segmentos, alertas, conflitos e reinícios
   de contexto. A reconciliação em `resumo_v2.py` já usa o índice e pode herdar
   a chave anterior. A concordância entre ambos não é confirmação independente.
2. Inspecionar páginas limítrofes e rubricas internas com `kg-work.cpp --inspect`.
   Gravar proveniência do resumo separadamente do recorte. Um mesmo segmento
   pode abranger duas vozes e não informa offsets de bloco.
3. Manter uma extração de referência só com OCR. Comparar o resultado com os
   resumos por página para localizar tópicos possivelmente omitidos e conferir
   cada divergência no original. Se resumos forem enviados ao modelo em outro
   ensaio, medir separadamente erros de atribuição e influência das sugestões.
