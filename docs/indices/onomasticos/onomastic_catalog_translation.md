# Tradução incremental do catálogo unificado

O catálogo fonte é `data/index_catalog/unified_onomastic_catalog_20261110/search.sqlite`.
O tradutor abre esse arquivo com `mode=ro` e `PRAGMA query_only=ON`. As traduções
ficam em `data/index_catalog/onomastic_translations.sqlite`, fora do diretório
recriado pelo construtor do catálogo. Nenhuma resposta simulada é usada nos
comandos de produção.

## Contrato

- `items.id` identifica uma ocorrência. O lema original é preservado sem alteração.
- O contexto enviado ao prompt inclui volume, seção, categoria, tipo, referência,
  página fonte relativa e um trecho curto do OCR quando o intervalo da fonte é
  utilizável. O contexto exato e seus hashes ficam junto de cada revisão.
- A chave de cobertura é `(item_id, language)`. Uma revisão é válida quando os
  hashes atuais de original e contexto e a versão do contrato coincidem, a
  tradução passa na validação de payload e a revisão não foi rejeitada. Mudanças
  tornam pendente apenas a ocorrência e o idioma afetados; revisões anteriores
  e seus eventos de revisão permanecem no banco.
- Cada revisão registra provider, modelo, origem, estado, versão do contrato e
  prompt, e o `usage` retornado pela API quando houver. Um `api_call_id` comum
  aos idiomas da mesma resposta permite contabilizar esse uso uma única vez.
  Falhas ficam em
  `translation_attempts`. `unreviewed` significa que a tradução ainda não teve
  aprovação humana; o export informa esse estado.
- O reuso automático exige lema, volume, página fonte, seção normalizada e tipo
  editorial compatíveis com `alphabetical_indices.db`, sem variantes conflitantes.
  As demais traduções antigas podem servir como pistas identificadas no prompt.
  Traduções estruturais de `patristic_indices.db` nunca são publicadas apenas
  porque o texto coincide.
- O export usa fonte e destinos relativos a `teste/` e inclui IDs, referência,
  destinos ordenados, traduções com proveniência e cobertura por idioma. O
  fingerprint SHA-256 cobre as entradas exportadas. A cobertura é calculada
  das tabelas atuais; os resumos auxiliares do catálogo podem estar defasados.

## Comandos

```bash
# Inventário, sem API e sem escrita no armazenamento.
python scripts/translate_unified_onomastic_catalog.py inventory --volume PG003

# Inventário detalhado opcional em JSONL, sem chamadas de API.
python scripts/translate_unified_onomastic_catalog.py inventory \
  --volume PG003 --out data/index_catalog/onomastic_pending_pg003.jsonl

# Reuso estrito offline, sem API.
python scripts/translate_unified_onomastic_catalog.py run \
  --volume PG003 --max-api-calls 0

# Piloto real: no máximo 10 requisições HTTP, uma por ocorrência pendente.
# OPENAI_API_KEY deve estar no ambiente; o modelo abaixo é um exemplo já usado
# nas traduções existentes do repositório.
python scripts/translate_unified_onomastic_catalog.py run \
  --volume PG003 --max-api-calls 10 --workers 4 --model gpt-5.4-mini

# Retomada: repetir o mesmo comando; idiomas válidos são ignorados.
python scripts/translate_unified_onomastic_catalog.py run \
  --volume PG003 --max-api-calls 10 --workers 4 --model gpt-5.4-mini

# Mini export com até 20 ocorrências que tenham traduções válidas.
python scripts/translate_unified_onomastic_catalog.py export \
  --volume PG003 --translated-only --limit 20 \
  --out data/index_catalog/onomastic_translation_mini_pg003.json
```

O runner faz uma tentativa HTTP por tarefa distinta para manter o limite exato.
Uma falha é registrada e a próxima execução pode retomar. `--item-id` permite
restringir inventário, execução ou export a uma ocorrência; `--languages` aceita
uma lista separada por vírgulas e usa `en,fr,it,pt-br` por padrão. Para registrar
uma avaliação humana, use `review --item-id ID --language en --state approved
--reviewer NOME` (ou `rejected`).

`--workers` controla o número de requisições simultâneas dentro de um volume
(padrão: 1). O processo mantém um único escritor SQLite e usa WAL para permitir
leituras durante a execução. Ocorrências com o mesmo original, contexto completo
e conjunto de idiomas pendentes compartilham uma chamada; cada ocorrência
continua com sua própria revisão. Um `SELECT DISTINCT` apenas do lema não é
seguro para homônimos ou referências diferentes. O limite `--max-api-calls`
conta requisições distintas, não revisões gravadas. Em caso de falha numa leva,
as respostas bem-sucedidas da mesma leva são preservadas antes do erro ser
informado. Execute novamente para retomar.

O piloto offline de `PG003` reaproveitou 964 traduções em 241 ocorrências com
quatro idiomas; outras 841 ocorrências estão no inventário JSONL. O mini export
incluído contém 20 ocorrências reais completas;
as traduções estão marcadas como `unreviewed` e preservam a proveniência do
banco alfabético.
