# Do localizador literal ao arquivo físico: piloto PG104

Rodada de 2026-11-05. A extração foi pausada: este experimento consome as cláusulas já existentes em `data/index_entry_parser/subdivision_clauses_004/proposals.jsonl`. Não altera os extratores, o OCR, os resolvedores de produção ou bancos anteriores. Não usa inferência.

## Atualização: prioridade ao arquivo físico

Execução atual: `data/index_entry_parser/physical_links_pg104_003/`, política
`page-first-v2`. O perfil e o formato de dados permanecem v1; a política de
localização tem versão independente, registrada no manifest, resumo e resultados
interpretados. Os resultados abaixo da seção histórica descrevem a rodada anterior.

Agora **2.529 de 3.669 ocorrências explícitas (68,9%)** possuem candidatos físicos:

- 1.949 janelas anteriores, com exatamente os mesmos arquivos e estados.
- 580 novas ligações ao arquivo do marcador: 573 sem fronteira final apoiada,
  cinco com fronteira final ambígua e duas com marcador repetido dentro do mesmo arquivo.
- Oito ocorrências continuam ambíguas entre arquivos distintos.

O arquivo que contém o marcador pode ser localizado mesmo sem delimitar a extensão
da passagem. Isso não garante que todo o assunto citado esteja nesse arquivo:
uma continuação pode ocupar páginas seguintes. As janelas já delimitadas conservam
todos os candidatos; não são reduzidas ao arquivo inicial.

`marker_file_candidate` identifica o arquivo do marcador, com apoio de sequência.
`extent_status` distingue janela delimitada, final ausente, final ambíguo e posição
interna ambígua. `file_evidence` registra a base da ligação. Fronteiras invertidas
continuam bloqueadas; marcadores sem apoio não são promovidos e letras isoladas não
herdam número automaticamente. Se uma janela exceder o limite, conserva-se apenas
o arquivo inicial como candidato de marcador, com extensão explicitamente pendente.

A comparação por ID em `physical_links_pg104_003/comparison.json` registra zero
perdas de candidatos anteriores e 4.192 relações ocorrência–arquivo. O SQLite
experimental passou `quick_check` e integridade referencial. **45 testes passaram**.
Nenhum OCR ou banco anterior foi alterado; não houve inferência.

As conferências visuais anteriores continuam em
`physical_links_pg104_002/manual_spot_checks.json`; os 580 novos candidatos não
receberam certificação semântica automática.

## Resultado histórico: política que exigia duas fronteiras

O índice da *Bibliotheca* de Photius em PG104/777–805 remete à numeração interna do texto latino. A primeira parte da obra está em PG103; a abertura de PG104 declara `CONTINUATIO`. A rota está apoiada em títulos e na nota do índice, com caminhos, citações e hashes no [perfil explícito](../../examples/literal_target_links/pg104_photius_ab.json). Não se trata de assumir que todo índice aponta para o próprio volume.

Execução histórica: `data/index_entry_parser/physical_links_pg104_002/`. A `_001` é um ensaio anterior, com as mesmas ocorrências e candidatos; não somar as duas execuções.

| Resultado | Ocorrências |
|---|---:|
| Janela contida em um arquivo | 310 |
| Janela de dois arquivos | 1.617 |
| Janela de três arquivos | 20 |
| Janela de quatro arquivos | 2 |
| Fronteira inicial/final ausente ou sem apoio de sequência | 1.705 |
| Marcadores ambíguos/repetidos | 15 |
| Letra sem número explícito, dependente de contexto | 14 |

Além dessas ocorrências, quatro grupos inteiros ficaram com notação não suportada. Dos 3.237 grupos literais de PG104, foram representadas 3.669 ocorrências explícitas número/letra, 14 dependências e quatro grupos pendentes. As 119 propostas de PL003 presentes no mesmo insumo foram excluídas por estarem fora do perfil; exigem sua própria ligação de tomo/obra/volume.

