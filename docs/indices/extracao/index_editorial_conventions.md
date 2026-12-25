# Convenções editoriais encontradas junto aos índices

Inspeção de 2026-11-05, durante a recuperação mecânica de cláusulas. Estas evidências pertencem às seções indicadas; não são regras globais dos volumes ou do corpus. Os números dos arquivos abaixo são páginas físicas, não números editoriais citados.

O [registro estruturado](../../data/index_editorial_conventions_20261105.json) preserva citações literais do OCR, caminhos, SHA-256 do OCR e do fac-símile, offsets Unicode `[início, fim)`, interpretação e limites de aplicação. Mudanças posteriores do OCR invalidam aqueles offsets até novo alinhamento. A conferência visual se restringiu às notas, títulos e cabeçalhos descritos; não certifica todas as entradas dessas páginas.

## PL003: tomo, coluna e subdivisão

Origem: abertura de **INDEX GENERALIS. IN OPERA TERTULLIANI.**, arquivo físico **807**, nota entre o *Monitum* e os primeiros verbetes.

- [OCR](../../../teste/PL003/text/18af8a0f-5a90-4c9e-b2bd-8cf36fc44e37-807.txt), caracteres **4288–4448**.
- [Fac-símile](../../../teste/PL003/images/PL003-807.png), nota central, conferida visualmente.

> Prior nota arithmetica, charactere Romano descripta, indicat tomum; posterior, charactere Arabico, columnam; littera, columnæ partem quæ eidem litteræ subjacet.

A declaração é explícita: primeiro número romano = **tomo**; número arábico seguinte = **coluna**; letra = **parte da coluna situada sob a mesma letra**. Isso explica a estrutura de localizadores como `II, 70 A`, sem converter o tomo em volume físico nem procurar um arquivo pelo número 70. Preservar a caixa das letras tal como consta em cada fonte. O encerramento desta seção não foi delimitado por este registro.

## PG104: números maiores intercalados no texto latino

Origem: abertura de **INDICES ANALYTICI. I. INDEX RERUM ET VERBORUM MEMORABILIUM QUÆ IN PHOTII BIBLIOTHECA REPERIUNTUR.**, arquivo físico **777**.

- [OCR](../../../teste/PG104/text/e9eabad1-5b62-4dd4-a0de-cdb99e55fd81-777.txt), caracteres **437–502**.
- [Fac-símile](../../../teste/PG104/images/PG104-777.png), instrução logo abaixo do título, conferida visualmente.

> Revocatur lector ad numeros grandiores textui Latino intermistos.

A instrução remete aos **números maiores intercalados no texto latino**. Não estabelece que sejam números de arquivo ou colunas Migne. A nota também não define explicitamente o significado dos marcadores `a/b`; não transportar a explicação de PL003 para cá. Um mapa de destinos precisará reconhecer a numeração indicada no texto de destino. O encerramento desta seção permanece fora do escopo deste registro.

## PL088: duas obras e mudança para tabela de concordância

### Abertura do índice de assuntos, arquivo 664

- [OCR](../../../teste/PL088/text/4821b51c-304e-447a-a7b4-2c196d2e17ac-664.txt), caracteres **96–197**.
- [Fac-símile](../../../teste/PL088/images/PL088-664.png), título e cabeçalhos numéricos conferidos visualmente.

> INDEX RERUM
> QUÆ CONTINENTUR
> IN FERRANDI BREVIATIONE CANONUM, ET CRISCONII BREVIARIO CANONICO.

O título identifica as duas obras. **O fac-símile fornece uma pista adicional ausente do OCR atual**: acima das colunas numéricas à esquerda estão as abreviações mais extensas `FERR. CRISC.`; à direita aparecem `F. C.`. A correspondência entre as duas colunas e Ferrandus/Crisconius está, portanto, apoiada pelo título e pelos cabeçalhos impressos, não apenas pela inicial dos nomes. A observação visual foi registrada separadamente, sem inventar um span OCR ou corrigir o arquivo.

As duas posições numéricas devem ser preservadas individualmente, incluindo travessões. O título, sozinho, não define a unidade numérica de cada célula. Não interpretar as duas posições como dois números de página Migne nem atribuir a posição de um único número quando o OCR perdeu o alinhamento.

### Transição interna, arquivo 673

- [OCR](../../../teste/PL088/text/4821b51c-304e-447a-a7b4-2c196d2e17ac-673.txt), caracteres **6509–6619**.
- [Fac-símile](../../../teste/PL088/images/PL088-673.png), título na parte inferior, conferido visualmente.

> INDEX ALTER
> Quo canonum conciliorum, atque Ferrandi et Cresconii capitulorum consonantia
> demonstratur.

Aqui começa uma **concordância entre cânones dos concílios e capítulos de Ferrandus e Cresconius**, com cabeçalhos `Cap.`, `F.`, `C.`. A grafia `Cresconii` desta declaração e `Crisconii` da abertura anterior são preservadas nas respectivas citações.

O alto da mesma página ainda contém verbetes do índice precedente, apesar do cabeçalho corrente `CONSONANTIA CAPITULORUM`. O limite é o título interno `INDEX ALTER`, não o início do arquivo nem o cabeçalho corrente. A gramática das linhas temáticas com duas células não deve atravessar esse limite e interpretar a concordância de três colunas como novos verbetes.

## Consequências para a extração

- Consultar títulos, avisos, notas e cabeçalhos próximos antes de definir o namespace de uma referência.
- Registrar separadamente declaração explícita, marcador observado e interpretação apoiada pelo contexto.
- Manter o escopo por seção e por trecho em páginas mistas. Estes registros não autorizam propagação automática pelo volume inteiro.
- Não herdar números para `ibid.` nem resolver `Vide`/`v.`/`Cf.` somente com estas notas: elas não fornecem uma chave universal dessas abreviações.
- OCRs e bancos originais permaneceram inalterados. Nenhum mapa de destinos ou conversão entre edições foi criado nesta inspeção.

A busca textual ficou restrita às vizinhanças PL088/658–674, PG104/773–778 e PL003/804–808. A ausência de outra explicação nesse recorte não prova sua ausência no restante do volume.
