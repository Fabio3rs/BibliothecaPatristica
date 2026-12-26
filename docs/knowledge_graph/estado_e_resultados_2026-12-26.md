# KG da Patrística — da página OCR à obra delimitada

**Balanço de 26 de dezembro de 2026** · [Índice](README.md) · [Métricas e hashes do piloto](snapshot_2026-12-26.json) · [Histórico de novembro](estado_e_resultados_2026-11-01.md)

A pergunta de pesquisa é se o modelo identifica melhor **quem defende ou contesta
uma tese** quando lê a obra inteira e extrai apenas uma seção. No piloto de Hilário
e Auxêncio conseguimos delimitar o texto, gerar uma extração por obra e localizar
112 das 113 evidências depois da reconciliação. Ainda precisamos comparar os modos
de leitura e avaliar a interpretação dos argumentos.

## 1. Que informação queremos recuperar?

Um leitor deve conseguir buscar um assunto em português, encontrar a proposição
relevante e voltar ao trecho original. Se o autor reproduz uma objeção para
refutá-la, o grafo precisa distinguir o titular da proposição da posição do autor.
Isso motivou três escolhas de projeto.

| Unidade | Função | Representação atual |
|---|---|---|
| Obra delimitada | Fornecer contexto de leitura | Manifesto com seções, páginas, blocos, hashes e recortes |
| Alvo de extração | Controlar cobertura e tamanho da resposta | Toda a seleção ou uma seção como `s2` |
| Evidência | Permitir que o leitor confira a fonte | Identificador de trecho, citação literal e offsets determinados localmente |

A [revisão dos prompts e da literatura](revisao_prompts_kg.md) explica dois
problemas anteriores. Em PG026:72, localizar todas as citações ainda deixou uma
hipótese sem a introdução que a qualificava. Em PG001:595, um resumo inverteu uma
relação cronológica do original. Por isso, localização textual, suficiência da
evidência e interpretação da voz são verificações distintas.

O [contrato por obra](kg_work_cpp.md) preserva conceitos, argumentos, referências
entre esses itens, evidências e avisos. Acrescenta `speaker` e `stance` aos
argumentos. A saída é local à chamada. Identidade global de conceitos entre obras,
equivalências multilíngues e relações argumentativas entre seções continuam abertas.
A coocorrência de termos por si só não estabelece uma relação.

## 2. Quanto do acervo cabe em uma chamada?

O levantamento do projeto vizinho `cppsemanticchunker` inventariou 288.278 páginas
em 407 volumes. Foram tokenizadas 69.161 páginas. O restante foi estimado por
amostragem estratificada. Das 4.788 entradas, 4.710 têm contagem positiva.
Com `o200k_base`, a mediana rateada é 27.434,5 tokens e a média, 107.687.

| Janela simulada | Entradas pelo rateio | Entradas pelos intervalos integrais | Fração dos tokens rateados nas entradas que cabem pelo rateio |
|---|---:|---:|---:|
| 32k | 2.037 | 1.880 | 2,78% |
| 128k | 3.437 | 3.314 | 15,15% |
| 256k | 4.062 | 3.967 | 32,64% |
| 512k | 4.446 | 4.361 | 56,47% |
| 1.024k | 4.638 | 4.608 | 81,34% |

O rateio divide as páginas compartilhadas para contabilizar o acervo. Usá-lo
para dimensionar o envio de páginas inteiras superestimaria em 123 entradas a
capacidade de uma janela de 128k. Para uma execução concreta, medir o manifesto
serializado, as instruções e a saída disponível no modelo escolhido.

A [simulação de contexto](kg_tokens_por_obra.md) reservou 4.096 tokens para
instruções, 5% de acréscimo sobre o texto e 25% da janela para saída, com teto
de 32.768. **A chamada completa do piloto consumiu 45.902 tokens de saída
informados pelo provedor.** Esse resultado ultrapassa a reserva simulada.
Uma única obra e um modelo ainda são insuficientes para estimar a distribuição
de saídas ou o custo total da coleção.

## 3. Como delimitar uma obra

O [diagnóstico do índice](kg_delimitacao_indices.md) separou 2.994 pares de
extremos físicos válidos, 1.646 entradas com início mas sem fim informado,
77 sem início, 52 com fim invertido e 19 com arquivo final ausente. As
[148 chaves com anomalias](kg_pendencias_indices.md) permitem abrir os casos
individualmente. Há ainda 1.045 entradas com todas as páginas compartilhadas
e 26.120 páginas fora de intervalos. Esses indicadores se sobrepõem às classes
anteriores.

