# Recuperação regional de entradas — PL058/566 e 611

Experimento mecânico de 2026-11-06, separado dos bancos originais. Resultado vigente:
`data/index_entry_parser/pl058_boundary_entries_002/`. A rodada001 é intermediária,
não cumulativa. Não houve chamada de inferência, localização de destino, correção
do OCR ou promoção automática.

## Fontes e limites conferidos

Os fac-símiles `teste/PL058/images/PL058-566.png` e `PL058-611.png` foram abertos
integralmente. O perfil
[`pl058_boundary_entry_recovery_v1.json`](../../../data/pl058_boundary_entry_recovery_v1.json)
conserva os nomes OCR exatos, hashes da leitura examinada e das imagens, limites
literais e tipos de bloco admitidos. Os sufixos identificam arquivos físicos,
nunca paginação editorial citada.

- **566:** o índice de Victor começa abaixo da cronologia e do aviso sobre55–64.
  Selecionamos de `A / Aba, seu Abba urbs, 260.` até
  `Adrumetum urbs, 59, 107, 147, 155, 159. Dicitur Sissa`, nos dois blocos de texto
  principal, incluindo o bloco `script="misto"`. Cronologia, aviso e rodapé ficam
  fora da região de entradas.
- **611:** nove entradas do índice de Gennadius aparecem acima do título interno
  `ORDO RERUM`. O OCR as colocou dentro de `cabecalho`, junto ao cabeçalho corrido.
  Selecionamos exclusivamente de `Victor PP., 188.` a `Zwinglius notatur, 172.`.
  O cabeçalho corrido e o catálogo de obras abaixo não entram na extração.

O override é local e documentado: não se passou a interpretar todos os cabeçalhos
como índices. O survey `global_targets_001/volumes/PL058/groups.jsonl` contém
**zero grupos** para cada uma dessas duas fontes. Isso comprova ausência no snapshot
comparado, não ausência em todas as execuções históricas.

## Resultado

| Arquivo | Unidades candidatas | Grupos literais de referências | Remissões |
|---|---:|---:|---:|
|566|68|71|7|
|611|9|9|0|
|Total|77|80|7|

Uma unidade é uma linha OCR candidata, eventualmente com mais de uma cláusula.
Não é necessariamente um lema independente. Os grupos não são referências
materiais já resolvidas; listas e `ibid.` continuam literais. Unidades mistas
preservam separadamente referências e remissões, sem dupla contagem de entradas.

Em611 foram recuperados VictorPP., Vigilius martyr, VigiliusPP., Vincentius
Lirinensis, Walafridus Strabo, Zacharias propheta, Zonaras, ZosimusPP. e Zwinglius.
A lista de Vigilius martyr atravessa duas linhas até118, sem criar uma entrada
numérica órfã. A junção exige vírgula final, grupo anterior reconhecido e linha
seguinte exclusivamente numérica no mesmo bloco, sem linha em branco intermediária.

O parser reaproveita a gramática de grupos/cláusulas do experimento regional,
com uma regra local para listas numéricas terminais após `?`. Assim, `An Ajutor?
260.` e `Absalon, an episc. Bamaccoræ? 121, 122.` conservam a pergunta no proprietário
e os números em seus próprios spans. A regra não interpreta a resposta à pergunta.

`Abbas...96. Sacris debet initiari, ibid.` conserva duas cláusulas e a dependência
de contexto, sem substituir `ibid.` por96. `Vid.`/`Vide` são remissões e não
destinos materiais.

## Conservação e pendências

Nas regiões escolhidas, **2.424 caracteres não brancos** pertencem às unidades e
dois às letras de agrupamento A/Z. Não houve sobreposição ou caractere conhecido
sem categoria. Isso é conservação do OCR disponível, **não recall do impresso**
nem prova de interpretação completa: os spans das unidades também preservam
trechos ainda não interpretados.

Há dois trechos finais explicitamente marcados em `trailing_fragment`:

- `S.` após a linha de Adjutor, cuja função/contexto não foi inferida;
- `Dicitur Sissa` em Adrumetum, cuja continuação permanece aberta na fronteira.

A hierarquia de subentradas também permanece pendente. Grafias e algarismos foram
mantidos como no OCR. Na conferência dirigida de566, a linha de
`Abbir Germanicianæ...` mostra divergência entre leitura OCR e impresso nos
algarismos; isso impede tratar a transcrição como gold. Essa recuperação não
corrige tais leituras e não pressupõe que outras estejam todas corretas.
O conflito foi registrado com ID, span, hashes e ação `review_source_before_linking`
em `visual_review.json` da rodada002. Essa conferência manual é evidência separada;
o script não a renova automaticamente após uma correção da fonte.

## Implementação e reexecução

```bash
python scripts/recover_bounded_index_entries.py \
  --out data/index_entry_parser/pl058_boundary_entries_replay_003
```

Parâmetros opcionais: `--profile`, `--root`, `--survey`. O diretório de saída deve
ser novo. Após corrigir OCR, os limites são reencontrados por literal único e
`review.ocr_changed` sinaliza mudança da fonte. Limites ausentes/repetidos,
imagem alterada ou identidade física incompatível interrompem a execução.
Não há atualização cega de provas visuais nem reutilização de spans antigos.

Saídas:

- `experiment.sqlite`: SQLite WAL usando o schema experimental existente
  (`runs`, `run_pages`, `tasks`, `candidates`), uma linha de candidato por unidade;
- `pages.json`: regiões, entradas, remissões, fragmentos e conservação;
- `entries.jsonl` e `residuals.jsonl`: exportação literal com spans/hashes;
- `manifest.json`: perfil, hashes de código/dependências e snapshot de comparação;
- `summary.json`: contagens e comparação com os grupos anteriores.

Reutilizados: leitor de blocos OCR, `source_span`, gramática de cláusulas,
normalização apenas para exibição, comparação literal, fingerprints e armazenamento
experimental. O parser genérico e os resolvedores de produção não foram alterados.
Todos os candidatos mantêm `verified=false` e `import_ready=false`.

Validação desta rodada: **75 testes passaram**. Uma conferência adicional dos
77 spans de unidades,80 grupos e sete remissões não encontrou divergências com os
literais de origem (`evidence_checks.json`). Não se trata de validação semântica.

Testes:

```bash
.venv/bin/python -m pytest -q \
  tests/test_bounded_index_recovery.py \
  tests/test_entry_parser_literal_rows.py \
  tests/test_index_entry_parser_experiment.py \
  tests/test_entry_parser_bulk.py
```

Etapa seguinte executada: [conciliação e aplicação dos mapas por seção](pl058_recovered_section_links.md).
As77 unidades foram preservadas em suplemento relacional, com os conflitos bloqueados.

Procedimento para novas recuperações: reconciliar as ocorrências com a seleção experimental consolidada
por fonte e spans, mantendo a fronteira das duas seções e os conflitos de leitura.
Só então gerar um novo survey para comparar os grupos recuperados com os mapas
específicos de Victor e Gennadius. Não concatenar arquivos JSONL ao snapshot antigo
nem vincular todos os números ao mesmo namespace.
