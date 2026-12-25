# Mapas de numeração por seção — campanha de 2026-11-06

Continuação da [revisão dos próximos alvos](../../historico/2026/recuperacao/index_link_next_steps_review.md).
Três investigações paralelas estudaram numeração interna latina, notas na PL e
paginação por fascículo na PO. Os scripts geram experimentos independentes; não
alteram OCR, bancos de origem nem resolvedores de produção.

## O que constitui um mapa

O vínculo tem duas partes: uma região de índice, com sua convenção editorial,
e uma série de marcadores nos arquivos de destino. Número igual no cabeçalho
de outro namespace não constitui evidência suficiente. Uma página pode conter
mais de uma região ou série. O cabeçalho corrente `ORDO RERUM` também não autoriza
descartar automaticamente a continuação de um índice no topo da página.

Para números inseridos no corpo, conservamos a janela do marcador N até o
marcador N+1, incluindo o arquivo que contém este último. Isso evita perder a
continuação antes dele. Para páginas de fascículo explicitamente numeradas no
cabeçalho, o mapa usa os arquivos com o marcador correspondente. Não há
interpolação de paginação editorial a partir dos sufixos dos arquivos.

Os resultados mantêm separadas a interpretação do namespace, a evidência do
marcador, a completude da janela, a associação ao verbete e a validação semântica.
Um mapa candidato não certifica automaticamente a segmentação do índice.

## Investigações e reexecução

- [PG109 e regressão PG148](internal_section_map_experiment.md): números grandes
  no texto latino paralelo, distintos dos capítulos, cabeçalhos Migne e `[P. N]`
  gregos. O piloto é limitado aos números 369–472 de PG109.
- [PL058](../../historico/2026/pl/pl_section_map_experiment.md): índice de Gennadius e série das notas.
  O perfil preserva fronteiras internas, âncoras visuais e marcadores ausentes.
- [PO015, PO016 e PO022](../../historico/2026/po/po_section_map_experiment.md): mapas por fascículo e
  extração conservadora da coluna direita de referências materiais. PO015
  distingue página e linha; PO016 permanece com namespace contextual, sem aviso
  explícito equivalente aos outros dois volumes.

Cada documento contém o comando completo e as fontes da interpretação. Use um
diretório de saída novo ao reexecutar. Uma correção do OCR de destino exige
reconstruir o mapa; uma correção do OCR do índice exige também renovar sua
extração. Evidências editoriais alteradas pedem revisão do perfil. Não atualizar
hashes de perfis cegamente apenas para contornar essa verificação.

## Resultados dos pilotos

| População delimitada | Ocorrências examinadas | Com conjunto candidato delimitado | Limitação principal |
|---|---:|---:|---|
| PG109, números 369–472 | 523 | 454 | 69 sem janela completa; sete marcadores omitidos no OCR e limite externo do piloto |
| PL058, índice de Gennadius | 1.946 | 769 | Apenas 107 usam uma das seis janelas com ambos os limites conferidos visualmente |
| PO015, índice bíblico | 314 | 245 | Página/linha separadas; 69 ocorrências sem marcador apoiado |
| PO016, índice bíblico | 193 | 186 | Convenção contextual; sete ocorrências sem mapa completo |
| PO022, índice bíblico | 149 | 138 | Onze ocorrências sem mapa completo; livro/capítulo herdados ainda não reconstruídos |

Os denominadores são ocorrências numéricas ou materiais, não verbetes únicos.
Na PL058, 280 ocorrências estão fora da faixa numérica do piloto; as demais
pendências distinguem ambiguidade, falta de limite e marcador conhecido ausente.
As 38 janelas de PL058 sem ambos os limites visuais continuam probes diagnósticos,
pois as notas também contêm números de páginas, capítulos e fólios citados.

Em PG109, das 454 ocorrências delimitadas, 60 não tinham candidato anterior e
394 apontam para conjuntos disjuntos dos cabeçalhos anteriormente encontrados.
Isso registra a mudança de namespace, sem declarar automaticamente corretas as
atribuições aos verbetes. São 226 janelas de um arquivo e 228 de dois arquivos.

