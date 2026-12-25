# Índice de autores da Patrologia Latina: data, tomo e coluna

Parser: `tools/indexing/pl_corpus_index_grammar.py`.
Plano: `docs/fixtures/index_rebuild/pl_corpus_index_sections.json`.
Testes: `tests/test_pl_corpus_index_grammar.py`.

## Seção e origem da convenção

Foi selecionado o índice III completo de PL218, físicos **101–121**, com
abertura dentro de 101 e fechamento dentro de 121, antes do índice IV
cronológico. A seleção usa citações literais únicas e recalcula os offsets
quando o OCR é corrigido. Não depende de bbox de LLM nem de limite arbitrário
de páginas. Estes arquivos estavam sem registros no catálogo consultado.

- Abertura e nota: `teste/PL218/text/12d7e5c7-4cf5-4140-b1da-0b8f7b8c62dc-101.txt`.
- Fechamento: `teste/PL218/text/fa7451da-7cfb-4e9f-8533-52e6913f7935-121.txt`.
- Fac-símiles conferidos: `teste/PL218/images/PL218-101.png`,
  `teste/PL218/images/PL218-102.png`, `teste/PL218/images/PL218-121.png`.

A nota de 101 diz literalmente:

> NOTA. Numerus primus, tempus sive annum, secundus tomum, tertius columnam designat.

Portanto, em `Abælardus (P.) abbas Ruyensis, 1142, CLXXVIII, 9`, o número
1142 é biográfico, CLXXVIII designa o tomo PL178 e 9 é a coluna editorial.
O namespace é `pl_corpus_tome_column`; não se busca coluna 1142 em PL218.
A nota geral de PL218/22 também diz que o índice alfabético apresenta o volume
e coluna de cada autor. A referência local de 101 é mais específica e basta
para habilitar esta gramática.

## Algoritmo determinístico

1. Só opera quando o contexto declara a família
   `pl_corpus_author_date_tome_column` e o namespace acima. Não se aplica
   automaticamente a outras séries dos quatro volumes de índices.
2. Dentro da seção selecionada, percorre blocos e linhas na ordem do OCR.
   Junta linhas de referência continuada e encerra a linha lógica quando um
   novo nome começa depois de um localizador ou remissão textual reconhecido.
   Letras isoladas de divisão alfabética e números correntes são residuais.
3. Reconhece pares romanos/arábicos, com vírgula, ponto, ponto e vírgula ou
   espaço, e listas arábicas que herdam apenas o tomo explicitamente indicado.
   Cada átomo mantém `raw`, `span`, `source` e, quando aplicável, evidência de
   herança. `target_volume` e `column_value` permitem reutilizar mapas PL.
4. Separa datas biográficas reconhecidas em `biographical_date_evidence`,
   preservando o span e texto original; o proprietário não perde sua grafia.
   Datas complexas permanecem no owner com sinalização, sem virarem destinos.
5. `Vide Ambrosius` vira remissão textual, sem página inventada. `CLXXV-CLXXVII`
   preserva intervalo de tomos sem supor coluna. `ibid.` só herda referência
   dentro da mesma linha lógica; não herda de outro autor na linha anterior.
6. Romano inválido não é corrigido silenciosamente. Tomos acima de 217,
   fragmentos romanos precedentes e referências a prefácio ficam incertos,
   sem `target_volume` automático. Isso evita interpretar o fragmento IX de
   `CXI IX, 1375` como tomo PL009 ou XI de `CXC, Præfat. XI, 111` como PL011.
7. Permite linhas de verbetes em blocos classificados como `cabecalho`, mas
   apenas dentro da seção revisada. É necessário em 121: o cabeçalho já diz
   INDEX CHRONOLOGICUS, porém os nove autores finais do índice anterior ainda
   estão impressos acima da nova abertura. Recebem flag específica.
8. Sobras permanecem em `residuals`. Ocorrências literalmente repetidas dentro
   da página são preservadas e ligadas por spans, com
   `repeated_literal_ocr_row`. Não há remoção ou fusão automática do OCR.

## Sondagem e limitações

Sondagem do OCR atual das 21 páginas, em 7 de novembro de 2026:

| Medida | Quantidade |
| --- | ---: |
| Registros de linhas lógicas candidatos | 2.417 |
| Átomos de referência estruturados | 3.255 |
| Registros com ao menos um tomo/coluna utilizável | 2.288 |
| Átomos com `target_volume` e `column_value` | 3.176 |
| Registros com data biográfica separada | 2.175 |
| Remissões textuais `vide` | 78 |
| Registros com intervalos de tomos sem coluna | 29 |
| Registros com localizador incerto | 43 |
| Owners com números biográficos não segmentados | 27 |
| Ocorrências repetidas literalmente, sinalizadas | 30 |
| Linhas recuperadas de cabeçalho mal classificado | 9 |
| Caracteres em resíduos do parser | 4.341 |

As categorias se sobrepõem. Os resíduos incluem cabeçalhos e a nota editorial;
esta contagem não mede recall do impresso. **2.417 não é número certificado de
autores únicos.**

A comparação visual de 102 encontrou um problema de fonte importante: o
fac-símile tem duas colunas, enquanto o OCR apresenta quatro blocos que
repetem parte da sequência Alexander–Alphonsus. Há duplicações com variações
ortográficas, além das repetições literais sinalizadas. O experimento mantém
essas ocorrências com suas fontes. Uma correção do OCR e nova execução
reconstituirá o resultado sem override de registros individuais. Não se
corrigiu o OCR nem se consultou inferência nesta tarefa.

