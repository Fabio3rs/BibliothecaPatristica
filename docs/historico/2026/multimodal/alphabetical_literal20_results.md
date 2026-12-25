# Piloto literal-20: diagnóstico da primeira execução

Fonte: `data/index_reextraction/literal20_001`. Auditoria offline em
`data/index_reextraction/literal20_review_001/diagnosis.json`, com tabela por página
em `pages.csv` e experimento de junção em `component_join_candidates.json`.
Reprodução: `.venv/bin/python data/index_reextraction/literal20_review_001/audit.py`.
O auditor confere hashes das fontes, conserva hashes das respostas e não altera
respostas, resoluções ou SQLite. Zero chamadas adicionais à API.

## Resultado operacional e custo

20 tarefas concluídas, 20 respostas válidas pelo schema, nenhuma falha HTTP ou
truncamento registrado. Todas permanecem `literal_staged_with_pending` e
`import_ready=false`. Sucesso de transporte/schema não comprova transcrição fiel.

Foram produzidos 2.190 objetos de entrada e 1.716 grupos literais de referências.
Grupos não são ocorrências materiais canônicas. Há 449 entradas com dígitos no
texto e references_raw vazio, e 132 entradas com text vazio mas outros campos.

| Métrica | Lotes anteriores das mesmas 20 páginas | Literal-20 |
|---|---:|---:|
| Tokens de entrada | 641.501 | 218.674 |
| Tokens de saída, incluindo reasoning | 792.665 | 424.057 |
| Custo estimado | US$ 2,024059125 | US$ 1,036131 |

Baselines: `pilot_v2_remaining11_001`, `pg113_653_v2`, `next_PG066_001`,
`next_PG127_001`, `next_PO022_001` e `next_PG113_001`. Os 20 hashes de OCR
principal coincidem. Prompt, schema, contexto e imagens mudaram conjuntamente;
o experimento não isola o efeito dos recortes e não mede melhora de precisão.
Os valores são estimativas locais, não cobrança informada pelo provedor.

Dos 424.057 tokens de saída, a resposta HTTP informa 307.305 de reasoning
(aproximadamente 72,5%) e 116.752 restantes. O tamanho da saída não equivale
ao tamanho do JSON de transcrição. O esforço permanece medium.

## 1. Referências preservadas no texto, campo separado vazio

| Página | Entradas | Entradas com dígitos e references_raw vazio | Alinhamento alfanumérico OCR |
|---|---:|---:|---:|
| PG148/736 | 103 | 95 | 96,2% |
| PG148/739 | 100 | 93 | 97,0% |
| PG110/662 | 125 | 124 | 94,4% |
| PG127/753 | 87 | 83 | 57,9% |

Exemplos de literal.json:

- PG148/739: `name="Cavaler"`, `text="Cavaler, 18."`, `references_raw=null`.
- PG110/662: `text="διοικέω 563, 19, 29, 771, 16, Leo 257, 3."`,
  `references_raw=null`.

Portanto, reference_groups=0 nessas páginas não significa ausência de números na
transcrição. Há um descumprimento semântico da regra de extração redundante.
Não converter a vírgula de PG110 indiscriminadamente em separador de páginas.
As porcentagens medem caracteres do OCR alinhados, não recall visual.

## 2. Campos complementares em vez de text completo

O modelo alternou entre dois formatos semânticos apesar do mesmo schema:

- PG113/655: `name="Apamia"`, `text=""`, `references_raw="174."`.
- PG066/904: `name="Arrianus"`, `text="17, 21, 22, 39, 49, 88."`,
  `references_raw="17, 21, 22, 39, 49, 88."`.
- PL010/481: `name="Fames Christi qualis"`,
  `text="I, 677, ibid., not."`, com a mesma string em references_raw.

O alinhador esperava nome e referências dentro de text. Isso explica boa parte
dos 706 avisos de nome ausente, 349 de referência fora do texto e 801 consultas
não encontradas. As categorias se sobrepõem e não contam entradas perdidas.

