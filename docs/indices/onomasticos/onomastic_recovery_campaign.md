# Campanha mecânica de índices onomásticos — 2026-11-07

Objetivo: separar lacunas de extração, interpretação, associação regional e
localização, e produzir ocorrências pesquisáveis e arquivos candidatos. Os
números abaixo são de registros experimentais; não de pessoas distintas nem
de verbetes impressos certificados. Não há medida global de completude visual.

## Auditoria reproduzível

`scripts/audit_onomastic_pending.py` combina as relações de seção existentes,
metadados das extrações e escopos documentados. Abre o catálogo readonly e lê
somente fontes das famílias selecionadas (300 arquivos nesta rodada). Escreve
`summary.json`, `records.jsonl`, `pending.csv`, `scope_conflicts.json` e `report.md`.

`docs/fixtures/index_rebuild/onomastic_scope_reviews.json` preserva a fronteira
do glossário de PG110 e a seção de nomes de PO015. As aberturas são verificadas
no OCR atual. Na página mista PG110/660, somente os registros após ΓΛΩΣΣΑΡΙΟΝ
pertencem ao glossário. A nota/documentação preexistente define o fim em665.
A exclusão visual de Warnaharius é importada de `pl_corpus_neighbor_reviews.json`.

As classificações mantêm alternativas: nomes/autores/lugares, possível
onomástico com associação fraca, misto, outros materiais e não classificado.
Um verbete começar com um nome não basta para declarar onomástica toda a seção.
Ausência de span literal não prova corrupção OCR: pode ser normalização antiga,
extração, mudança da fonte ou associação errada. O relatório não atribui
automaticamente essas causas a um modelo de OCR.

```bash
.venv/bin/python scripts/audit_onomastic_pending.py \
  --catalog data/index_catalog/consolidated_search_20261106_001/search.sqlite \
  --out data/index_catalog/onomastic_pending_NEW
```

## População atual e conflitos de classificação

Após as incorporações desta rodada:

| População | Registros | Com algum candidato | Sem candidato |
|---|---:|---:|---:|
| Atribuição a nomes/autores/lugares |36.722|32.833|3.889|
| Possível onomástico, associação fraca/conflitante |4.640|3.935|705|
| Índices mistos com nomes e outros materiais |9.214|8.399|815|
| Tipo não suficientemente identificado |121.875|110.294|11.581|
| Outros tipos editoriais |221.889|207.831|14.058|

Entre as3.889 pendências atribuídas a nomes há **916 conflitos de seção**:
914 pertencem ao glossário de PG110, embora herdassem o título de autores;
duas de PO003 têm evidência local TABLE DES MATIÈRES, contrariando a associação
ao índice de nomes. A auditoria sinaliza1.899 registros com esse conflito ao
incluir os que já têm candidatos. Não houve apagamento nem alteração canônica.

Separando os916 conflitos, ficam **2.973 pendências operacionais de nomes**:

| Fila exclusiva | Registros | O que sabemos / próximo mecanismo |
|---|---:|---|
| Referência numérica sem diagnóstico atual específico |1.193|Interpretar convenção e reaplicar mapa; não presumir falha lexical |
| Localizador extraído, mas sem arquivo |1.116|Construir/reutilizar mapas por seção;872 são os novos registros PL074 |
| Herança `ibid.`, `idem` etc. |409|Reconstruir contexto dentro da seção e da entrada |
| Numeração interna de capítulos/livros |147|Localizar divisões editoriais, não tratar como páginas |
| Remissões por nome |43|Junção na seção, cadeias, homônimos e destinos herdados |
| Gramática pendente ou interpretação incerta |63|32 notações pendentes +31 átomos incertos |
| Reconciliação de fonte/span |1|Relocalizar o literal antes de reinterpretar |
| Leitura de referência divergente do fac-símile |1|Warnaharius: LXXX impresso, LXX no OCR; candidato errado excluído |

Essas filas não abrangem entradas nunca extraídas. As705 pendências de associação
fraca incluem536 casos que precisam reconciliar fonte/span e169 referências
numéricas sem diagnóstico. Os815 registros mistos ficam em fila separada.
As11.581 pendências sem tipo conhecido também podem esconder nomes: não são
consideradas irrelevantes nem usadas para afirmar cobertura onomástica total.

## Divisão de trabalho e entregas dos três subagentes

| Frente | Alvo | Implementação | Resultado incorporado |
|---|---|---|---|
| Extração |PL074, nomes de pessoas,684–688|`onomastic_extraction_recovery.py`|872 novas ocorrências;1.943 números literais |
| Localização numérica |PO015, nomes próprios,297–299|`onomastic_numeric_recovery.py`|42 registros antes sem candidato;42 vínculos |
| Relações editoriais |PL218, autores, `vide`|`onomastic_cross_references.py`|57 registros antes sem candidato;830 vínculos |

