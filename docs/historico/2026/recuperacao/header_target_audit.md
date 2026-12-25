# Auditoria dos candidatos por cabeçalho

Execução: `data/index_entry_parser/header_target_audit_002/`, em 2026-11-05.
Entrada: `data/index_entry_parser/global_targets_001/survey.sqlite`, aberta somente
para leitura. O experimento usa SQLite separado com WAL; não modifica OCRs,
resoluções, evidências do Jev nem o banco principal.

## Resultado

Foram auditadas 234.226 ocorrências numéricas, começando pelas 136.314 com apenas
um arquivo candidato. São ocorrências do rastreio numérico, não necessariamente
referências materiais completas nem verbetes distintos.

| Arquivos candidatos anteriores | Ocorrências | Contexto/numeração a revisar | Namespace ainda não verificado | Candidatos com namespace documentado | Cabeçalho a revisar | Namespace documentado, sem candidato |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 1 | 136.314 | 22.284 | 113.547 | 481 | 2 | 0 |
| 2–4 | 12.533 | 921 | 11.598 | 12 | 2 | 0 |
| 5–20 | 1.473 | 74 | 1.399 | 0 | 0 | 0 |
| Mais de 20 | 457 | 0 | 457 | 0 | 0 | 0 |
| Nenhum | 83.449 | 10.362 | 72.859 | 0 | 0 | 228 |

As 33.641 ocorrências em revisão não são todas destinos comprovadamente errados:
possuem conflito com a rota por cabeçalhos ou contexto que impede aceitá-la.
As causas podem se sobrepor: 26.131 citações sob instrução de numeração interna;
7.510 ocorrências com possível tomo romano retido em `owner_raw`; 28 sob nota
explícita de tomo/coluna. A ausência de conflito detectado não confirma o destino.

Os 493 candidatos sob numeração documentada distribuem-se em PG079 (13), PG098
(12) e PL104 (468, dos quais 12 ainda têm dois arquivos). Exigem cabeçalho com
apoio de sequência, hash atual e grupo numérico simples. Não certificam a
segmentação, a leitura dos dígitos nem a associação com o proprietário. Quatro
ocorrências não passaram pelo filtro de cabeçalho, mesmo tendo coincidências no
rastreio anterior; todas as alternativas anteriores permanecem registradas.

Os números desta execução substituem, e não se somam, aos de
`header_target_audit_001` (que só aplicou as primeiras nove regras de risco).

## Instruções editoriais e limites

O registro versionado
[`header_target_audit_rules_20261105_v2.json`](../../../data/header_target_audit_rules_20261105_v2.json)
contém 13 regras, com citações literais, caminhos, hashes, spans e regiões
explicitamente delimitadas. Onde houve conferência visual, registra também o
fac-símile e seu hash. Os intervalos abaixo são físicos, não números editoriais.

| Volume / janela examinada | Instrução encontrada | Consequência |
| --- | --- | --- |
| PG148 / 732–757 | `numeros grandiores textui insertos` | Exige mapa de marcadores internos; termina antes de ORDO RERUM dentro de 757. |
| PG113 / 644–650 | `numeros crassiores textui inserto` no OCR; fac-símile confirma a instrução | Não estender automaticamente à seção seguinte que começa em 650. |
| PG033 / 828–868 | Paginação beneditina em tipos maiores; romano para dissertações | Janela de revisão; cabeçalho Migne não é mapa dessa edição. |
| PG109 / 582–595 | Números maiores no texto, neste índice e nos dois seguintes | Preservar a edição citada. |
| PL058 / 566–591, 592–603, 604–610 | Números em caracteres maiores no texto | Três evidências separadas; o aviso em 566 também alerta para dez números repetidos, 55–64. |
| PL031 / 645–657 | Caracteres maiores inseridos no texto, colunas 663–1216 deste volume | A instrução acaba antes do novo índice dentro de 657. |
| PL218 / parte de 675 | Romano indica tomo, arábico indica coluna | Não tratar o arábico isolado como coluna deste volume. |
| PG079 / 786–797 | `Numeri Arabici ad columnas hujusce editionis...` | Namespace de colunas desta edição; janela termina antes do ORDO interno. |
| PG098 / parte de 754–758 | Mesma instrução de colunas desta edição | Termina no início do índice de Gregório, dentro de 758. |
| PG098 / parte de 758–762 | Romano nos prolegômenos; arábico em tipos maiores no comentário | Nova convenção dentro do mesmo arquivo físico. |
| PL104 / parte de 670–676 | `Numeri hujus indicis columnas nostras indicant` | Namespace de colunas desta edição. |

As janelas são delimitadas para esta investigação; não afirmam descoberta completa
de todas as seções. O classificador não propaga uma regra ao volume inteiro.

## Conferências visuais

1. **PG148: Tralles.** O OCR do índice no arquivo 733 traz `Tralles instaurat,
   112.`; o fac-símile mostra **142**. O cabeçalho 112 conduz ao arquivo 62.
   O relato da reconstrução de Tralles por Andronicus está no arquivo 149,
   que contém a passagem `Ea erat Tralles, ultra Mæandrum sita.` e depois o
   marcador interno 143. É um contraexemplo concreto: unicidade do candidato
   não corrige erro numérico nem troca de namespace. Ambas as leituras foram
   preservadas; nenhum OCR foi corrigido nesta rodada.