Na PO foram lidos 376 arquivos de destino. As 639 linhas pontilhadas reconhecidas
produziram 656 ocorrências materiais: 569 com mapa completo e 87 pendentes.
Dos 251 números solicitados nos três namespaces, 227 têm arquivo único e 24
não têm marcador apoiado. Linhas não pontilhadas e conteúdo ausente no OCR não
integram esse denominador; não se trata de recall de extração.

Artefatos finais:

- `data/index_entry_parser/section_maps_internal_001/run_003/`;
- `data/index_entry_parser/section_maps_pl_003/`;
- `data/index_entry_parser/section_maps_po_001/`.

Uma verificação adicional do coordenador conferiu hashes de **494 fontes OCR
distintas** e **1.070 spans literais** nos resultados, sem divergências. Registro
em `data/index_entry_parser/section_maps_review_001/evidence_checks.json`.
Essa verificação é de integridade das evidências, não de interpretação editorial.

Validação conjunta: **66 testes passaram**, cobrindo os três experimentos,
o localizador reutilizado, marcadores de rodapé, revisão de vínculos, survey
global, comparação bíblica e auditoria de cabeçalhos. Nenhuma chamada de
inferência foi necessária.

```bash
.venv/bin/python -m pytest -q \
  tests/test_internal_section_map_experiment.py \
  tests/test_pl_section_map_experiment.py \
  tests/test_po_section_map_experiment.py \
  tests/test_parser_target_experiment.py \
  tests/test_footer_marker_experiment.py \
  tests/test_link_next_steps_review.py \
  tests/test_global_target_survey.py \
  tests/test_scripture_comparison.py \
  tests/test_header_target_audit.py
```

## Conferência independente do coordenador

Evidências em
`data/index_entry_parser/section_maps_review_001/visual_review.json`:

- **PL058/604:** o aviso impresso termina em coluna **1054**, enquanto o OCR
  examinado lê `1034`. Ambas as leituras permanecem documentadas.
- **PL058/611:** nove entradas finais do índice aparecem acima do título
  `ORDO RERUM`. A região precisa terminar dentro do arquivo.
- **PG109/222–223:** sorteio com seed 1091 entre as janelas de dois arquivos do
  piloto escolheu o número **419**. O marcador está no texto latino de 222;
  o trecho continua no topo de 223 antes de 420. O número 29 que acompanha 420
  é de parágrafo; os números `[P. N]` gregos pertencem a outra série.

Esse controle não foi utilizado como âncora de construção do mapa. É uma
verificação pequena, não uma estimativa de precisão global.

## Próxima ampliação

### Segunda rodada: PG033, PL031 e Victor em PL058

As três investigações foram concluídas em paralelo, com perfis reproduzíveis e
**32 fac-símiles examinados** (12 PG033, 6 PL031, 14 PL058). São verificações
dirigidas, incluindo um pequeno sorteio em PG033; não medem precisão global.

| Piloto | População disponível | Com janela candidata | Ressalva |
|---|---:|---:|---|
| [PG033, texto beneditino](../../historico/2026/pg/pg033_section_numbering_analysis.md) | 670 | 279 | 391 pendentes; ganho de36 com texto principal misto explicitamente autorizado |
| [PL031, Orosius207–210](../../historico/2026/pl/pl031_section_numbering_analysis.md) | 2.532 | 17 | 2.515 fora da faixa; uma das17 tem conflito OCR/impresso registrado |
| [PL058, Victor](../../historico/2026/pl/pl058_victor_numbering_analysis.md) | 5.540 | 780 | 768 das780 permanecem ambíguas pela duplicação editorial55–64 |

PG033 continua no arquivo869, antes de `ORDO RERUM`; romano após arábico também
pode indicar parágrafo local, como `304,VII`, não necessariamente paginação das
dissertações. Em PL031, as imagens confirmaram ordem editorial430→429. Em PL058,
os avisos explicam a duplicação55–64 e as notas61–90 deslocadas sob o texto.
Essas convenções estão transcritas e vinculadas às fontes nos documentos acima.

