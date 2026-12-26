# Especificação de desenvolvimento do cppsemanticchunker

Destinatário — agente de desenvolvimento do projeto `/mnt/projects/Projects/cppsemanticchunker/`. Consumidor inicial — KG Extractor do projeto `/homessddata/Projects/pdfocr/`.

## Objetivo e entregas

Transformar OCR de páginas físicas em unidades textuais rastreáveis, utilizáveis para extração de tópicos, argumentos e evidências. A biblioteca deve funcionar sem LLM. A tradução, a extração de conceitos e a resolução global de entidades ficam no consumidor.

| Etapa | Entrega demonstrável | Dependência |
|---|---|---|
| P0 | Uma página → blocos, trechos por escrita, sentenças e unidades estruturais com posições verificáveis | C++23, ICU e parser local |
| P1 | Agrupamento semântico opcional e comparação com P0, inclusive com vetores de teste | P0 |
| P2 | Ligações entre textos paralelos e continuações entre páginas, sem fundir fontes | P0, com P1 opcional |
| P3 | Processamento incremental de um volume delimitado e avaliação com KG Extractor | P0–P2 |

**Entregar P0 primeiro.** Manter as etapas utilizáveis isoladamente. Não executar o corpus inteiro, iniciar inferência paga ou alterar OCR, bancos de produção ou prompts do consumidor.

## P0 — Entradas e rastreabilidade

- [ ] Separar biblioteca, CLI e demonstração RAG. Remover caminhos e volumes fixos do fluxo normal. Em `src/main.cpp`, o retorno logo após a demonstração de `validarLineBreak` torna a segmentação inacessível. O modo estrutural deve funcionar sem servidor, chave, embeddings ou criação de banco.
- [ ] Aceitar XML de página, texto legado e, para integração, blocos JSON já preparados pelo KG. Priorizar o JSON quando o consumidor já tem blocos e IDs. Ler UTF-8, LF/CRLF, BOM e entidades XML. Desativar resolução externa de entidades. Distinguir página vazia válida de falha de leitura. XML malformado deve gerar erro localizado ou recuperação explícita com aviso. Jamais descartar silenciosamente texto visível.
- [ ] Preservar volume, página física, obra quando conhecida, ordem recebida, ID, tag, tipo, atributos, script declarado, texto, caixa original e sistema de coordenadas. Não inferir pixels a partir de valores normalizados. Para texto legado, aceitar geometria ausente. Separar cabeçalho, corpo, marginalia, notas, aparato, rodapé e ruído. Guardar também tipos desconhecidos.
- [ ] Manter a fonte imutável. Separar texto recebido, cópia de análise e texto para embeddings. Registrar hash da fonte e versão das transformações. Hoje `loadXmlVolumePage` substitui o conteúdo pela versão limpa. Para o KG, a referência de citação é exatamente `ocr.blocks[].text` do payload preparado. Não deshifenizar de novo esse campo.
- [ ] Adotar intervalos semiabertos `[start_byte, end_byte)` em bytes UTF-8 relativos ao texto de cada bloco recebido. Mapear índices UTF-16 do ICU e transformações de normalização para a fonte. Garantir conversão explícita para índices de pontos de código no consumidor Python. Nunca aplicar offsets de texto NFC sobre texto NFD. Sustentar uma lista ordenada de intervalos para casos descontínuos. Separadores inseridos não são evidência.
- [ ] Registrar edições de análise, incluindo NFC, espaços, hifens de quebra, marcadores de nota e conteúdo omitido. Preservar ligaduras, acentos, grafias históricas e diacríticos na fonte. Não autocorrigir palavras ou caracteres ambíguos por semelhança visual.

Referência no pdfocr — `tools/knowledge_graph/playground/ocr_adapter.py`, funções `parse_blocks` e `prepare_model_ocr`. No caminho XML, comparar a saída com o adaptador. Quando a equivalência não puder ser garantida, integrar pelo JSON preparado.

## P0 — Escrita, idioma e ruído de OCR

**Política do fallback.** Usar o metadado OCR como indicação inicial. Conservar o valor bruto mesmo que incorreto. Usar ICU para verificar a compatibilidade e, quando necessário, resolver a escrita local. Se existirem trechos confiáveis por palavra ou linha, preservá-los. Sem essa granularidade, analisar o conteúdo do bloco para encontrar mudanças internas, mesmo em blocos rotulados como monoescrita.

