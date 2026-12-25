# Alternativas de leitura OCR e ranking lexical

CLI: `scripts/recover_ocr_confusion_candidates.py`.
Implementação: `tools/indexing/ocr_confusion_recovery.py` e
`tools/indexing/lexical_candidate_policy.py`.

## Escopo

Experimento para recuperar **arquivos OCR de páginas**, preservando hipóteses
concorrentes. Não corrige OCR, não promove links no catálogo consolidado e não
modifica os bancos fonte. O histórico `ocr_versions.db` é aberto readonly.
Não há inferência paga, embeddings ou avaliação semântica automática.

A entrada é `results.jsonl` da auditoria lexical delimitada. A campanha original
contém 634 registros sem destino, 60 comparações já vinculadas e três exemplos
dirigidos de PG043/PL167. Os últimos não são referência humana independente.

## Resultado da campanha 20261107_001

Analisados os 697 registros. Foram catalogadas 39 regras direcionais numéricas;
nem todas possuem apoio suficiente fora da página consultada para gerar hipóteses.
Em PL167, `3 → 5` aparece em 18 itens/12 páginas e `5 → 3` em 18 itens/11 páginas;
`1 → 4` em seis itens/seis páginas. Frequência não define a leitura correta.

Entre os **634 registros originalmente sem destino**:

| Medida | Antes | Depois |
| --- | ---: | ---: |
| Com algum conjunto de arquivos candidatos | 461 | 576 |
| Com alguma correspondência lexical | 337 | 401 |
| Frase inteira exata/normalizada/fuzzy | 45 | 45 |
| Somente correspondência parcial | 292 | 356 |

Dos 124 registros com faixa mas sem correspondência, **31** passaram a ter
evidência parcial; 93 continuam sem pista lexical. Outros 33 ganhos lexicais
vieram de registros antes sem faixa. O ganho de 64 não é confirmação de destinos.
As 115 novas delimitações e os 64 ganhos lexicais se sobrepõem: não somar.

A união de candidatos passou a ter mediana de sete arquivos e máximo de vinte
por registro pendente com faixa. Foram acrescentados 2.128 pares item–arquivo
nesse grupo. Nenhum arquivo anterior foi descartado nem seu antigo primeiro
candidato saiu do top 20. Os sete destinos dos casos de desenvolvimento mantiveram
as posições anteriores: seis em primeiro e um em terceiro.

O banco desta campanha contém 4.283 pares item–arquivo e 624 arquivos distintos,
incluindo comparações já vinculadas. A verificação conferiu 1.815 spans contra
seus textos brutos correspondentes e consultou 304 versões históricas; o SQLite
passou em `quick_check`. Isso verifica proveniência e integridade, não precisão
editorial. Os 57 testes focados passaram. A amostra de revisão tem 20 registros
e nenhum coincide com os casos visuais conhecidos.

Há 89 pares item–arquivo cujo melhor indício usa a hipótese de união de palavra
hifenizada. Na análise lexical dos 697 registros, 478 pares apresentam mudança
na ordem dos termos encontrados, 133 têm todos os termos informativos e 65 têm
negação da consulta ausente do trecho. Essas contagens se sobrepõem e não são
contagens de destinos corretos. A negação pode estar fora da janela do trecho.

Exemplo da necessidade de separar as camadas: `Mundus significat quomodo`
encontra `mundus per equum, diabolus per ascensorem significatur`. Há termos
relacionados e possível variação flexional, mas a associação editorial ainda
precisa ser conferida. A busca não declara que a passagem é o destino certo.

## Classificação e tabela de confusões

Cada divergência alinhada entre versões é classificada por operações:
substituição, inserção, omissão, transposição, fusão/divisão de palavras e
mudanças de vários tokens. Números dentro do proprietário textual recebem uma
sinalização separada de possível segmentação. Uma ocorrência pode ter mais de
uma causa; as contagens por categoria não são disjuntas.

`confusions.json` registra regras numéricas direcionais e seus exemplos, com
item, fonte, modelo, versão histórica, spans e leituras. `divergences.jsonl`
preserva os alinhamentos e a classificação lexical também. São divergências,
não uma tabela de correções certificadas. Não se presume que a versão antiga
ou a leitura mais frequente seja correta.

Só listas numéricas simples, de mesmo comprimento, produzem regras numéricas.
Cada par deve diferir por uma edição de caractere ou transposição adjacente.
Não se convertem capítulos, intervalos, abreviações e listas de comprimentos
diferentes por essa gramática. Os casos permanecem na classificação.

## Geração de alternativas e controle da expansão

- Regras restritas ao mesmo perfil editorial.
- Ao aplicar uma regra, excluir todos os exemplos da página do item consultado.
- Exigir apoio de dois itens distintos restantes; várias versões do mesmo item
  não multiplicam esse apoio. Ainda podem compartilhar um erro sistemático.
- Mudar um único trecho do número por hipótese; não encadear reparos.
- Aceitar somente números positivos, sem zero à esquerda e dentro da numeração
  declarada da seção.
