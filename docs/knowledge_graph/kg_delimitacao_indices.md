# Quais entradas ainda precisam de delimitação?

Diagnóstico de 25/12/2026 · [Contagem de tokens](kg_tokens_por_obra.md) · [Lista das 148 anomalias](kg_pendencias_indices.md)

**1.794 das 4.788 entradas carecem de um par de arquivos físicos localizado e
ordenado.** Das 2.994 com par válido, 1.310 compartilham páginas com outras
entradas. Restam 1.684 com limites explícitos e páginas exclusivas. Mesmo nesse
grupo a autoria pode mudar dentro de um bloco, como em [PL010](kg_piloto_pl010.md).

## Diagnóstico dos extremos

Cruzei `works.work_key` e `volume_id` de `data/patristic_indices.db` com o CSV
`tokens-obras.csv`. Os nomes de arquivos com página localizada conferem pelo
sufixo numérico. A classificação física usa o inventário do levantamento original.
As linhas abaixo são mutuamente exclusivas.

| Situação | PG | PL | PO | Total |
|---|---:|---:|---:|---:|
| Início ausente | 34 | 43 | 0 | 77 |
| Início localizado, fim ausente | 1.067 | 578 | 1 | 1.646 |
| Arquivo final informado e não localizado | 7 | 7 | 5 | 19 |
| Fim anterior ao início | 18 | 33 | 1 | 52 |
| Início e fim localizados em ordem | 855 | 2.030 | 109 | 2.994 |
| Total | 1.981 | 2.691 | 116 | 4.788 |

Os 77 casos sem início têm `start_file` vazio ou nulo. Apenas três possuem
`start_page`, todos em PG072. Tratar a paginação editorial como pista para
localizar o arquivo físico. Para os 19 finais ausentes no inventário, os caminhos
registrados também estavam indisponíveis na revisão local.

Quando só o início é utilizável, o estimador termina na página anterior ao
próximo início físico estritamente maior (1.616 casos) ou na última página
disponível (101). Entradas que começam juntas podem receber o mesmo intervalo.
A regra também pode excluir o trecho final de uma obra que termine na página
em que a próxima começa. Preservar a origem da estimativa ao revisar.

## Sobreposição e lacunas

| Limites físicos | Exclusivas apenas | Parte compartilhada | Todas compartilhadas | Total |
|---|---:|---:|---:|---:|
| Explícitos em ordem | 1.684 | 779 | 531 | 2.994 |
| Fim estimado | 1.166 | 37 | 514 | 1.717 |
| Total com início | 2.850 | 816 | 1.045 | 4.711 |

Os 1.045 casos totalmente compartilhados já estão na tabela de extremos.
Distinguir coletânea e parte, versões paralelas, duplicata de catálogo e
transição física na mesma página antes de atribuir textos. Um rateio uniforme
serve à contabilidade do acervo e não estabelece a autoria.

| Coleção | Páginas físicas | Tokenizadas | Compartilhadas | Fora de intervalos |
|---|---:|---:|---:|---:|
| PG | 119.517 | 26.846 | 17.712 | 8.284 |
| PL | 152.665 | 38.099 | 12.834 | 15.845 |
| PO | 16.096 | 4.216 | 478 | 1.991 |
| Total | 288.278 | 69.161 | 31.024 | 26.120 |

Uma página fora de intervalo pode conter frontispício, índice, aparato ou texto
ainda sem atribuição. Começar a inspeção de lacunas por PG094 (813 páginas),
PL090 (680) e PG115 (665). Para sobreposições, os maiores totais estão em PG011
(916), PG085 (911) e PG137 (816). São totais por volume, possivelmente descontínuos.

### Um título descartado na limpeza

A entrada `PG016.02:work:origenes_hexaplorum_quae_supersunt` explica a diferença
entre 4.711 inícios e 4.710 contagens positivas. O intervalo inferido cobre
somente a página 13. O OCR traz “HEXAPLORUM QUÆ SUPERSUNT. PROVERBIA.” em
três blocos de cabeçalho e o restante em rodapés. A entrada de Provérbios começa
na página 14. Investigar a hierarquia das duas entradas com o OCR anterior à
limpeza antes de decidir se o título deve agregar as subdivisões.

## Ordem de revisão proposta

1. Abrir as [148 chaves](kg_pendencias_indices.md). PL005, PL150, PG098 e PL064
   concentram 33 inícios ausentes. Conferir índice original, título, autor,
   vizinhança e nomes dos arquivos. Evitar trocar extremos invertidos automaticamente.
2. Para os 1.646 fins ausentes, inspecionar o último bloco antes do próximo
   início e os primeiros da página seguinte. Nas últimas entradas, verificar
   índices finais e anexos. A consulta abaixo retorna a fila por volume.
3. Revisar sobreposições e lacunas em paralelo à identificação das subdivisões.
   Registrar para cada trecho o papel editorial, autoria proposta e grau de revisão.
4. Criar um manifesto separado do catálogo com chave, versão do adaptador,
   volume, página física, bloco, hash do bloco e intervalo de bytes UTF-8
   [início, fim). Registrar lacunas e sobreposições intencionais, evidência
   da decisão e estado de revisão. Revalidar os hashes antes de reutilizar.
5. Recontar o texto selecionado e o pedido final. Das 2.359 entradas com todas
   as páginas lidas, 743 também têm extremos explícitos e páginas exclusivas
   (165 PG, 563 PL e 15 PO). Esse é um conjunto inicial para escolher pilotos
   com menor incerteza de contagem. A inspeção de autoria continua necessária.

```bash
sqlite3 -readonly -header data/patristic_indices.db <<'SQL'
SELECT volume_id, work_key, title_raw, start_file
FROM works
WHERE coalesce(start_file, '') <> '' AND coalesce(end_file, '') = ''
ORDER BY volume_id, work_order, work_key;
SQL
```

Para recuperar as 1.045 entradas totalmente compartilhadas no CSV, filtrar
`paginas > 0` e `compartilhadas = paginas`. Para recuperar as 743 candidatas,
usar `limite = Índice`, `compartilhadas = 0` e `lidas = paginas`.