2. **PL104: Abbo.** O índice no arquivo 670 imprime `Abbo Floriacensis non
   inclaruit prodigiis, sed sanctitate vitæ, 131.`. O arquivo 70 mostra colunas
   131–132 e, nas notas de Baluze à esquerda, a discussão da vida de Abbo,
   santidade e ausência de milagres. A correspondência física individual é
   sustentada visualmente. O trecho de Abbo não foi encontrado literalmente no
   OCR atual do destino; sua recuperação fica para a campanha de OCR.
3. **PL104: duplicidade aparente.** Os arquivos 86 e 87 entram como candidatos
   para 163. As imagens mostram 163 no arquivo 86 e **165** no arquivo 87;
   o OCR deste último traz 163. A revisão explica uma alternativa extra, mas
   não certifica a atribuição do verbete `Pelagii dogma reprehenditur`.

Evidências dos casos PL104 estão em `visual_reviews.json`; as de PG148 estão
nas observações do registro de regras. A seleção visual foi dirigida, não cega:
não permite estimar precisão nem recall do corpus.

## Reprodução e artefatos

```bash
python scripts/audit_header_target_candidates.py \
  --survey data/index_entry_parser/global_targets_001 \
  --rules docs/data/header_target_audit_rules_20261105_v2.json \
  --out data/index_entry_parser/header_target_audit_003
```

Usar diretório novo. A auditoria recusa evidências de regras com hash ou spans
divergentes. A execução verificou 33.316 arquivos distintos de origem/destino.
O processamento global de OCR com 20 workers foi reutilizado do survey; esta
etapa percorre suas tabelas, sem repetir a varredura integral do corpus.

- `audit.sqlite` e `audit.jsonl`: classificação por ocorrência, candidatos
  anteriores e evidências; sem promoção automática.
- `column_candidates.jsonl`: 493 ocorrências com numeração documentada e
  cabeçalhos apoiados por sequência; alternativas múltiplas preservadas.
- `summary.json`, `by_volume.csv`, `report.md`: totais e distribuição.
- `config.json`, `rules.json`: configuração, versões e hashes das regras/código.
- `samples.json`: amostra reproduzível por estrato (seed 73), ainda não revisada.
- `notice_candidates.jsonl`: 147 pistas em 5.094 páginas próximas das fontes,
  sem propagação automática nem confirmação de escopo.
- `visual_reviews.json`: revisão dirigida, separada do resultado automático.

Foram executados 58 testes focados, cobrindo isolamento do SQLite, hashes,
fronteiras internas, conflitos, candidatos múltiplos e os localizadores anteriores.

## Próximos alvos

### Revisão adicional: coincidências sustentadas somente por rodapés

Uma consulta posterior ao mesmo snapshot encontrou **10.105 ocorrências com ao
menos um candidato cujo número apoiado por sequência aparece somente em
`rodape`**. Em 4.671 ocorrências todos os candidatos têm essa condição; 2.057
possuem exatamente um candidato. Essas categorias se sobrepõem aos totais acima.
Não significam que todo rodapé seja inválido: algumas edições realmente paginam
no rodapé. É necessário distinguir paginação de notas, aparato e citações.

Procedimento reproduzível: para cada candidato de `audit.sqlite`, cruzar seu
`number` e `path` com `global_targets_001/volumes/*/header_markers.jsonl`, selecionar
marcadores com `sequence_support` e verificar se o conjunto de `zone` é somente
`{rodape}`. Esta consulta não reclassificou os artefatos da execução 002.

Exemplos conferidos no OCR:

- PL112/441 e /444: o número 14 ocorre em listas como `14 Isa. xx, 41.` e
  `14 Marc. x, 39.`. A lista numerada de notas recebeu apoio de sequência; isso
  não é evidência suficiente de paginação. No rastreio, 14 chega a produzir 59
  candidatos para ocorrências de PL112/871 e /878.
- PL104/214, /218 e /243: números 4 e 30 aparecem em variantes textuais no
  rodapé, como `30 veniret 1. proveniret 7.`. As quatro ocorrências já separadas
  como `documented_namespace_marker_review` incluem essa contaminação.
- PL112/878 também retém romanos **minúsculos** no proprietário, como
  `Hebraice altitudo eorum, iii`. O detector atual de possível tomo no
  proprietário cobre apenas romanos maiúsculos; a contagem de 7.510 não cobre
  toda essa família. Converter esses romanos em tomo requer a nota editorial.

Maiores volumes por ocorrências com algum candidato sustentado só por rodapé:
PG106 947; PL206 596; PG026 524; PL192 502; PG127 417; PG113 409.
O próximo ajuste deve separar os tipos de marcador **antes** de construir as
sequências, evitando que notas numeradas sustentem uma falsa série de páginas.

1. Mapear os marcadores **internos** nas seções de PG148, PG113, PG033 e PG109,
   respeitando reinícios, repetições e a edição indicada. Os riscos de OCR ficam
   registrados sem sobrescrever a fonte.
2. Interpretar tomo + coluna conjuntamente em PL221/PL218. O romano retido no
   proprietário pode mudar o volume de destino, mas não autoriza sozinho uma
   conversão automática.
3. Verificar as demais pistas editoriais, especialmente PG097 e PL086, que
   também mencionam colunas desta edição, e construir mapas por seção.
4. Examinar pares de cabeçalhos e sequências nos múltiplos candidatos: erros como
   165 → 163 explicam algumas duplicidades, mas não se deve apagar alternativas
   só porque uma sequência parece mais regular.

Encontrar o arquivo físico permanece o objetivo principal. Subdivisões A–D
podem ser preservadas sem bloquear um vínculo físico cuja numeração esteja
estabelecida; a validação da atribuição ao verbete é uma camada independente.