| Fonte local | Uso no experimento | Limite |
|---|---|---|
| `patristic_indices.db` | Identificar obra, título e arquivos candidatos | Uma página pode conter mais de uma obra |
| `patristica_resumos.db` | Localizar transições, reinícios, segmentos, conflitos e referências bíblicas | A chave da obra pode ser herdada do índice ou da página anterior |
| `ocr_versions.db` | Comparar o XML atual com o texto associado à geração v2 | A correspondência histórica não certifica a leitura do fac-símile |
| XML em `teste/<volume>/text/` | Confirmar título e rubricas, selecionar blocos e calcular offsets | A classificação do bloco pode ocultar títulos ou confundir aparato e corpo |
| `alphabetical_indices.db` | Cruzar termos de rubricas com verbetes do volume | Correspondência lexical pode carecer de localização física |
| `canonical_bibles.db` | Conferir referências e sugerir versículos alternativos | Diferenças de versão, numeração e OCR exigem revisão |

A inspeção dos [resumos v2](kg_resumos_v2.md) encontrou 275.130 gerações e
270.206 pares de volume e página com alguma geração elegível. Naquele momento
nenhuma estava promovida como atual. O leitor prefere a atual elegível e depois
a mais recente elegível. Fixar o run facilita reproduzir a vizinhança da obra.
A POC impede a geração do manifesto se houver mistura de runs dentro do intervalo,
lacunas ou OCR sem confirmação histórica.

A [CLI de delimitação](kg_boundaries_cpp.md) exige um início físico localizado.
Quando o fim falta, usa o próximo início maior ou o fim do volume como estimativa.
Busca um título compatível com o índice em página com `work_start`. Examina
rubricas latinas dentro dos blocos e propõe seções anônimas. O fim da seleção
usa o último bloco elegível. A confirmação editorial continua necessária, em
especial para páginas compartilhadas, outras línguas e títulos partidos.

O recorte usa bytes UTF-8 no intervalo [início, fim) do **bloco preparado**,
depois da leitura do XML e da junção de palavras hifenizadas. O SHA-256 refere-se
ao bloco preparado inteiro. O ICU impede cortes dentro de grafemas. Para voltar
ao XML bruto, é necessário considerar as transformações do texto.

## 4. O que aconteceu no piloto PL010

A obra `PL010_contra_arianos_auxentium`, de Hilário de Poitiers, permite testar
a distinção entre a fala do autor e a manifestação do adversário reproduzida
no tratado. O [estudo do recorte](kg_piloto_pl010.md) mediu 11.837 tokens nas
páginas 307–313 limpas, 8.629 no perfil automático de corpo e 5.539 na soma
dos trechos selecionados, sendo 4.447 de Hilário e 1.092 do anexo. Os perfis
também diferem na normalização dos espaços.

### Fronteiras e cruzamentos

- O run 22 de resumos v2, com `gemma4:cloud`, marcou inícios nas páginas 307
  e 309. A primeira abre a introdução editorial. O título da obra aparece em
  309/b6. O OCR das nove páginas de 306 a 314 coincidiu com o histórico.
- Em 313/b4, o byte 263 inicia a rubrica do anexo. A seleção segue até o byte
  2.001 de 313/b6. Em 314 começa um prefácio de outra obra. A POC reproduziu
  os 23 trechos do [manifesto manual](../../tools/knowledge_graph/works/PL010-piloto.json),
  inclusive seções e hashes. Conhecíamos o exemplo ao desenvolver as regras.
- Os verbetes `PL010:entry:0005` e `PL010:entry:0198` corroboram a rubrica
  do anexo. As 7.499 referências alfabéticas do volume estavam sem destino
  físico resolvido. Não se deve usar sua numeração como página do OCR.
- Oito referências bíblicas foram localizadas. Em 313/b6 consta *Joan. xvI, 5*.
  O trecho anterior se aproxima de João 17,3 na Vulgata Clementina. A divergência
  segue aberta até a conferência da imagem e da edição. Os cruzamentos opcionais
  preservaram o manifesto.

### Chamadas reais e orçamento de saída

O modelo `deepseek-v4.1-flash:cloud` serviu à prova de conceito com o Ollama
local encaminhando o pedido à nuvem. As duas chamadas usaram o manifesto manual
inteiro, alvo `all`, contrato `kg-work-v1` e `--format none`. O esquema estava
no prompt e a validação ocorreu em C++. A janela anunciada de 1M não foi testada
em sua capacidade total. A escolha do modelo definitivo segue aberta.

| Execução | Limite de saída | Entrada | Saída | Total | Duração | Resultado |
|---|---:|---:|---:|---:|---:|---|
| 1 | 16.384 | 7.518 | 16.384 | 23.902 | 47,802 s | `length`, truncada |
| 2 | 163.840 | 7.518 | 45.902 | 53.420 | 123,636 s | `stop`, requer revisão |

Os 7.031 tokens estimados para as mensagens completas em `o200k_base` e os
7.518 informados pelo provedor medem representações potencialmente diferentes.
O uso retornado não discrimina o custo de raciocínio interno. Não foi calculado
um valor monetário. A segunda chamada teve limite dez vezes maior que a primeira,
mas consumiu apenas parte desse limite.

### Resultado da extração e reconciliação

