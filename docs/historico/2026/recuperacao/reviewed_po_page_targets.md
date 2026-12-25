# Destinos das novas seções PO: mapas mecânicos por fascículo

Implementação: `tools/indexing/reviewed_po_page_targets.py`, versão
`reviewed-po-page-targets-v2`. Configuração portátil com limites e citações de
rosto: `docs/fixtures/index_rebuild/reviewed_po_target_scopes.json`.
API: `build_map(root_do_repositorio)` e `locate(metadata_json_decodificado, mapa)`.
Nenhuma conexão de banco ou inferência na implementação. O executor principal
pode salvar o mapa JSON e incorporar a lista de candidatos em staging.

## Paginações distinguidas

| Família | Corpo físico lido | Número utilizado |
|---|---|---|
| Mártires persas PO002 | 413–567 | Geral, 403–557 |
| Mártires PO007 | 13–97 | Entre colchetes, 3–87 |
| São Lucas PO011 | 151–293 | Entre colchetes, 1–143 |
| Isaac PO011 | 307–395 | Entre colchetes, 1–89 |
| Ammonas PO011 | 399–495 | Geral, 391–487 |
| Ammonii PO010, citado no índice de PO011 | 581–631 | Entre colchetes, 15–65 |
| Sargis, primeira assembleia PO003 | 559–655 | Entre colchetes, 1–97 |
| Sargis, continuação PO013 | 13–105 | Entre colchetes, 103–195 |
| Documentos nestorianos PO013 | 123–332 | Entre colchetes, 1–210 |
| Plérophories PO008 | 13–193 | Geral, 3–183 |

Os índices de PO013 citam a sequência de Sargis que atravessa dois volumes.
Não se deve procurar, por exemplo, a página 18 na sequência física inicial de
PO013: o candidato é PO003/576. A remissão está documentada em PO013/15;
o rosto correspondente foi localizado em PO003/559. Analogamente, o aviso de
PO011/501 remete explicitamente a *Ammonii epistolae*, tomo X, [15]–[65].
As citações de títulos e os avisos lidos na extração acompanham cada candidato.

## Algoritmo

1. Ler somente os intervalos declarados, localizar o arquivo por número físico
   usando `page_files`, sem inventar seu UUID/caminho.
2. Extrair números dos blocos `cabecalho`, separando paginação entre colchetes e
   paginação geral nas extremidades do cabeçalho. Guardar spans literais.
3. Apoiar cada âncora em outra situada até quatro arquivos adiante/atrás, com
   o mesmo incremento editorial e físico. Números sem colchetes podem recuperar
   colchetes perdidos somente quando apoiados em uma âncora que os preserva.
4. Localizar diretamente o número pedido. Se o OCR omitiu o cabeçalho, interpolar
   entre duas âncoras concordantes, cada uma a no máximo cinco páginas.
5. Nas extremidades, permitir continuação curta de até três arquivos, apoiada
   em duas âncoras, apenas se o arquivo de destino tem texto principal/tabela.
   Esse caso recebe score menor e sinalização de extrapolação.
6. Interpretar exclusivamente `reference_raw`, nunca números de capítulos,
   versículos bíblicos, lemas ou cotas de manuscritos. Subscritos e campos de
   linha permanecem qualificadores; a localização prioritária é o arquivo.
7. Preservar faixas abreviadas (`431-2` → 431–432), faixas de páginas extensas
   comprovadas pelo layout e páginas com nota. Uma sequência `393 n. 1, 409 n. 1`
   não é página 1, linha 409: tokens iniciados no número da nota são descartados
   **na interpretação do destino**, preservando a extração original.
8. Quando a tipografia da PO008 foi achatada, guardar uma leitura principal de
   página/linha e a leitura alternativa de lista de páginas com score limitado
   a 0,56 e flag. `23,116,151` não perde a hipótese de página 116. Essas alternativas
   são candidatas para busca e não uma certificação de que linhas sejam páginas.

Scores são ordenações heurísticas (não probabilidades): cabeçalho apoiado 0,94;
interpolação 0,82; continuação curta 0,70; número isolado 0,58; leitura alternativa
0,56 no máximo. Há proveniência de cada interpretação, âncoras, aviso de edição,
volume de destino e incertezas. Mais de uma referência ao mesmo arquivo gera um
link com várias evidências. OCR corrigido é relido; hashes registram a fonte
atual e não bloqueiam uma versão melhor.

## Conferência visual e exemplos

- `teste/PO008/images/PO008-206.png`: a tabela de manuscritos tem coluna
  **Pages.**. “add. 14650” é cota do manuscrito; “5, 11 à 156” são páginas,
  incluindo uma faixa longa real. O mesmo fac-símile mostra subscritos de linha
  em “168₁₂₋₁₃, 170”. O algoritmo conserva ambos os formatos.
- `teste/PO013/images/PO013-059.png`: cabeçalho [149] / 49. O verbete Abragiyâ,
  remetendo a 149, aparece na tradução da página como *Abroigiyâ* (Thrace).
  Isso confirma a escolha da paginação entre colchetes e exemplifica variação
  lexical entre índice e destino; não é uma avaliação visual de toda a seção.
- Regressões sobre OCR atual: PO007 58 → físico 68; PO011 Lucas 111 → 261;
  Isaac 49 → 355; PO002 435 → 445; PO013 Sargis 149 → 59 e 18 → PO003/576;
  PO011 Ammonii [25] → PO010/591.

## Execução de avaliação

Entrada somente leitura:
`data/index_catalog/reviewed_missing_indices_20261107_003/extraction/search.sqlite`.
A avaliação independente deste módulo cobriu 22 seções, sem atualizar banco.

| Volume do índice | Registros | Com candidato | Links |
|---|---:|---:|---:|
| PO002 | 149 | 123 | 441 |
| PO007 | 103 | 103 | 156 |
| PO008 (apenas Plérophories) | 971 | 925 | 2.370 |
| PO011 | 1.984 | 1.921 | 3.400 |
| PO013 | 1.044 | 1.040 | 2.052 |
| Total | 4.251 | 4.112 | 8.419 |

139 registros permanecem sem candidato: 84 sem notação material decodificada
(incluindo remissões nominais) e 55 com número não encontrado no escopo. Os links
incluem faixas extensas legítimas e alternativas de leitura; não são 8.419
referências certificadas. Dos links, 7.558 usam cabeçalhos com sequência, 747
interpolação e 114 continuação curta. Ter pelo menos um destino não significa que
todas as referências de um verbete foram localizadas.

`python -m pytest tests/test_reviewed_po_page_targets.py -q`: **15 testes**.
Incluem negativos de troca de namespace, linhas, cotas e números bíblicos;
interpolação, interrupção de sequência, folhas vazias, notas e ranges; checam
spans literais dos exemplos reais e serialização JSON do mapa.

Revisão v2: os intervalos `167, 8 à 167, 27` e `163,27 à 164,14` são
reconhecidos antes das alternativas de lista. Produzem respectivamente página167
e páginas163–164; os números8 e27 são linhas e não geram faixas de páginas.
A regra removeu315 links falsos/potencialmente falsos da avaliação preliminar,
conservando as faixas longas verdadeiras da tabela de manuscritos.