- No máximo três leituras alternativas com faixa disponível por número original;
  no máximo seis arquivos por faixa. Listas longas podem produzir uniões maiores.
- Preservar arquivos anteriores e registrar cada faixa separadamente. Uma
  alternativa `210 → 240` não cria uma janela contínua de 210 a 240.
- Não expandir numericamente registros já com frase exata, normalizada ou fuzzy.

O limite de alternativas e a frequência de apoio são controles de custo, não
probabilidades de acerto. Cada arquivo adicional inclui as propostas numéricas
que o justificam e evidência lexical, quando encontrada.

Também se testa a união de letra + hífen + quebra de linha + letra, tanto no
verbete quanto no destino. A busca mantém o texto bruto, o texto unido e um mapa
de offsets. Isso é uma hipótese de hifenização, não uma alteração do documento.
Hífens no meio da linha e intervalos numéricos não são removidos.

## Frases, ordem das palavras e stopwords

O buscador preserva buscas de frase inteira e fuzzy. A busca parcial existente
aceita termos informativos em qualquer ordem em até 32 tokens. O ranking sobre
as evidências salvas explicita quais termos aparecem e se a ordem mudou.

A tabela editável `docs/fixtures/index_lexical_stopwords.json` separa latim,
grego, abreviações editoriais e negações protegidas. No ranking, stopwords pesam
0,1 e os demais termos pesam 1. Não se retiram palavras do OCR ou de consultas
exatas. Palavras temáticas como `deus` não são stopwords dessa nova tabela.

As negações são comparadas e suas ausências/diferenças sinalizadas. Um conjunto
de palavras em comum não prova equivalência semântica. Termos distintos não
podem reutilizar a mesma ocorrência do destino. Similaridade permite até duas
edições, com limite mínimo de tamanho e mesmo alfabeto; não há lematização geral
do latim/grego nem tradução entre os dois idiomas.

A nova tabela atua na **reordenação de evidências já encontradas**. A enumeração
lexical continua usando a lista e os limites do matcher anterior. Portanto,
mudar a tabela pode alterar posições, mas não encontra por si só uma passagem
que o matcher anterior descartou. Esse limite fica explícito para comparar
alterações futuras sem confundir ganho de ranking e ganho de recuperação.

## Reprodução

```bash
python scripts/recover_ocr_confusion_candidates.py \
  --input data/index_catalog/bounded_lexical_20261107_003/results.jsonl \
  --plan docs/fixtures/scoped_body_numbering.json \
  --versions-db data/ocr_versions.db --max-versions 5 \
  --min-support 2 --max-alternatives 3 --max-pages 6 --seed 711 \
  --out data/index_catalog/ocr_confusion_nova_execucao
```

Saídas: `audit.sqlite` com WAL, `results.jsonl`, `candidates.csv`,
`confusions.json`, `divergences.jsonl`, `summary.json`, `report.md` e
`review_sample.json`. A geração principal exige uma pasta nova para não misturar
resultados parciais. O SQLite recebe resultados progressivamente; não há retomada
automática da geração. Não se fazem cópias de bancos fonte.

Reordenar os resultados salvos após editar a tabela, sem consultar novamente
OCR/histórico:

```bash
python scripts/recover_ocr_confusion_candidates.py --report-only \
  --stopwords docs/fixtures/index_lexical_stopwords.json \
  --out data/index_catalog/ocr_confusion_20261107_001
```

Se o OCR original mudar, primeiro regenerar a auditoria de entrada conforme
`docs/indices/recuperacao/bounded_index_lexical.md`. Spans localmente deslocados podem ser recuperados
por citações intactas; campos alterados são sinalizados para atualização da
entrada. Não interpretar resultados antigos como avaliação do OCR corrigido.

## Avaliação

Comparação por coorte e estado anterior: arquivos acrescentados, recuperação de
faixas, novas correspondências, quantidade de candidatos e antigo primeiro
arquivo deslocado para fora do top 20. Nenhuma dessas métricas é precisão real.

`review_sample.json` sorteia até cinco itens de cada estado anterior relevante,
com seed fixa e seleção independente do sucesso da nova regra, excluindo os
casos visuais conhecidos de desenvolvimento e os três exemplos dirigidos. Os campos
`human_reviewed`, `complete_gold` e `gold_files` começam vazios/falsos.
Preencher todos os arquivos comprovados de cada referência, preservando destinos
múltiplos. Somente registros explicitamente revisados e com ouro completo entram
nas métricas:

```bash
python scripts/recover_ocr_confusion_candidates.py --report-only \
  --labels caminho/da/amostra_revisada.json \
  --out data/index_catalog/ocr_confusion_20261107_001
```

Calcula Recall@5/10/20, Precision@5/10/20, MRR e cobertura do conjunto completo,
antes/depois. Precision@K usa K como denominador mesmo se houver menos resultados.
Ausência de ouro revisado aparece como `awaiting_independent_review`, sem impedir
o uso dos candidatos. Os sete exemplos visuais anteriores são comparados apenas
como casos de desenvolvimento, explicitamente separados da avaliação independente.