A resposta completa contém **20 conceitos, 37 argumentos, 113 evidências e
4 avisos**. O modelo marcou 28 argumentos de Hilário como endossados, quatro
de Auxêncio como refutados, três de Auxêncio como relatados e dois de Auxêncio
e dos arianos como refutados. São classificações do modelo, ainda sem revisão
independente. Os avisos abrangem OCR, atribuição, cobertura e interferência editorial.

| Etapa | Resultado |
|---|---|
| Validação inicial | 95 de 113 aceitas, 84,1% |
| Reconciliação determinística | 14 correções de identificador de bloco e 3 de espaços ou quebras de linha |
| Revalidação | 112 de 113 aceitas, 99,1%. E65 pendente |

A E65, vinculada ao argumento A17, contém *unum solum verum Deum patrem*.
Há candidatos em 312/b14 e 313/b4 no anexo. Escolher automaticamente uma das
vozes poderia inverter a interpretação. Uma hipótese manual em cópia temporária
atingiu 113 correspondências, mas o resultado automático permanece em 112.
O relatório preserva antes e depois e a resposta original permanece no SQLite.
**99,1% mede localização de citações.** Cobertura de argumentos, atribuição e
suporte semântico continuam sem pontuação.

## 5. Como reproduzir a análise local

Na raiz do projeto, com os bancos e arquivos OCR locais, executar a etapa
offline abaixo. Os exemplos usam C++23, módulos e `cxx_execute`. O segundo
comando só prepara a requisição. A comparação usa a referência após a geração.

```bash
work=$(mktemp -d)
./tools/ocr/cli/kg-boundaries.cpp --volume PL010 \
    --work PL010_contra_arianos_auxentium --run 22 --cross-check > "$work/limites.json"
jq -e --slurpfile ref tools/knowledge_graph/works/PL010-piloto.json \
    '.manifest == $ref[0]' "$work/limites.json"
jq -e '.manifest // empty' "$work/limites.json" > "$work/obra.json" &&
    ./tools/ocr/cli/kg-work.cpp "$work/obra.json" \
        --base-url http://127.0.0.1:11434/v1 --model deepseek-v4.1-flash:cloud \
        --format none --max-tokens 163840 --timeout 600 --dry-run > "$work/pedido.json"
```

Para rever a execução 2, é preciso ter o banco original do playground. Os IDs
são locais ao banco. Comparar o hash da requisição com o [registro de métricas](snapshot_2026-12-26.json)
antes de interpretar outra execução como o mesmo ensaio.

```bash
./tools/ocr/cli/kg-reconcile.cpp /tmp/kg-playground.db --run 2 > "$work/revisao.json"
jq '.summary, .validation.errors' "$work/revisao.json"
```

O código de saída 1 é esperado para E65. O arquivo JSON de métricas preserva
os contadores, identificadores, hashes e divergências. A resposta integral
depende do banco local, que está em um diretório temporário. Para conservar a
capacidade de replay, arquivar o banco fora do Git antes da limpeza de `/tmp`.

## 6. Experimentos em aberto

| Ensaio | Contexto e alvo | Situação |
|---|---|---|
| A | Página física, extração da página | Fluxo próprio com contrato de navegação |
| B | Unidade isolada, extração da unidade | Prévia com recorte manual do anexo, 2.095 tokens estimados |
| C | Obra delimitada, extração integral | Duas chamadas reais em PL010, uma completa |
| D | Obra inteira, extração por seção | Prévia para s2, 7.032 tokens estimados. Benefício do contexto e cache ainda sem medição |
| E–H | Acrescentar resumos por página, síntese da obra, contexto acumulado ou conceitos sugeridos | Hipóteses para medir ganho de cobertura e propagação de erros |

A comparação mais informativa agora é **B contra D com o mesmo alvo**. Fixar
modelo, orçamento de saída, contrato e trechos. Anotar previamente os titulares,
negações, refutações e evidências esperadas. Comparar C com a união deduplicada
das chamadas de D e contabilizar o custo de todas as seções. Medir cobertura
por início, meio e fim, inversões de posição, truncamento e tokens por obra.

O fluxo por página já oferece [dez combinações de prompts](kg_prompts_cpp.md),
incluindo interpretação contextual em inglês ou português, com e sem estrutura.
A utilidade da etapa de tradução permanece experimental. Os módulos de
[lotes](kg_batch_cpp.md), [avaliação](kg_evaluation_cpp.md) e [juiz](kg_judge_cpp.md)
trabalham com o contrato por página. Para comparar A com os demais ensaios,
alinhar o contrato e os critérios de voz. O [plano do chunker](requisitos_cppsemanticchunker.md)
detalha a segmentação multilíngue e o tratamento de ruído.

Para ampliar a avaliação, começar com uma amostra estratificada das 743 entradas
com extremos explícitos, páginas exclusivas e contagem integral. Incluir também
casos difíceis de fronteiras compartilhadas e títulos classificados como
cabeçalho. Separar os casos usados no desenvolvimento dos usados na avaliação.
Antes de consolidar o grafo entre obras, medir falsos agrupamentos de conceitos,
preservando a proveniência de cada ocorrência.
