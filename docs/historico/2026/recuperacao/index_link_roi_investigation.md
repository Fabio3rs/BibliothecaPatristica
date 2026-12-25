# Investigação de ROI das ligações físicas — 2026-11-06

Continuação implementada: [classificação dos marcadores e busca nas notas](footer_index_links_experiment.md),
com execução em sete volumes, diff separado e exemplos conferidos no fac-símile.

Três investigadores trabalharam em paralelo, com fontes e bases somente para
leitura. Foram examinados **33 fac-símiles distintos**: nove na investigação de
rodapés, 14 na bíblica e dez na numeração interna. O coordenador verificou os
hashes de 74 arquivos referenciados nos três conjuntos de evidências, sem
divergências. Nenhum OCR, banco de origem ou resolvedor foi alterado.

Artefatos: `data/index_entry_parser/roi_investigation_001/`. As amostras são de
desenvolvimento e não fornecem precisão/recall global. A amostra bíblica foi
sorteada por volume, com seed 73, dentro de um conjunto previamente favorecido
por evidências; as demais foram dirigidas.

## 1. Marcadores de rodapé: correção transversal

O relatório local fica em `data/index_entry_parser/roi_investigation_001/footer/report.md`.

PL112, PL104, PG106 e PL206 confirmam o problema: chamadas de notas, capítulos,
versos e variantes do aparato entram na mesma estrutura numérica usada para
propor paginação. A amostra examinou 337 marcadores apoiados em rodapés e
identificou 124 pares número/arquivo sustentados somente por material não paginal.
Esses pares atingem **147 alternativas de 119 ocorrências** do rastreio; apenas
duas dessas ocorrências tinham candidato único. São efeitos sobre candidatos,
não 119 verbetes cuja atribuição tenha sido integralmente revisada.

Dois testes negativos são essenciais:

- **PG004/234:** as colunas legítimas 455–456 estão no topo da imagem, mas o
  XML chama seus blocos de `rodape`. Não excluir uma região apenas pelo tipo XML.
- **PL206/26:** 31 aparece no cabeçalho legítimo e numa citação de Jó no rodapé.
  Retirar o marcador bíblico não pode retirar o arquivo se resta evidência
  legítima do mesmo número.

Um probe sintético do coordenador reproduziu a fragilidade do apoio de sequência:
uma lista 1–30 repetida em quatro arquivos gera 29 nós apoiados. Uma lista
isolada em um arquivo gera zero; uma sequência legítima de duas colunas por
arquivo mantém os 16 nós do controle. Resultados em
`coordinator/sequence_probe.json`. Classificar os marcadores deve preceder a
construção de séries; aumentar o comprimento mínimo da cadeia não resolve a causa.

Próxima implementação: classificador por ocorrência com evidência de nota/citação,
cabeçalho/paginação e ambiguidade. Reaproveitar `note_call` bíblico, alinhando
offsets de texto visível com o XML. Recalcular candidatos preservando evidências
alternativas e produzir diff sobre a população anterior.

## 2. Referências bíblicas: destinos favoráveis, origem defeituosa

O relatório local fica em `data/index_entry_parser/roi_investigation_001/biblical/report.md`.

Dos 283 registros mais fortes, foram sorteados dois de cada volume:
PO015, PO016 e PO022. **Os seis destinos foram sustentados visualmente**, mas
isso não confirma todos os campos da extração:

- IDs bíblicos 8567 e 8585 têm origens cadastradas em PO022/093 e /056,
  páginas do corpo de outra obra. O índice verdadeiro está em **PO022/319**.
- A referência 8585 imprime `Ps. CXVIII,46 → 79`. O vínculo material 817074
  representa indevidamente o verso 46 como página; o vínculo 817075 corresponde
  à página impressa 79. Ambos permanecem intactos nesta investigação.
- O comparador usa origens cadastradas para excluir páginas de índice. Uma
  origem incorreta em página de corpo pode, portanto, excluir destinos legítimos
  de outras referências. A extensão desse efeito ainda não foi medida.

O coordenador localizou **52 referências com múltiplos vínculos materiais** no
conjunto atual de 715. Em **26**, todas de PO022, uma das páginas coincide com o
verso inicial. Essa fila inclui o caso comprovado 8585; os outros 25 são suspeitas,
não erros confirmados. Coincidência verso/página e múltiplos destinos podem ser
legítimos. A fila com IDs foi salva em `coordinator/material_link_probe.json`.

Os avisos PO015/293 e PO022/313 documentam o uso de números entre colchetes.
PO016 tem apoio contextual por fascículo, folha de rosto e tabela de matérias,
sem aviso explícito equivalente localizado nessa janela. O mapa deve ser por
seção/fascículo, não por volume inteiro. Posição de linha continua opcional.

Próxima implementação: validar origem e separar verso de página nos 26 suspeitos;
depois cruzar o mapa documentado com as citações, preservando vereditos separados
para origem, referência e destino. Os 236 candidatos fortes de PO015/PO016 e os
47 de PO022 são a população potencial, não uma promessa de correções.

## 3. PG109/PG148: numeração interna do texto latino paralelo

O relatório local fica em `data/index_entry_parser/roi_investigation_001/internal/report.md`.

As páginas examinadas têm três numerações: cabeçalho Migne, `[P. N]` no grego e
números maiores inseridos no latim. Os índices investigados remetem à terceira.
Um índice em grego pode, portanto, exigir o mapa do texto latino paralelo.

Exemplos visualmente sustentados:

- PG109: 369 → arquivo 197; 472 → arquivo 249.
- PG148: 36 → arquivo 86.
- PG148: o índice imprime 142, embora o OCR diga 112; o marcador começa no
  arquivo 148 e o relato de Tralles continua em 149. Preservar a janela 148–149.

Reutilizando `build_series`, o probe amplo de PG109 encontrou arquivo único para
2.470 de 3.938 ocorrências, mas também aceitou capítulos como marcadores. O número
4 exemplifica o risco: aparece na imagem do destino real 12, falta naquele OCR,
e o probe apresenta outros 28 arquivos com apoio de sequência. O resultado amplo
não deve ser promovido.

Na janela **369–472**, entre âncoras visuais nos arquivos 197 e 249, há **523
ocorrências**: 484 obtiveram candidato único e 39 ficaram sem marcador apoiado.
Isso delimita um piloto útil, mas não equivale a 484 referências confirmadas.

Próxima implementação: classificar marcadores, aplicar as âncoras ao namespace
latino e revisar o mapa por número, compartilhado por várias referências. Usar
janelas entre marcadores consecutivos para não perder continuações entre arquivos.

## Ordem de execução sugerida

1. Separação de notas/paginação e regressões dos contraexemplos: benefício
   transversal sobre as 10.105 ocorrências expostas a algum candidato só de
   rodapé na auditoria anterior; ganho líquido a medir.
2. Recuperação de origem/material bíblico em PO022 e mapas por fascículo para
   aproveitar os candidatos fortes. As amostras mostram que chave relacional
   e destino plausível não garantem referência material correta.
3. Piloto PG109 de 523 ocorrências, com classificação de marcadores e âncoras;
   ampliar só depois de medir erros e regressões fora dos exemplos de desenvolvimento.

Medir por ocorrência: alternativas falsas retiradas, arquivos sustentados
acrescentados, conjuntos reduzidos, casos que voltam a pendente e regressões.
Não somar as populações dos experimentos, que podem se sobrepor. Recuperação de
OCR permanece separada; as divergências observadas são registradas sem alterar
as fontes nem exigir nova inferência nesta rodada.
