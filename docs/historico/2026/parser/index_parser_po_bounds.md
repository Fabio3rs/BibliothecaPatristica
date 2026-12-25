# PO: limites, tabelas e notação de referências

Inspeção restrita de 13 arquivos OCR em 2026-11-05, para especializar o parser
experimental. Não houve nova conferência dos fac-símiles, chamadas de API nem
acesso ao SQLite. Estes exemplos são casos de desenvolvimento baseados no OCR;
não certificam a leitura impressa. Os `bbox` não foram usados. Os textos em
`<notas>` são comentários do OCR, não declarações editoriais impressas.

## Inventário e limites de ownership

| Arquivos físicos | Natureza observada | Tratamento necessário |
| --- | --- | --- |
| PO016/771–772 | TABLE DES CITATIONS DE L’ÉCRITURE | Perfil de citações bíblicas; separar locus bíblico e destino material pelo pontilhado |
| PO016/877 | TABLE DES CITATIONS DE LA SAINTE ÉCRITURE | Mesmo formato, com títulos ANCIEN/NOUVEAU TESTAMENT e qualificadores LXX |
| PO017/885–887 | TABLE ANALYTIQUE DES MATIÈRES | Sumário narrativo de milagres, não índice alfabético; excluir deste perfil ou encaminhar à pipeline de sumários |
| PO021/850 | Fim de prosa armênia/francesa e ERRATA | Nenhuma região de índice identificada; bloquear extração alfabética de toda esta página |
| PO022/313–314 | TABLE DES NOMS PROPRES SYRIAQUES | Lemas siríacos/mistos, referências subscritas, notas, subentradas por travessão |
| PO022/315–317 | TABLE DES MOTS SYRIAQUES ÉTRANGERS OU REMARQUABLES | Mesma família, mas OCR alterna subscritos, vírgulas e underscores |
| PO022/318 | TABLE DES MOTS GRECS CITÉS DANS LES MSS. | Lemas gregos, cabeçalhos de letras, subscritos, notas e `cf.` numérico |

Os nomes das seções são evidência melhor que o nome do volume, mas o título
`TABLE ANALYTIQUE DES MATIÈRES` isolado não prova que todo índice com esse título
seja sumário. Em PO017 a exclusão é sustentada também pela sequência de capítulos
`VINGT-CINQUIÈME MIRACLE`, `VINGT-SIXIÈME MIRACLE` e narrativas numeradas.

## PO016: locus bíblico não é destino material

Exemplos literais de 771:

```text
Genèse, 1, 1-13, 14, 16. . . . . . . . 10
— 1, 28. . . . . . . . . . . . 17, 19
— XIII, 4, 5, 19-21, 24-30, 36, 38. 113
```

Nos dois primeiros, o destino material está à direita: `10` e `17, 19`.
Os números `1-13, 14, 16` pertencem ao locus bíblico. O travessão preserva uma
repetição editorial do livro; deve gerar dependência explícita do livro anterior,
sem converter números de capítulo/versículo em páginas. A última linha mostra
pontilhado degenerado em ponto simples; um parser que exige repetição deve
manter essa linha residual, evitando inventar uma separação por vírgula.

PO016/877 contém `Psaumes, XXXIII, 15 (LXX). . . . . 100` e `— XXVI, 30 et 32.`
com destino `80`. Preservar `LXX` e `et` no locus literal. Em 772 há `Actes, i, 31`
e `— viii, 29` dentro da sequência de I Jean: não corrigir erros bíblicos aparentes
por conhecimento externo. O extrator registra o que recebeu, com incerteza.

## PO017 e PO021: falsos positivos de inventário

PO017/885 tem:

```text
VINGT-DEUXIÈME MIRACLE . . . . . . . . . . . . . . . . 186-191
RÉURRECTION DE SARA, RÉBECCA ET RACHEL.
1. Jésus, en se rendant au tombeau de Rachel, rencontre des princes
```

`186-191` é intervalo de capítulo; `1.` inicia narrativa enumerada e não referência.
Em 886 o primeiro bloco é continuação `— 6. Il aperçoit une chèvre...`; a página
termina em `— 2. Dis-`, continuado por `cours eschatologique` em 887. Logo não
interpretar esses trechos como lemas autônomos ou números de página.

PO021/850 contém prosa antes do título `ERRATA`, depois:

```text
Page [1736], ligne 1, lire Ուսպէտյան.
Page [1749], note 1, lire ևայաստանի.
Page ——, l. 13, lire կանոնագրք.
```