PL074 tinha **zero registros das cinco páginas**. A gramática trata listas
multilinha e homônimos separados por travessões, conserva hifenização, spans e
resíduos. Não presume que os destinos estejam no volume hospedeiro: a edição
de Vitae Patrum e a possível relação PL073/PL074 ainda precisam de mapa.
Foram contabilizados34.139 caracteres,29.154 dentro de spans de ocorrências e
4.985 residuais (incluindo espaços e cabeçalhos). Dez números residuais de
corpo estão documentados em seis casos. Isso não mede omissões do OCR.

Em PO015, as42 pendências eram grupos de referência de30 nomes;16 desses nomes
não tinham qualquer destino. Os377 grupos da seção agora têm candidatos.
Conferências dirigidas do assistente distinguiram27 cabeçalhos literais que o
mapa anterior rejeitava, oito omissões numéricas do OCR e sete números suprimidos
no próprio impresso. A sequência local resolveu os três casos sem OCR novo.

Em PL218, os57 ganhos se dividem em três nomes completos normalizados,22
prefixos únicos e32 prefixos com homônimos. Estes últimos são alternativas
amplas, não identidades resolvidas: as remissões a Joannes chegam a104 arquivos.
Os scores e avisos preservam essa diferença. Candidatos desta regra não alimentam
novamente a própria resolução. A negativa Isidorus/Iso, confirmada em PL218/111,
impede propagar um destino de uma entrada concatenada para o nome errado.

Documentos e receitas específicas:

- [Extração PL074](onomastic_extraction_recovery.md)
- [Localização PO015](onomastic_numeric_recovery.md)
- [Remissões PL218](onomastic_cross_references.md)

## Incorporação e comparação

Suplemento incorporado:
`data/index_catalog/onomastic_pl074_20261107_004/search.sqlite`.
Overlays incorporados, após seleção apenas dos novos vínculos:
`data/index_catalog/po015_onomastic_numeric_20261107_002/new_links.sqlite` e
`data/index_catalog/onomastic_vide_20261107_004/new_links.sqlite`.

| Catálogo global | Antes | Depois |
|---|---:|---:|
| Registros |393.468|394.340|
| Com arquivo candidato |363.193|363.292|
| Sem candidato |30.275|31.048|
| Vínculos registro–arquivo |928.034|928.906|

São **872 novas ocorrências,99 registros antigos que ganharam candidatos e872
novos vínculos**. Os números iguais de ocorrências e vínculos são coincidência:
os novos registros PL074 ainda não têm destinos. O aumento líquido de773
pendências decorre da extração ampliada, não de remoção de vínculos.
Há273 volumes representados, sem promoção canônica. Repetir a incorporação
não altera contagens. Os candidatos antigos não foram substituídos.

Relatório anterior à incorporação: `onomastic_pending_20261107_002/`.
Relatório atual: `onomastic_pending_20261107_004/`, sob `data/index_catalog/`.
O comparativo de integração está em
`data/index_catalog/onomastic_pending_20261107_002/integration.json`.
81 testes focados passaram, além das verificações literais e replays registrados
pelos subagentes. Conferências visuais foram dirigidas pelo assistente; não
constituem amostra cega nem certificação humana de todos os registros.

As extrações/overlays são regeneráveis por seus scripts e planos. Isso não
substitui a receita de reconstrução das outras camadas do catálogo de entrada.

## Próximos lotes delimitados

1. **Mapa editorial PL074/PL073:** interpretar a abertura/avisos de Vitae Patrum
   e ligar as1.943 ocorrências numéricas preservadas, sem confundir o volume
   hospedeiro com a edição citada.
2. **Mapa numérico PG086.02 e PG016.03:**551 e460 pendências respectivamente
   na fila numérica sem diagnóstico específico; confirmar namespace antes de
   escolher interpolação, outra edição ou candidatos lexicais.
3. **Herança PG111 e PL061:**163 e146 pendências, respectivamente, reconhecidas
   mecanicamente por `ibid.`; preservar limites de seção e proprietário.
4. **Extração chorográfica PL074/689–693:** seção contígua com abertura própria,
   anterior ao material já registrado a partir de694. Aplicar gramática de
   lugares e medir resíduos, sem anexar automaticamente ao índice de pessoas.
5. **Reconciliação regional:** reaplicar fronteiras do glossário PG110 e sumário
   PO003 às associações do catálogo. Esta rodada apenas as diagnosticou.

Embeddings/JEV não são requisito demonstrado para esses lotes. Primeiro é
necessário distinguir convenção editorial, seleção ausente e números omitidos;
uma comparação lexical pode ordenar alternativas após localizar a página.