- [ ] Separar `script_declared`, `script_observed`, `script_effective`, `script_source` e `language`. Usar códigos como Latn, Grek, Copt, Syrc, Cyrl, Ethi, Armn, Arab e Hebr. Manter outros códigos reconhecidos pelo ICU. Tratar `misto` como condição do bloco. `Latn` não identifica latim, francês ou português. Permitir idioma desconhecido e receber idiomas externos com procedência.
- [ ] Substituir o voto único de `detectScript` por perfil do bloco e intervalos contíguos de escrita. Informar contagens de grafemas com escrita identificável, proporções, neutros, conflitos e critério adotado. Em empate ou amostra insuficiente, manter a ambiguidade. Não fabricar probabilidades de confiança.
- [ ] Usar grafemas estendidos como unidade indivisível. Consultar `uscript_getScript` e `uscript_getScriptExtensions` conforme necessário. Resolver marcas combinantes com a base, pontuação e delimitadores com contexto compatível. Dígitos, números de nota e espaços não devem decidir a escrita dominante. Preservar marcadores editoriais como `[ilegivel]` sem contar suas letras como evidência de escrita do conteúdo.
- [ ] Diferenciar uma citação curta legítima de uma letra suspeita dentro de palavra. Usar posição, limites de palavra, contexto e informação de OCR disponível. Conservar caracteres originais em ambos os casos. Permitir limiares configuráveis e relatar as razões. Uma mudança de escrita não encerra automaticamente frase nem tópico.
- [ ] Para árabe, hebraico e siríaco preservar a ordem lógica Unicode recebida, inclusive sinais direcionais. Manter ordem de leitura dos blocos separada da direção da escrita. Se o OCR aparentar inversão, sinalizar revisão.
- [ ] Se o OCR tiver transliterado ou reconhecido toda uma passagem grega como letras latinas, ICU só observa as letras presentes. Sinalizar conflito com metadados ou fontes paralelas quando houver. Encaminhar para revisão ou novo OCR fora do chunker.

| Entrada de teste | Resultado mínimo |
|---|---|
| `script="latino"` e `Verbum (λόγος) erat.` | Latn e Grek localizados, uma sentença e citação preservada |
| `script="latino"` e `Ἐν ἀρχῇ ἦν ὁ λόγος` | Grek por fallback, aviso de conflito e declaração preservada |
| `script="misto"` e francês com `[ilegivel]` | Latn nos trechos legíveis, sem deduzir latim nem reconstruir escrita perdida |
| `Dеus` com U+0435 cirílico | Anomalia intrapalavra, conservar bytes e evitar microchunk |
| `α` + U+0313 + U+0301, forma NFC equivalente | Um grafema em cada versão, intervalos próprios e recuperação exata |
| `⁹⁹ (123) —` sem contexto | Sem atribuição arbitrária de escrita forte |
| `ܫܠܡܐ 12`, `שלום`, `سلام`, `ሰላም`, `ⲗⲟⲅⲟⲥ`, `Բան` | Syrc, Hebr, Arab, Ethi, Copt, Armn em testes separados |