É necessário bloquear a região de errata e não herdar `Page ——` como se fosse
verbete. A parte anterior é narrativa e também não pertence ao índice.

## PO022: três codificações OCR da mesma família

A nota impressa em 313 estabelece:

> (Cette table et les suivantes renvoient à la pagination placée entre crochets.)

Isso comprova a paginação entre colchetes **para essa sequência de tabelas**;
não estabelece convenção global de PO022 ou dos demais PO. Também não explica
explicitamente o significado dos subscritos. Preservar `subscript_raw` e tratar
“linha” como interpretação pendente enquanto não houver declaração ou revisão
visual suficiente; o texto automático `<notas>` não basta como autoridade.

Casos úteis:

| Arquivo | Literal | Requisito |
| --- | --- | --- |
| 313 | `ܐܒܐ 29₈ 48₁₄ 55₉ 57₁₁ 58₆₋₁₀ 63₁ 88₁₃ 95₉` seguido por `97₁₂ 102₉` | Juntar linha numérica à entrada anterior, preservando ambos spans |
| 313 | `ܐܠܗܐ 65₇₋` | Intervalo aberto; nunca preencher extremo |
| 313 | `ܒܣܠܝܟ 50₁₁ 66₃₋₉ 68₁₂ 71₂ 93₁ cf. 68₂` | `cf.` numérico é qualificação material, não destino lexical |
| 314 | `94₁₁ 94₁₁` na lista de `ܡܢܝܢ` | Preservar duas ocorrências impressas/transcritas |
| 315 | `ܓܒܐܝܬ 16₃ n. 1` | Nota preservada e associada sem virar página 1 |
| 316 | `ܡܘܪܝܐ 61,12` | Vírgula pode representar página/linha; não dividir automaticamente em duas páginas |
| 316 | `ܐܒܓܕ 13, 19, 20, 32, 51-? 54,7, 55, 58, 64, 65,` | OCR corrompido, manter literal e incerteza |
| 317 | `ܡܥܡܘܕܝܬܐ 67_6` | Underscore literal separado do número principal |
| 317 | `ܚܦ ܣܥܝܒ 69_13-70_1` | Intervalo atravessa páginas; não confundir com simples faixa de linhas |
| 318 | `ἀνάθεμα cf. 45₁₃` | Entrada material individual, não consumir lema seguinte |
| 318 | `τόμος 66 n. 3; 73 n. 1.` | Duas ocorrências qualificadas por nota, não páginas 3/1 |

A página 316 tem parte do que aparenta ser índice classificada como `rodape`.
Isso deve gerar pendência de ownership; não descartar silenciosamente nem
ampliar globalmente todos os rodapés. A grafia siríaca repetitiva e os locators
incompletos desta página requerem revisão visual antes de avaliar precisão.

Marcadores de letras aparecem em `texto_principal`, `nota_marginal` e `outro`.
Uma linha com uma única letra pode ser cabeçalho; um lema legítimo de uma letra
acompanhado por locator não pode ser descartado. Não reordenar blocos pelos bbox.
Linhas com travessão preservam dependência/hierarquia como candidato; não copiar
referências do pai. Mudanças de seção em 315 e 318 reiniciam esse estado.

## Testes recomendados

1. Pontilhado bíblico: reconhecer `Genèse...10` e preservar capítulo/versículos
   no campo de locus; linha sem separador inequívoco permanece residual.
2. Continuação `—` em tabela bíblica retém livro anterior apenas como dependência
   rastreável, sem transferir destino material anterior.
3. Sumário PO017 produz evento de formato fora do escopo, não milhares de
   referências oriundas dos itens narrativos numerados.
4. PO021/850 não produz verbetes da prosa ou das correções de ERRATA.
5. PO022/318 produz 20 entradas individuais, inclusive as três com `cf.`; nenhum
   número de nota é promovido a número principal de página.
6. PO022/313 junta linha contendo só locators ao lema anterior no mesmo bloco;
   nova linha com novo lema encerra a anterior, mesmo sem ponto final.
7. Subscritos, underscore, aberto e nota sobrevivem ao round-trip literal.
8. `94₁₁ 94₁₁` não é deduplicado; `65₇₋` não é completado; `61,12` não é
   interpretado por gramática de subscritos sem sinalizar a perda de tipografia.