Foi executado um experimento limitado: concatenar componentes já retornados,
sem repetir os que já aparecem no conjunto, e procurar correspondência exata ou
normalizada única no OCR. Sem fuzzy, sem trocar números, sem relaxar subscritos.

| Página | Junções testadas | Candidatos únicos no OCR |
|---|---:|---:|
| PG066/904 | 174 | 174 |
| PG110/660 | 108 | 108 |
| PG113/655 | 152 | 127 |
| PG127/750 | 124 | 123 |
| PG127/753 | 87 | 83 |
| PG113/644 | 71 | 52 |
| PL010/481 | 29 | 6 |
| PL010/489 | 37 | 27 |
| PG040/427 | 16 | 16 |
| PG113/660 | 2 | 2 |
| Total | 800 | 718 |

Esses 718 são candidatos de ancoragem: não comprovam segmentação, hierarquia,
ausência de reivindicações concorrentes ou localização do destino. O experimento
não alterou literal.json, não preencheu refs e não reduziu artificialmente os
contadores do run pago. Adaptação de produção ainda exige regressões de escopo,
atribuição e sobreposição. PL010/481 continua um caso difícil.

## 3. Fronteiras editoriais ainda precisam de revisão

O modelo usou boundary para situações que não são necessariamente mudança de
pipeline: `B` e `C` em PG113/651, `page break` em PG066/903 e
`Digitized by Google` em várias páginas. PG110/660 contém a descrição gerada
`non-index transition to ΓΛΩΣΣΑΡΙΟΝ`; o glossário é material alfabético, não deve
ser excluído por essa declaração. PG040/427 classificou o título
`NUMERI PAGINARUM EDITIONIS ANTVERPIENSIS ET OXONIENSIS.` como boundary.

Esses rótulos não são autorizações para encerrar discovery, excluir entradas ou
mudar ownership no DB. A primeira implementação já não aplica tais mudanças.
O próximo adaptador deve distinguir cabeçalho de grupo, contexto de digitalização
e fronteira editorial comprovada; descrições geradas sem literal ficam pendentes.

## 4. O que permanece sem comprovação

- Há 21 marcações de continuação, 40 incertezas do modelo e quatro alertas de
  alinhamento visual de tabelas. Não são contagens de páginas omitidas.
- PG040/427 tem quatro objetos de tabela, 173 linhas e 346 células; isso não
  comprova 173 correspondências corretas entre edições.
- Em PG113/655 o próprio modelo registra `Audacior ... 113`, enquanto o OCR traz
  115. Nenhum dos dois deve prevalecer automaticamente sem revisão visual.
- PG113/653 tem 305 entradas, como na revisão anterior, e PG113/660 alcança
  99,4% de alinhamento OCR; nenhum desses números sozinho comprova precisão.
- Não foi feita, nesta auditoria, certificação visual completa nem anotação manual
  das 20 páginas. Não há precisão/recall novos a reportar.

## Próxima etapa

Não repetir as 20 chamadas nem ampliar o corpus ainda. Reaproveitar as respostas
salvas para: (1) adaptar a ancoragem a componentes complementares com evidência
única; (2) recuperar trechos literais de referências onde estiverem no texto,
sem interpretar paginação; (3) revisar rótulos de fronteira; (4) medir os resíduos
depois desses reparos e preparar somente revisões contextuais necessárias.

Uma revisão futura do schema deve remover a ambiguidade entre text integral e
componentes separados, por exemplo usando nome de campo explícito `full_text`
com definição curta no próprio schema. Isso é proposta, não mudança efetuada
neste diagnóstico. O prompt atual não deve ser alterado e rerodado apenas para
reorganizar conteúdo já presente nas respostas.

## Experimento autorizado de esclarecimento dos campos — literal-v1.1

Após este diagnóstico, o usuário solicitou explicitamente editar a definição de
references_raw e testar nova inferência. Foi mantido o formato dos objetos e o
nome do perfil CLI `literal-v1`; a versão registrada no manifest passa a
`alphabetical-literal-v1.1`. Prompt e schema têm novos hashes, portanto respostas
antigas não são reutilizadas como resultados deste experimento.