Permanecem residuais romanos corrompidos, tomos isolados sem coluna e certas
notações de prefácio. Variações como `CXL1` não são automaticamente convertidas
em CXLI. A gramática não interpreta datas de narrativas históricas como tomos
nem aplica a nota deste índice a PL219–PL221. A série cronológica imediatamente
seguinte exige outra gramática: número antes do travessão é ano e após é
coluna, com tomo herdado de cabeçalhos TOM.

## Reconstrução e futura localização

```bash
.venv/bin/python -m pytest -q tests/test_pl_corpus_index_grammar.py
.venv/bin/python scripts/recover_reviewed_index_sections.py \
  --plan docs/fixtures/index_rebuild/pl_corpus_index_sections.json \
  --workers 20 --out data/index_catalog/pl218_authors_rebuild_NEW
```

O executor utiliza o router `pl_corpus`. Integração aditiva e localização são
etapas independentes do parser. Para os átomos utilizáveis, um localizador
pode consultar os mapas existentes por `(target_volume, column_value)`,
manter todos os arquivos candidatos e conservar o span do índice como
evidência. Não deve usar a data biográfica, o volume físico PL218 ou a posição
vertical como paginação de destino. Ranges sem coluna e vide devem manter
suas relações editoriais, sem produzir artificialmente uma página precisa.

## Localizador pelo cache de cabeçalhos

Implementação adicional: `tools/indexing/pl_corpus_author_targets.py`.
Testes: `tests/test_pl_corpus_author_targets.py`.

`build_map(root, entries=None)` lê **somente leitura**
`data/editorial_page_estimator.db`, tabela `file_observation_cache`. Usa pares,
números isolados e texto literal de cabeçalhos para enumerar candidatos por
tomo/coluna. Sem `entries`, a medição local percorreu 166.187 observações PL em
4,53 segundos, com pico de memória de aproximadamente 182 MiB; o mapa tem
232.315 chaves e não armazena OCR de corpo inteiro. Com `entries`, guarda
somente as chaves solicitadas. Isso é leitura do cache, não nova varredura dos
166 mil arquivos OCR.

`locate(entry, mapping)` aceita apenas a seção
`PL218:index-iii-alphabetic-authors`. Antes de oferecer cada arquivo, abre seu
OCR atual e confirma o algarismo em bloco de cabeçalho, registrando offsets e
texto literal. Consulta corpo não confirma cabeçalho. Mudanças de hash não
bloqueiam o resultado; número antigo que não aparece mais no cabeçalho atual
não sustenta o vínculo. Arquivos duplicados e múltiplos destinos são mantidos.
Pares previamente reconhecidos têm prioridade maior que coincidência isolada.
`diagnose` separa ausência de número no cache, fonte removida/cabeçalho alterado,
intervalo de tomos sem coluna, romano incerto e remissão textual.

O cache é um derivado regenerável, não verdade-terreno e não um artefato de
campanha antiga obrigatório. Se estiver ausente, há erro explícito. Pode ser
reconstruído, por volume, com o script já existente:

```bash
.venv/bin/python scripts/estimate_editorial_pages.py \
  --volume-id PL178 --source-root teste/PL178/text \
  --db data/editorial_page_estimator.db \
  --output /tmp/PL178_editorial_pages.json
```

Esse comando é uma etapa explícita de geração/atualização do **cache derivado**;
o localizador não o executa nem escreve no cache. Para reconstruir todo o
cache PL, o mesmo comando pode ser chamado para cada diretório PL existente.
Não usar `--no-cache` nessa reconstrução: a opção desativa o salvamento das
observações. O estimador invalida observações por versão, tamanho e mtime.

Limitação: a enumeração pode não descobrir um novo cabeçalho ou arquivo criado
após o cache. Atualizar o cache daquele volume resolve essa situação; o
localizador não faz uma varredura global oculta. Não há propagação de colunas
entre vizinhos nem tradução de romanos incertos nesta primeira integração.
Candidatos sustentados apenas por cabeçalho não equivalem a confirmação
semântica da identidade do autor ou do trecho.

### Regressão de fragmentos numéricos no cabeçalho (localizador v2)

A revisão encontrou uma falsa coincidência concreta para `Abælardus ...
CLXXVIII, 9`: o OCR de PL178, arquivo físico 462, traz `9:9 EXPOSITIO ... 910`.
O `9:9` é um numeral corrompido e não duas ocorrências independentes de coluna
9. A versão 2 rejeita fragmentos ligados por pontuação numérica interna
(`9:9`, `9.9`, `9,9`, `9/9`) tanto na enumeração do cache quanto na validação
do OCR atual. Não corrige automaticamente o texto para 909.

O score de par também passou a exigir colunas ímpar/par consecutivas no OCR
atual, como 9/10. Um par arbitrário do cache, como 9/910, não recebe prioridade
de sequência. Há regressões sintéticas para fonte/cache divergentes e uma
regressão contra o arquivo real PL178/462. A combinação soma nove testes do
localizador e treze da gramática.

A referência PL178 coluna 9 fica pendente nesta camada. O fac-símile
`teste/PL178/images/PL178-012.png` mostra a abertura PROLEGOMENA sem coluna
impressa, e os primeiros cabeçalhos no cache também têm numerais corrompidos.
A hipótese de localização pela abertura ou sequência deverá ter evidência
própria; não foi inserida como correção manual nem como exceção oculta.

### Atualização v3: sequência local de cabeçalhos

A camada subsequente usa duas âncoras atuais concordantes para recuperar
colunas omitidas/corrompidas, preservando incerteza e interrompendo a propagação
em reinícios de numeração. Incorporou 443 registros antes sem destino; a
referência de Abælardus continua pendente por falta de âncoras suficientes.
Regras, reprodução e exceção visual documentada:
[pl_corpus_neighbor_targets.md](pl_corpus_neighbor_targets.md).
