# PL010 — busca híbrida e candidatos a relações

Estudo exploratório de 26/12/2026 · [Resultados por consulta e par](PL010-search-results.json) · [Perguntas manuais e alvos](../../tools/knowledge_graph/works/PL010-search.json)

## Dados e separação entre observações e propostas

O pacote local `PL010-pesquisa.zip` organiza três etapas. O prompt 01 propõe
títulos reutilizáveis preservando o sentido local. O 02 introduz questões, vozes,
referências e vínculos em um índice separado. O 03 compara questões recuperadas
e distingue identidade temática, inclusão, associação e insuficiência de dados.
Nesta POC usamos a entrada 02. Os três prompts novos continuam sem inferência.

Conferi os 20 conceitos, 37 argumentos e as 112 citações reconciliadas contra a
[execução 2](estado_e_resultados_2026-12-26.md). A E65 segue fora das citações
indexadas. Verifiquei 55 ligações a conceitos e 75 pares distintos de argumentos
com conceito em comum. No Chromium, o mapa original mostra sete componentes e
o caminho A29–A20 tem seis ligações. Ao ativar os 12 vínculos propostos, há um
atalho direto. Eles são hipóteses.

Executei 04-index.sql, 05-demo.sql e 06-shared.sql em SQLite em memória. A
consulta de titulares compartilhou a questão da unicidade divina entre A30 de
Auxêncio e A31 de Hilário. O SQL de exemplo insere alinhamentos com
`status='accepted'` e `provenance='simulated_fixture'`. Isolar essa demonstração
do catálogo publicado. O esquema SQL cobre a interseção por tema e titular.
Ainda faltam tabelas para persistir os vínculos argumentativos e usos bíblicos
do contrato 02 com evidência própria.

## POC 1 — procurar assuntos

Gerei 87 vetores locais de 1.024 dimensões com `qwen3-embedding:0.6b` pelo
Ollama. Foram 20 rótulos com significado, 20 perguntas manuais, 37 textos de
argumentos e dez consultas. As perguntas foram redigidas para cada conceito
deste exemplo. Não são questões descobertas automaticamente entre autores.
A busca ordena pelo cosseno após normalização L2. Para argumentos, cada
conceito recebe a maior similaridade de um argumento vinculado, o que pode
favorecer conceitos com mais ligações. Empates são ordenados por ID.

| Posição do conceito escolhido | Primeiro | Entre os três primeiros |
|---|---:|---:|
| Rótulo e significado | 6/10 | 7/10 |
| Pergunta neutra | 6/10 | 7/10 |
| Melhor argumento vinculado | 2/10 | 4/10 |
| Combinação com léxico e referências | 10/10 | 10/10 |

A busca lexical exige todas as palavras da consulta no texto de um item e
suas evidências, com normalização Unicode e sem exigir ordem. Retornou algum
item em cinco pesquisas. A combinação usa o cosseno de conceito para ordenar
dentro de cada prioridade. Um acerto lexical no conceito ou em argumento
vinculado soma 3. Uma referência com evidência próxima soma 6. Os incrementos
superam a amplitude de dois pontos do cosseno para garantir a prioridade.
Esses valores não representam probabilidades.

| Consulta | Alvo manual | Conceito | Pergunta | Argumento | Híbrida |
|---|---|---:|---:|---:|---:|
| dois deuses | C19 | 1 | 1 | 2 | 1 |
| consubstancialidade | C07 | 2 | 3 | 7 | 1 |
| ex nihilo | C06 | 6 | 16 | 14 | 1 |
| coerção religiosa | C04 | 1 | 1 | 4 | 1 |
| João 10,30 | C06 | 12 | 14 | 18 | 1 |
| espaço sagrado | C13 | 1 | 1 | 1 | 1 |
| expulsão de Milão | C12 | 1 | 1 | 2 | 1 |
| maioria episcopal | C17 | 1 | 1 | 4 | 1 |
| religious coercion | C04 | 1 | 1 | 1 | 1 |
| unam deitatem | C19 | 4 | 12 | 6 | 1 |