Referências — [Unicode UAX #24](https://unicode.org/reports/tr24/), [UAX #29](https://www.unicode.org/reports/tr29/) e [ICU4C uscript.h](https://unicode-org.github.io/icu-docs/apidoc/released/icu4c/uscript_8h.html).

## P0 — Estrutura e sentenças

- [ ] Segmentar por fluxo de leitura. Nunca criar uma unidade que atravesse blocos físicos, colunas ou obras. Representar continuações por links entre unidades. Com geometria ambígua ou três ou mais colunas, conservar a ordem de entrada e marcar revisão. Não ordenar automaticamente por escrita ou coordenada X.
- [ ] Reconhecer parágrafos numerados, títulos, rubricas, seções, citações e notas. Distinguir número de parágrafo de nota, número romano, referência bíblica e página impressa. Separar limites obrigatórios de sugestões de corte.
- [ ] Usar ICU BreakIterator por locale e por thread, com fallback neutro onde não houver idioma confiável. Hoje o iterador estático de `segmentar` conserva o primeiro locale. Testar abreviações como `S. Athan.`, `lib. II`, `cap. 3`, `Ps. LXXVIII, 7`, iniciais, aspas e pontuação grega. Evitar fragmentos isolados contendo apenas um marcador.
- [ ] Tratar hifenização de linha dentro do mesmo fluxo com prudência. Distinguir hifenização tipográfica de hífen lexical. Preservar a forma de origem e registrar a união. Em caso incerto, manter e sinalizar.
- [ ] Manter a introdução condicional junto da citação sempre que o orçamento permitir. Se houver corte, incluir referência de contexto anterior/posterior separada da unidade principal, sem duplicar a evidência.

## P0 — Contrato de integração proposto

CLI ilustrativa, argumentos a implementar. Um objeto JSONL por página em stdout, diagnósticos em stderr. Documentar códigos de saída para sucesso, argumento inválido, falha de entrada e falha de processamento. Nenhuma escrita implícita em banco.

```bash
cppsemanticchunker --input pagina.xml --volume PG026 --page 72 --mode structural --format jsonl
cppsemanticchunker --input blocos.json --input-format kg-blocks --mode structural --format jsonl
```

Exemplo parcial de saída, formatado para leitura. A entrada sintética de `b2` é exatamente `Verbum λόγος.`. Aqui o espaço fica neutro e o ponto acompanha o grego.

```json
{
  "schema_version": "chunk-page-v1",
  "volume": "DEMO",
  "page": 1,
  "offset_basis": "input_block_utf8_bytes",
  "blocks": [{
    "id": "b2",
    "script_declared": "latino",
    "script_observed": ["Latn", "Grek"],
    "script_effective": "mixed",
    "script_source": "ocr+icu",
    "language": null,
    "script_runs": [
      {"start_byte": 0, "end_byte": 6, "script": "Latn"},
      {"start_byte": 6, "end_byte": 7, "script": "Zyyy"},
      {"start_byte": 7, "end_byte": 18, "script": "Grek"}
    ]
  }],
  "sentences": [{"id": "s1", "block_id": "b2", "start_byte": 0, "end_byte": 18}],
  "units": [{"id": "u1", "sentence_ids": ["s1"], "boundary_reason": "end_of_block"}],
  "links": [],
  "warnings": []
}
```

- [ ] Publicar schema versionado e exemplos completos. Incluir hash do texto por bloco, identificador da versão do algoritmo, opções efetivas, motivos das quebras e avisos estruturados com localizador. Garantir IDs determinísticos para mesma entrada e configuração. Toda unidade deve resolver até a fonte sem procurar a primeira ocorrência por texto.
- [ ] Cobrir toda a entrada com intervalos selecionados ou exclusões registradas. Distinguir trechos centrais de contexto. Não duplicar cobertura central. Preservar IDs externos e escopo da página. O KG continua citando `bN` e trechos literais do OCR.

## P1 — Segmentação semântica

- [ ] Expor `structural` e `semantic` com mesma saída. Permitir injeção de embeddings pré-calculados e provedor local configurável. Não baixar modelos automaticamente. Tratar indisponibilidade com erro claro ou fallback estrutural configurado e registrado.
- [ ] Corrigir `src/semantic_chunker.hpp`. Após limite obrigatório, limpar janela e estatísticas do fluxo encerrado. Não voltar a inserir o último vetor na janela seguinte. Impedir finalização vazia ou invertida. Definir explicitamente o comportamento da janela após corte por similaridade.
- [ ] Regressão reproduzida com vetores `[1,0], [0,1], [0,1]`, textos acima de 20 bytes, quebra obrigatória após o primeiro, janela 4 e limiar 0,50. Na API atual de índices inclusivos, esperar apenas `[0,0]` e `[1,2]`. Hoje surge também `[1,0]`. Testar quebras consecutivas, última posição, entrada vazia e fragmento único.
- [ ] Validar quantidade, ordem, dimensão e finitude dos vetores, norma zero e parâmetros inválidos. Evitar acessar vetores fora de limites. Alterar `min_fragment_chars` para uma unidade Unicode documentada. Separar orçamento de tokens de tamanho em bytes. Para sentença acima do limite, dividir em ponto seguro e registrar continuidade.
- [ ] Registrar similaridade, limiar aplicado, janela, orçamento e motivo de cada decisão. Medir o comportamento em blocos curtos em que o limiar adaptativo não chega a ser utilizado. Evitar recomputar todo o histórico de escores por sentença.
- [ ] Não permitir que proximidade vetorial una nota ao corpo, tradução ao original ou obras distintas. Não interpretar mudança de idioma, isoladamente, como mudança temática.

## P2 — Relações entre trechos

- [ ] Criar ligações opcionais `parallel_to`, `continues_from`, `note_for` e `context_for`. Cada ponta deve identificar volume, página, bloco e unidade. Registrar sinais usados, ambiguidade e candidatos alternativos. Preservar divergências entre versões.
- [ ] Para alinhamento bilíngue, testar primeiro numeração de seções, ordem e estrutura. Em seguida, usar semelhança multilíngue validada no corpus. Aceitar 1:1, 1:N, N:1 e ausência de par. Não presumir original, tradução ou autoria pela coluna ou escrita.
- [ ] Substituir a chave única `tipo + script` da demonstração `validarLineBreak`, que sobrescreve blocos repetidos. Identificar fluxos com obra, ordem, função e geometria. Tratar páginas faltantes, múltiplos candidatos, hifens finais e incerteza sem assertions sobre OCR externo. Para classificação Unicode não usar `std::islower` sobre unidade UTF-16.
- [ ] Uma continuação de outra página fornece contexto. A evidência de uma página continua local àquela página. Não concatenar fisicamente fontes de páginas diferentes.

## P3 — Escala e avaliação

- [ ] Processar intervalos explícitos de páginas com retomada, paralelismo limitado e saída ordenada. Cache opcional por hash do texto efetivo, versão das transformações, modelo, revisão, dimensão e parâmetros relevantes. Separar cache de testes e produção.
- [ ] Comparar página inteira, sentenças ICU, unidades estruturais e semânticas, depois alinhamento bilíngue. Fixar modelo extrator, prompt, imagem e orçamento. Variar tradução intermediária em experimento separado para isolar o efeito da segmentação.
- [ ] Medir recuperação exata da fonte, conflitos de escrita, fronteiras perdidas ou espúrias, alinhamentos corretos, cobertura de tópicos, inversões semânticas, suficiência das citações, tokens e tempo. Revisar manualmente uma amostra. Quantidade de chunks não mede qualidade.

## Aceite e amostras

1. Compilar biblioteca e CLI em C++23 e executar CTest sem rede. Incluir de fato `tests/test_block_break.cpp` no alvo de testes e substituir `EXPECT_EQ(1, 1)` por casos reais. Testar saída JSONL com parser, entrada inválida e código de saída. Documentar comandos e versões.
2. Criar fixtures sintéticas para todos os casos acima, com palavras repetidas, caractere fora do BMP, NFC/NFD, hifenização, caixa inválida, XML truncado e dois blocos de mesmo tipo e escrita. Exigir zero intervalos inválidos, zero perda silenciosa e igualdade byte a byte de cada fatia de origem.
3. Conferir manualmente duas páginas locais do pdfocr, somente leitura, sem versionar imagens, banco ou corpus copiado.
   - `teste/PG026/text/1b132de1-447b-40a8-9de4-e57e20a4d01b-072.txt` — verificar §§57–58 em b2 latino e b3 grego, notas b8/b9 separadas. Em P2 esperar 57↔57 e 58↔58. Conferir que a condição iniciada por “Verum si rursus” continue acessível junto à citação “Ad quem autem angelorum”.
   - `teste/PO002/text/3a441df3-4fd8-43ea-8009-0db01b8869dc-579.txt` — verificar bloco misto, francês em escrita latina e marcadores de ilegibilidade. Não inventar caracteres ausentes.
4. Entregar exemplos de entrada/saída, relatório de limitações e testes por etapa. Distinguir vetores sintéticos de embeddings reais. O primeiro marco termina quando o KG puder recuperar uma passagem exata por ID e posição mesmo após limpeza, sem precisar iniciar uma LLM.