Mudanças: text explicitamente contém nome e referências; references_raw deve
repetir intencionalmente a notação que aparece em text, sem interpretá-la;
null só indica ausência impressa ou leitura/separação indeterminável, com
incerteza registrada. Foi incluído o exemplo completo `Cavaler, 18.`. As
definições também aparecem em description dos campos name, text e references_raw
no schema. Não foram alterados o alinhador, limites de revisão ou contabilização
de pendências, para evitar que uma mudança de validação mascare o resultado.

Prompt: 1.451 caracteres / 192 palavras. Schema compacto: 2.589 caracteres.
Mantidos gpt-5.4-mini, Flex, medium, original e um OCR + uma imagem integral.

Selecionadas duas páginas com falhas complementares:

| Página | Baseline literal20_001 | Critério do novo teste |
|---|---|---|
| PG148/739 | 100 entradas, zero grupos de referências; 93 textos numéricos sem grupo | Notação legível também aparece em references_raw; acompanhar omissões e segmentação |
| PG113/655 | 152 entradas, 118 text vazios; nomes e referências fora de text em todas | text volta a conter a entrada completa; conferir números e incertezas, não apenas presença de campos |

Preparação sem API concluída em
`data/index_reextraction/refs_prompt_v11_PG148_739_prepare` e
`data/index_reextraction/refs_prompt_v11_PG113_655_prepare`. Cada tarefa tem uma
imagem, sem erros. 77 testes passaram, incluindo Chat/Responses em loopback no
Native Lab MCP. Os previews foram conferidos para presença das descrições e
exemplo efetivamente enviados. Zero chamadas pagas e nenhuma alteração no DB.

A inferência real não pôde ser executada no ambiente do assistente: LLM_API_KEY
e OPENAI_API_KEY estavam ausentes. Não foram procuradas chaves em arquivos nem
exibidos segredos. Para executar no terminal onde a chave está exportada:

```bash
for item in PG148:739 PG113:655; do
  python scripts/reextract_alphabetical_multimodal.py \
    --extraction-profile literal-v1 \
    --volume "${item%:*}" --page "${item#*:}" \
    --provider openai --base-url https://api.openai.com/v1 \
    --model gpt-5.4-mini --service-tier flex --reasoning-effort medium \
    --image-detail original --mode ocr-image \
    --neighbors 0 --context-images never \
    --limit 1 --workers 1 --max-retries 0 \
    --max-cost-usd 1 --max-seconds 900 --dry-run --verbose \
    --out "data/index_reextraction/refs_prompt_v11_${item%:*}_${item#*:}_001"
done
```

São até duas chamadas reais, sem retry; orçamento operacional de US$ 1 por
invocação, não previsão de custo. Não há limite de tokens de saída. A qualidade
e o custo reais do novo prompt permaneciam não medidos nessa preparação. Os
resultados enviados posteriormente pelo usuário estão avaliados abaixo.

## Reteste literal-v1.1 — duas páginas

Inspeção offline das respostas em
`data/index_reextraction/refs_prompt_v11_PG148_739_001` e
`data/index_reextraction/refs_prompt_v11_PG113_655_001`, comparadas às mesmas
páginas de `literal20_001`, com hashes OCR iguais entre as execuções. Nenhuma chamada adicional, alteração de resposta ou
mutação do SQLite foi realizada nesta revisão.

| Medida | PG148/739 antes → depois | PG113/655 antes → depois |
|---|---:|---:|
| Entradas | 100 → 98 | 152 → 152 |
| Grupos de referências preenchidos | 0 → 91 | 152 → 152 |
| `text` vazio | 0 → 0 | 118 → 0 |
| Referências fora do próprio `text` | 0 → 0 | 152 → 0 |
| Texto numérico sem grupo de referências | 93 → 1 | 0 → 0 |
| Alertas pendentes | 139 → 81 | 513 → 237 |
| Cobertura alfanumérica alinhada ao OCR | 96,97% → 96,97% | 19,84% → 97,68% |

