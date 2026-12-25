# Destinos mecânicos dos índices de PG114

Implementação: `tools/indexing/reviewed_pg114_targets.py`, API
`build_map(root: Path)` e `locate(entry_metadata, mapping)`. A raiz é a raiz do
repositório; o mapa é serializável em JSON. Nenhum banco ou OCR é alterado.

## Convenção e evidências

A abertura do índice físico 79 declara `Numeri ad eos te revocant quos in textu
inter uncos posuimus.` Os números correspondem aos marcadores internos entre
colchetes, não aos números PG do cabeçalho. O mapa relê o texto entre a abertura
`SCRIPTORUM SYMEONIS METAPHRASTÆ` (físico 15) e
`CERTI AUCTORES GRÆCI,` (físico 79), usando somente blocos `texto_principal`.
As citações delimitadoras, hashes dos OCRs, spans e snippets dos marcadores
ficam no mapa. Hashes registram a versão lida; não impedem reconstrução após
uma correção de OCR.

Conferência visual do assistente em 7/11/2026:

- `teste/PG114/images/PG114-082.png`: índice de santos; `Acyndini martyris,
  98, 18` e pares de números com primários repetidos e secundários.
- `teste/PG114/images/PG114-053.png`: cabeçalhos PG **95–96**, mas marcadores
  internos **[98]–[99]**. O texto entre esses marcadores inclui `Martyrium SS.
  Acindini, Pegasii et Anempodisti`, sustentando o destino físico 53. Portanto,
  resolver 98 como coluna PG seria usar a numeração errada.

As imagens foram inspecionadas diretamente, sem recortes por bbox. A leitura
amostral do assistente não constitui certificação individual ou referência humana.

## Regras de localização

1. Correspondência literal do número entre colchetes: score 0,92.
2. Quando o marcador seguinte aparece até dois arquivos depois, os arquivos
   intermediários e aquele que começa com possível continuação ficam como
   candidatos adicionais, score 0,72. Isso preserva a passagem que atravessa
   uma página; não afirma localização de uma linha.
3. Sem marcador literal: intervalo entre os números vizinhos, diferença
   numérica até oito e distância física até três. Seleciona os delimitadores
   numericamente mais próximos, depois a menor distância física. Todos os
   arquivos desse intervalo são candidatos, score 0,55.
4. Não extrapola números fora dos intervalos; não transforma `180` em `100`.
5. No índice dos santos, números posteriores menores que 80 podem ser
   secundários de linha. Como a tipografia foi perdida, ficam como alternativas
   com multiplicador 0,45, explicitamente sinalizadas. Isso pode aumentar a
   lista de candidatos de uma entrada longa; tais alternativas não têm o mesmo
   peso dos localizadores principais.
6. `ibid.`/`ibid` usa a evidência explícita herdada do parser, inclusive cadeias.
   O parser foi corrigido para preservar a herança quando seu próprio regex
   exclui o ponto antes da cláusula seguinte. A referência literal não muda.
7. `et seq.` sinaliza extensão indeterminada; o localizador não inventa um
   intervalo ilimitado. O mesmo arquivo recebe uma linha candidata com todas
   as evidências acumuladas, sem multiplicação de links idênticos.

Os scores ordenam evidências; não são probabilidades. Letras/linhas secundárias
não são condições obrigatórias para navegar até o arquivo OCR. A recuperação
atual oferece candidatos, sem declarar destinos certificados.

## Resultado da reconstrução atual

Com as três seções do manifesto `pg114_index_sections.json` e a correção de
herança, foram produzidos **666 registros com candidato entre 673** e
**1.657 links de arquivo distintos por registro**:

| Família | Registros | Com candidato | Pendentes |
|---|---:|---:|---:|
| Autores | 392 | 388 | 4 |
| Santos | 190 | 190 | 0 |
| Assuntos | 91 | 88 | 3 |

O mapa contém 65 arquivos da região e 117 âncoras literais, representando 112
valores distintos. Marcadores repetidos na mesma página são deduplicados para
sequenciamento. Valores corrompidos continuam literais (por exemplo, `[325]`
entre 124 e 126); o intervalo pode recuperar 125 sem substituir o OCR.

Sete pendências preservadas: `8`, `9`, `17, 18`, duas ocorrências de `23`, `150`
e `180`. O trecho republicado começa com `[24]`; números anteriores podem
remeter a material não incluído no excerto. `150` e `180` carecem de marcador
ou intervalo local suficiente. Essas hipóteses não viram correções automáticas.

Sem corrigir a herança no extrator, 16 registros adicionais ficavam pendentes,
embora o número anterior estivesse disponível. A reconstrução conserva os IDs
baseados em ocorrência e permite atualizar a evidência correspondente.

## Verificação e reprodução

```bash
.venv/bin/python -m pytest \
  tests/test_reviewed_pg114_targets.py tests/test_pg114_index_grammar.py -q
```

15 testes: literalidade dos spans, continuação, lacuna delimitada, proibição de
extrapolação, alternativas secundárias, namespace, cadeias de ibid, releitura de
OCR corrigido, fronteiras e replay determinístico do corpus. A execução global
pode persistir o mapa e incorporar os candidatos ao catálogo experimental.