Melhorias compartilhadas: seleção explícita dos scripts OCR de texto principal;
coleta de N+1 como fronteira do último número solicitado; ordem editorial explícita
com provas de cabeçalhos/imagens. O novo comando
`scripts/experiment_pl058_victor_maps.py` compõe quatro perfis e consolida as
ocorrências sem somar ramificações duplicadas, preservando fontes obsoletas como
bloqueadas. Nenhuma destas mudanças altera os resolvedores de produção.

Resultados vigentes desta rodada:

- `data/index_entry_parser/section_maps_pg033_001/map_003/`;
- `data/index_entry_parser/section_maps_pl031_001/`;
- `data/index_entry_parser/section_maps_pl058_victor_001/final_v2/`.

**77 testes passaram** na suíte conjunta acima acrescida de
`tests/test_pl058_victor_campaign.py`. A comparação dos pilotos anteriores de
PL058/Gennadius, PG109 e PG148 encontrou **zero mudanças de status ou arquivos**
em198 números solicitados. Registro em
`data/index_entry_parser/section_maps_review_001/regression_v2.json`.
Isso verifica regressões conhecidas, sem certificar todos os vínculos novos.

Próximo alvo mecânico: fronteiras finais explícitas de seção onde não existe N+1
da mesma série (Notitia60 e Admonitio64), ampliação da ordem editorial de Orosius
e incorporação das páginas de índice já presentes no OCR mas ausentes do survey.
Omissões do OCR permanecem documentadas em fila separada.

### Escopo posterior

Conciliação suplementar concluída em
[`pl058_reconciled_links_002`](../../historico/2026/pl/pl058_recovered_section_links.md):77 unidades e80
grupos preservados, sem sobreposição com a seleção anterior. Dos123 números
elegíveis, cinco recebem janelas com limites conferidos e18 recebem alternativas
na faixa duplicada de Victor;13 ficam apenas como diagnóstico por sequência.
Conflitos de fonte e `ibid.` não são expandidos. As estatísticas globais permanecem
inalteradas; o SQLite gerado contém somente este suplemento de duas páginas.

Recuperação posterior: [PL058/566 e611](../../historico/2026/pl/pl058_boundary_entry_recovery.md) agora têm
**77 unidades candidatas**,80 grupos literais de referências e sete remissões em
experimento SQLite WAL separado. Ambas as fontes tinham zero grupos no survey
comparado. Limites foram conferidos nos fac-símiles; continuações e divergências
do OCR permanecem explícitas. Resultado `pl058_boundary_entries_002`, sem alterar
os denominadores dos mapas abaixo nem incorporar os candidatos automaticamente.

Atualização — limites finais de Victor implementados em `pl-section-map-v3`:
Notitia60→142 e Admonitio64→138–139. A campanha passou de780 para **872 ocorrências
com janela candidata**, ganho de92 na mesma população de5.540 (76 do número60,
16 do64), sem perdas. Todas as860 ocorrências55–64 permanecem ambíguas. As duas
novas janelas elevam o total de12 para14; o marcador N+1 não é sintetizado.

Resultado: `data/index_entry_parser/section_maps_pl058_victor_001/section_ends_v3_final/`.
`comparison.json` registra a comparação por ocorrência; `evidence_checks.json`
confere12 fontes de destino,31 spans e a conservação das janelas anteriores.
Os93 números de Gennadius e os quatro de Orosius também mantiveram seus estados
e arquivos. **87 testes passaram** na suíte conjunta. As imagens139/142 foram
conferidas novamente; as provas estão nos perfis Admonitio/Notitia `v2`.
Comandos e contrato em [PL058/Victor](../../historico/2026/pl/pl058_victor_numbering_analysis.md).

Primeiro completar as lacunas dos mapas já delimitados, preservando os números
sem fronteira como pendentes. Depois ampliar as séries internas de PG109/PG148
e estudar separadamente as outras seções de PL058, PL031 e PG033. PL218 exige
interpretar o tomo antes da coluna e não deve receber o mapa de um único volume.

As contagens de ocorrências destes pilotos não devem ser somadas às estatísticas
globais como novos vínculos resolvidos: há sobreposição com extrações anteriores,
populações diferentes e estados de qualidade distintos. O próximo levantamento
global precisará comparar os mesmos IDs e fontes antes/depois, incorporando
apenas mapas cujo escopo esteja explicitamente documentado.