**1.949 das 3.669 ocorrências explícitas (53,1%) receberam janelas candidatas de um a quatro arquivos**, referentes a 437 rótulos numéricos distintos. Dessas 1.949, **1.666 têm candidatos em PG103**, embora a origem seja PG104. As relações ocorrência–arquivo somam 3.612 linhas na tabela `candidates`; a mesma ocorrência pode ter vários arquivos.

Essas contagens medem delimitação mecânica, não precisão, recall ou referências definitivamente resolvidas. A atribuição do localizador ao proprietário continua com estado independente `source_assignment_status=not_certified`; `verified=false` e `import_ready=false`. Uma janela única não valida semanticamente o verbete.

## Como a ligação é construída

1. Conferir os hashes das declarações editoriais, títulos e fontes das cláusulas. Validar os spans do proprietário, grupo e entrada, além da identidade física da origem. Fonte alterada interrompe a execução para realinhamento.
2. Ler somente o recorte explícito da obra: PG103/28–798 e PG104/10–196, total de 958 arquivos. São limites investigativos de trabalho, não uma descoberta universal de seções. PG104/197 já inicia as notas de Hœschelius; o índice seguinte começa em PG104/806 e é excluído.
3. Reconhecer números seguidos de `a/b` exclusivamente em blocos `texto_principal` declarados `script="latino"`. Não usar cabeçalhos Migne, números de arquivo, notas ou referências gregas entre colchetes como substitutos. Não corrigir dígitos por fuzzy nem usar bbox.
4. Reutilizar `supported_sequence_nodes` de `scripts/audit_alphabetical_numbering.py`: encadear marcadores em ordem `n a`, `n b`, `(n+1) a`, exigindo apoio de sequência. Foram observados 845 marcadores, dos quais 767 têm apoio, representando 765 rótulos distintos. Essa ordenação não atribui significado tipográfico não declarado às letras.
5. Localizar o marcador citado e o próximo rótulo. Exigir uma única ocorrência apoiada de cada fronteira, ordem consistente e no máximo quatro arquivos. Conservar todos os arquivos da janela, incluindo conservadoramente o arquivo da fronteira final. Guardar também offsets exatos da janela lógica.

O script interpreta somente listas completas como `17 a, 20 b.`. Preserva repetições como ocorrências diferentes. `17 a, b.` registra `b` como dependente, sem preencher 17. Intervalos, tomos, `ibid.` e outras formas não suportadas não são convertidos em referências simples. Esse processamento interpreta campos existentes; não reextrai entradas do índice.

## Conferências pontuais e limite do impresso

### Exemplo coerente: Antíoco

- Origem: [PG104/779, fac-símile](../../../teste/PG104/images/PG104-779.png), `Antiochus M. a Romanis victus, 229 b.`
- Destino: [PG103/458, fac-símile](../../../teste/PG103/images/PG103-458.png), marcador interno `229b`, seguido do relato da derrota e das condições de paz.
- [OCR do destino](../../../teste/PG103/text/c1c23f73-b6be-43bd-8add-34e82d9fa7a3-458.txt).

No destino, `229b` é o localizador interno, `903/904` são os números do cabeçalho e `458` é o arquivo físico. O método evita confundir essas três identidades. Os dois marcadores `229b` e `230a` aparecem no mesmo arquivo.

### Divergência impressa: Ésquilo

- Origem: [PG104/778, fac-símile](../../../teste/PG104/images/PG104-778.png), `Æschylus norma Attici sermonis, 101 a.`
- A janela mecânica retém PG103/221–222.
- Em [PG103/222, fac-símile](../../../teste/PG103/images/PG103-222.png), a discussão da norma do estilo ático e a menção a Ésquilo estão **depois de `101b`**.
- [OCR do destino](../../../teste/PG103/text/c56331cf-8135-4325-ad2e-dbbf64231d2b-222.txt).

O impresso do índice realmente apresenta `101 a`, e o impresso de destino realmente apresenta `101b` antes da passagem. Há uma divergência de subdivisão a revisar; não atribuímos automaticamente a causa ao OCR nem alteramos o literal. A inclusão conservadora do arquivo final mantém o arquivo relevante na fila, embora a passagem esteja fora da janela lógica estrita `101a`–`101b`.