9. Bloco rodape com aparência de índice gera residual/pendência observável.
10. O parser conserva spans e hashes e nunca usa sufixo físico como destino.

## Baseline executado offline

Executado `parse_page(..., profile="generic-literal-experimental")` nos 13
arquivos antes da especialização PO. Nenhum artefato do banco foi escrito.

| Arquivos | Candidatos por página | Residuais por página |
| --- | --- | --- |
| PO016/771,772,877 | 78, 99, 54 | 2, 2, 3 |
| PO017/885,886,887 | 0, 0, 0 | 12, 9, 7 |
| PO021/850 | 0 | 2 |
| PO022/313,314,315,316,317,318 | 1, 0, 0, 0, 0, 3 | 20, 10, 3, 7, 6, 3 |

A cobertura sintática de PO016 ficou perto de 98%, mas a segmentação e a
atribuição estão erradas. A primeira unidade de 771 transforma
`1, 1-13, 14, 16` de Genèse em `references_raw`, e a segunda concatena o destino
`10` e os pontilhados à citação seguinte. Este é um controle negativo útil:
aumento de cobertura não demonstra qualidade. PO022/318 concatena verbetes
através de `cf.`. As contagens são baseline histórico, não resultado do novo
perfil PO a ser implementado.

## Fontes exatas da inspeção

| Volume/arquivo físico | Arquivo OCR | SHA256 |
| --- | --- | --- |
| PO016/771 | `teste/PO016/text/a13b550f-f943-4c78-8d96-f28937ee0dc8-771.txt` | `efc362d019a08aa7e2f1a0926185be5ff6af30e2300f9ea79ca95864020949b8` |
| PO016/772 | `teste/PO016/text/a13b550f-f943-4c78-8d96-f28937ee0dc8-772.txt` | `942f9d04a61a2708ad039806e8bb43d4ce7dc1e4e828e9f740f6ce843a15972f` |
| PO016/877 | `teste/PO016/text/b43685fd-6cbe-49e2-9dd3-87cf38a31a4d-877.txt` | `af7548624df87283e2e317e691f225b7cd2406f0ef6508dcd440e6a0bee352ce` |
| PO017/885 | `teste/PO017/text/f06319d9-2073-4044-8357-c88185a2b931-885.txt` | `4ed5c3ef641779ab63f0ec25e0096eddf8c1b208e66f726183c2e8ea451169ef` |
| PO017/886 | `teste/PO017/text/f06319d9-2073-4044-8357-c88185a2b931-886.txt` | `34ad947d922e589757f3a23788e59ffa70c0e04116c37ef2f93baf1adfd31bef` |
| PO017/887 | `teste/PO017/text/f06319d9-2073-4044-8357-c88185a2b931-887.txt` | `276c7abdf2788ba19544d304a58237dae5f5237493253a7c65ad69daca73c4f2` |
| PO021/850 | `teste/PO021/text/2e8903be-9e03-4337-8c2d-25dad00e6187-850.txt` | `aa22de75bc4a44bd8017ff86b0cf341dfec3b3de50711399424f55ce1e4cc26c` |
| PO022/313 | `teste/PO022/text/48338044-d88b-47b6-9133-5d327e80b571-313.txt` | `f82fc75b3543e807f4d6d8898994026d26786c923408e34102839f2cabc299d7` |
| PO022/314 | `teste/PO022/text/48338044-d88b-47b6-9133-5d327e80b571-314.txt` | `d0219f0a795d1be5dc1bb6218250e2478a11621f49067b92c452845e315782c3` |
| PO022/315 | `teste/PO022/text/48338044-d88b-47b6-9133-5d327e80b571-315.txt` | `89dd36f3ab5ee54f8377228d228205a068c40bf2917681d08eae17c82c03c2ae` |
| PO022/316 | `teste/PO022/text/48338044-d88b-47b6-9133-5d327e80b571-316.txt` | `9d8d3ca70069901bbb2785f7d0a3f54c3dffc21f8a4b19d6fa83e7011dd0b1e5` |
| PO022/317 | `teste/PO022/text/48338044-d88b-47b6-9133-5d327e80b571-317.txt` | `4ed9c17f4b7326c5b254b8b62798f595264e0ba82e23f7ba0f06d16ea494c4b0` |
| PO022/318 | `teste/PO022/text/48338044-d88b-47b6-9133-5d327e80b571-318.txt` | `c8742623b06a7e13957528a886ddd7478e7ea4cc260a5e63d9b9d9c2953133bf` |