O zero inicial de referências fora de `text` em PG148 resulta da ausência de
grupos preenchidos, não de uma extração correta. Grupos não equivalem a
ocorrências materiais individuais. Cobertura de OCR não mede recall visual.

O esclarecimento resolveu a ambiguidade principal do formato: `Cavaler, 18.`
agora tem `text` integral e `references_raw: "18."`; `Apamia, 174.` segue a mesma
convenção. Em PG113 todos os 152 nomes e grupos de referências agora estão
contidos nos respectivos textos.

### Limitações observadas nas respostas

- A redução de 100 para 98 entradas em PG148 decorre de dois agrupamentos:
  `Codex Regius...` incorporou o item `Chartaceus...`; `Concilia quatuor...`
  incorporou `Concilium. Ephesinum...`. O conteúdo textual dos itens anteriores
  permanece nas novas entradas. A adequação dessa hierarquia precisa de revisão
  do fac-símile; a contagem menor não demonstra omissão nem melhor segmentação.
- Alguns `references_raw` ainda incluem prosa intercalada. Em `Cephisus`, por
  exemplo, o valor é `252. Ejus fluvii cursus, 251.`. O texto foi preservado,
  mas o campo não pode ser tratado como uma lista limpa de localizadores. A
  atribuição de cada ocorrência à descrição correspondente exige pós-processamento.
- O único alerta numérico sem grupo em PG148 é `Codicillus. Vide not. ad pp.
  578, 612, 704, 797.`. Há remissão com números explícitos; o prompt manda manter
  remissões no texto. Portanto esse alerta heurístico não comprova omissão.
- PG148 tem 77 alertas de alinhamento não literal: 73 normalizados e 4 fuzzy.
  PG113 tem 229: 217 normalizados e 12 fuzzy (outro fuzzy foi sinalizado como
  conflito de ordem/sobreposição). Um mesmo verbete pode produzir
  alertas para texto, nome e referências. Esses totais não representam igual
  quantidade de entradas defeituosas. Normalização também não autoriza aprovação
  automática: é necessário distinguir espaços/hifenação de mudanças de leitura.
- Em PG113, o alinhamento fuzzy de `Asterius...` ultrapassa o fim do verbete e
  inclui `Astringi`, produzindo conflito com a entrada seguinte. O nome de
  `Asterius...` ficou sem alinhamento e `Bellum Persicum` é ambíguo isoladamente.
  São casos para ancoragem mecânica restrita ao span da entrada, sem relaxamento
  global do validador.
- O início órfão `manorum)...` de PG113 precisa da página anterior. A resposta
  também marca `Auri ducentæ libræ...` como continuação; essa indicação ainda
  precisa ser conferida. Não foi gerada nova inferência contextual.
- Os resíduos OCR dessas páginas são comentários da transcrição e, em PG113,
  também `Digitized by Google`. Não são evidência de verbetes omitidos. A
  contabilização futura deve separar metadados de OCR de conteúdo impresso,
  preservando o registro de exclusão.
- Em PG148, `Digitized by Google` continua classificado como `boundary`. Essa
  marca não deve encerrar automaticamente uma seção editorial.

As duas chamadas do usuário somam **US$ 0,08076075 estimados**, não custo cobrado
informado pelo provedor. Latências: 33,74 s e 55,75 s. Ambas passaram pelo schema,
mas continuam `import_ready: false`.

Próximo trabalho recomendado: aproveitar as respostas salvas para restringir a
ancoragem de nomes/referências ao próprio verbete, classificar normalizações e
resíduos e revisar os dois agrupamentos de PG148. Não repetir as 20 chamadas
apenas para reduzir a contagem de alertas. A melhoria demonstrada é de
consistência estrutural e alinhamento; precisão de segmentação e atribuição
ainda não foi certificada visualmente.