**Limite do resultado.** A regra híbrida foi desenvolvida observando estas
consultas. Os alvos foram escolhidos manualmente, com uma resposta por consulta,
em uma única obra conhecida. A tabela descreve um teste de desenvolvimento.
Não mede precisão em outras obras, recuperação de todos os itens relevantes ou
capacidade de abstenção quando a pergunta não tem resposta.

## POC 2 — localizar uma referência

A [delimitação com cruzamentos](kg_boundaries_cpp.md) fornece a forma normalizada
“São João 10,30”. O código conserva a ordem de livro, capítulo e versículo. Busca
a menção literal *Joan. x, 30* no trecho PL010:p310:b13@0 e encontra a evidência
E28 a três bytes. E28 aponta para A12, ligado a C06. O relatório marca
`needs_review`. A heurística usa até 32 bytes para priorizar candidatos dentro
do mesmo trecho e exige ocorrências únicas. A proximidade não determina se o
argumento cita, interpreta ou apenas menciona o versículo.

## POC 3 — propor pares de argumentos

Para cada vínculo proposto no HTML, ordenei os outros 36 argumentos pelo
cosseno com o argumento de origem. O destino ficou entre os três primeiros
em 7/12 pares, entre os cinco primeiros em 9/12 e entre os dez em 10/12.
A20 recuperou A29 em terceiro e A31 recuperou A30 em quarto. A13 recuperou
A11 em 16º. A posição depende da direção da consulta. O algoritmo não atribui
predicados e não altera o grafo.

## Reprodução

Na raiz, com o ZIP fornecido pelo usuário e os bancos locais, preparar os
arquivos de entrada em um diretório novo. A CLI C++23 funciona offline.
O comando curl abaixo é a única etapa de inferência e requer o modelo instalado
no Ollama local. A resposta deve ser vinculada ao hash do pedido original
durante a coleta para evitar misturar execuções.

```bash
work=$(mktemp -d)
unzip -p PL010-pesquisa.zip 02-input-PL010.json > "$work/input.json"
./tools/ocr/cli/kg-boundaries.cpp --volume PL010 \
    --work PL010_contra_arianos_auxentium --run 22 --cross-check > "$work/bounds.json"
cmd=(./tools/ocr/cli/kg-search.cpp "$work/input.json" \
    tools/knowledge_graph/works/PL010-search.json --boundaries "$work/bounds.json")
"${cmd[@]}" > "$work/lexical.json"
"${cmd[@]}" --request > "$work/request.json"
hash=$(jq -r .request_sha256 "$work/lexical.json")
curl -fsS -H 'Content-Type: application/json' --data-binary @"$work/request.json" \
    http://127.0.0.1:11434/api/embed -o "$work/response.json" &&
    jq --arg hash "$hash" '.request_sha256=$hash' "$work/response.json" > "$work/vectors.json"
"${cmd[@]}" --vectors "$work/vectors.json" > "$work/results.json"
jq '.queries[] | [.query,.target,.hybrid.rank]' "$work/results.json"
./tools/ocr/tests/kg-search.cpp
```

A saída sem vetores inclui as correspondências lexicais e bíblicas. O relatório
com vetores inclui posições e três candidatos por método. Para pontuar é
necessário um plano de consultas com alvos conhecidos. O [módulo de busca](../../tools/ocr/modules/pdfocr.ocr.kg_search.cppm)
faz comparação exata em memória, adequada ao piloto.

## Próximos experimentos

1. **Generalização.** Congelar as regras. Separar outras obras de PG, PL e PO,
   acrescentar negativos e obter julgamentos de relevância de duas pessoas.
   Medir recuperação nos primeiros K, posição recíproca média, abstenção e
   resultados por idioma. Comparar também com uma busca lexical ordenada.
2. **Questões entre obras.** Produzir questões locais com o contrato 02,
   preservando a versão da extração. Unir candidatos lexicais, referências
   compartilhadas e vizinhos vetoriais. Aplicar o 03 a pares cegos. Incluir
   teses opostas sobre a mesma questão e termos idênticos com sentidos diversos.
3. **Relações argumentativas.** Avaliar separadamente predicado, direção e
   evidências nas duas pontas. Só publicar associações revisadas. Manter o
   titular da tese distinto do narrador, do autor da obra e do grupo citado.