`manual_spot_checks.json` no diretório histórico `physical_links_pg104_002` guarda as duas conferências, citações com spans, hashes do OCR e imagens. São casos de desenvolvimento examinados pelo assistente, não uma amostra cega ou gabarito humano independente. Nenhum resultado do banco experimental foi promovido automaticamente após essas conferências.

Também foram conferidos visualmente os marcadores `2 b` em [PG103/30](../../../teste/PG103/images/PG103-030.png) e `495b` em [PG104/100](../../../teste/PG104/images/PG104-100.png), confirmando a numeração interna nas duas partes da obra. Uma ocorrência inicial encontrada não basta para delimitar uma janela quando falta sua fronteira final.

## Pendências diagnosticadas

Das 1.705 ocorrências sem janela:

| Causa | Ocorrências |
|---|---:|
| Inicial não reconhecido; final apoiado | 481 |
| Inicial apoiado; final não reconhecido | 566 |
| Ambos não reconhecidos | 400 |
| Inicial sem apoio de sequência; final não reconhecido | 93 |
| Inicial não reconhecido; final sem apoio | 104 |
| Ambos observados, mas sem apoio | 54 |
| Inicial apoiado; final sem apoio | 7 |

“Não reconhecido” significa ausente do conjunto de marcadores elegíveis deste leitor. Pode decorrer de formato OCR, classificação do bloco, leitura do número, recorte ou outra causa; não comprova omissão na imagem. A recuperação do OCR continua adiada.

As ambiguidades incluem `458a` em PG104/37 e 39 e duas ocorrências de `389a` em PG103/715. Elas permanecem separadas, sem escolher uma por proximidade. As evidências completas estão em `markers.jsonl`.

## Script, banco e reprodução

Implementação: `tools/indexing/literal_target_links.py`; CLI: `scripts/locate_literal_reference_targets.py`. A infraestrutura reaproveitada inclui descoberta de arquivos físicos, leitura dos blocos XML, hashes, validação de spans e o algoritmo existente de apoio por sequência. A adaptação nova conserva o marcador composto número/letra e consome propostas literais, sem depender do banco do parser antigo.

```bash
python scripts/locate_literal_reference_targets.py \
  --proposals data/index_entry_parser/subdivision_clauses_004/proposals.jsonl \
  --profile docs/examples/literal_target_links/pg104_photius_ab.json \
  --out data/index_entry_parser/physical_links_pg104_proxima
```

Usar diretório novo. Saídas: `links.sqlite` (WAL), `links.jsonl`, `markers.jsonl`, `target_inventory.jsonl`, `manifest.json`, `summary.json`, `report.md` e `review_sample.json` (20 casos, seed 73, ainda não revisados). O manifest registra insumos, código, fontes, perfil e identidade do mapa. A documentação de desenvolvimento acrescenta `manual_spot_checks.json`; esse arquivo não é produzido automaticamente pela CLI.

Exemplo de consulta no banco experimental:

```sql
SELECT o.owner_raw, o.ref_raw, o.status, f.volume, f.physical, f.path
FROM occurrences o
JOIN candidates c ON c.occurrence_id = o.id
JOIN target_files f ON f.path = c.path
ORDER BY o.source, o.id, f.volume, f.physical;
```

As tabelas preservam ocorrências, marcadores, arquivos e relações separadamente. O banco passou `quick_check` e verificação de chaves estrangeiras. A suíte focada de localização passou **45 testes**, incluindo fontes alteradas, duplicidade de arquivos, reversão de marcadores, preservação de todos os candidatos, cabeçalhos/notas ignorados, dependências sem herança e escrita apenas em staging.

## Próxima etapa de localização

Conferir amostras de janelas e arquivos de marcador separadamente. A falta de
fronteira final já não impede oferecer o arquivo observado como candidato.
Priorizar agora os 1.132 casos sem marcador inicial apoiado e as oito ambiguidades
entre arquivos. Em paralelo, criar rotas documentadas de tomos para PL003 e de
capítulos para PL088, mantendo seus namespaces distintos. Nenhuma ampliação deve
reutilizar o perfil de PG104 por mera semelhança numérica.
