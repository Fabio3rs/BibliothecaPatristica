# Formatos adicionais de PO010, PO014 e PO015

Inspeção offline em 2026-11-05 de onze arquivos OCR. Este catálogo documenta
leitura do XML atual, sem nova conferência dos fac-símiles e sem acesso ao banco.
Os `bbox` não foram usados. Exemplos são literais; sua interpretação pode exigir
uma declaração editorial em outra página. Não são resultados de precisão nem
autorização para importar candidatos.

## Famílias e ownership

| Volume/físico | Família observada | Tratamento recomendado |
| --- | --- | --- |
| PO010/145 | Table alphabétique des matières; santos, datas, menológios e página/linha | Perfil calendárico próprio; nunca tratar todo numeral como página |
| PO010/168 | Table des mots syriaques; OCR sem locators nas linhas | Preservar resíduo; não associar nomes a números de cabeçalho |
| PO010/292 | Calendrier d'Abou'l-Barakat; índice de santos e festas | Datas no assunto, locators finais e subentradas por travessão |
| PO014/853 | Table analytique des matières; milagres ordenados e resumos narrativos | Sumário da pipeline geral, fora da extração alfabética |
| PO014/858 | Index to the Letters of Severus and Appendix | Onomástico inglês/grego, ranges e subentradas |
| PO014/863 | Addenda and corrigenda | Boundary explícito; não extrair como verbetes |
| PO014/868 | Table des matières du tome XIV | Sumário de fascículos; fora da extração alfabética |
| PO015/293,295 | Table des citations bibliques | Perfil bíblico separado, dois sistemas de locators |
| PO015/297,299 | Table des noms propres; grego | Lemas compostos, grupos numéricos separados por ponto e vírgula |

O título `TABLE ANALYTIQUE DES MATIÈRES` não basta para reconhecer índice
alfabético. Em PO014/853, `ONZIÈME MIRACLE ... 107-111` e `DOUZIÈME MIRACLE ...
111-115` introduzem resumos de episódios com números `1.`, `2.`, etc. Esses
números enumeram o enredo, não destinos. Em PO014/868 o subtítulo `DU TOME XIV`
e a sequência `FASC. I`, `FASC. II` distinguem o sumário dos índices de lemas.
Uma palavra `Errata` numa linha do sumário não deve fazer o parser classificar
todas as linhas seguintes como errata; a região já pertence ao sumário geral.

## PO010: calendário não é lista simples de páginas

PO010/145 declara explicitamente:

> Nous indiquons, en général, la date de la fête, le ménologe (1 à xii) qui la porte, la page et la ligne. Les chiffres gras indiquent qu’à cette page on trouve une note sur le saint correspondant.

Assim, em `Acace, 10 mai, i, 16₇.`, `10 mai` é a data, `i` identifica o
menológio e `16₇` separa página 16 e linha 7. Não chamar `i` de tomo. A
distinção em negrito pode ter sido perdida no XML e exige verificação visual;
não inferi-la a partir da fonte normal transcrita.

Outros exemplos que devem permanecer literais:

- `Abba 23₉`: nome sem vírgula; página/linha em subscrito.
- `Adra, prêtre, 25₁₋₆. — diacre 26₂`: intervalo de linhas, seguido de subentrada.
- `Abou-Qorrah 70, note 15.`: nota, não página 15.
- `Abraham de Nephtar, 13 mars, vi, 73₁₃, auteur ascétique, nestorien, du milieu du VIe siècle.`: descrição posterior à referência.
- `Abi Qurrah 130₉. V. Siméon de Zaïtê.`: material e remissão coexistem.
- `‘Abd al-Mesîh ... cf. Anal. Boll., t. V, p. 4-52.`: referência bibliográfica externa, não um destino no volume.

A entrada de Abgar atravessa blocos: um termina em `— Dédicace du temple` e
o seguinte começa `d’Abgar, 2 sept., iii, 45₇`. Registrar continuidade pendente
é melhor que atribuir esse último locator a Ablaï, que começa logo depois.

PO010/168 tem duas listas siríacas e letras marginais, mas os blocos de corpo
transcritos não contêm locators numéricos. Isso não prova que a impressão não
os possuía. O parser deve devolver resíduo/ausência de locator, sem inventar
páginas nem alinhar nomes com a numeração `158` do cabeçalho.

PO010/292 possui parágrafos separados por verbete e datas de dois calendários:

> Honorius, empereur, 15 hatour (10 nov.), 14.

O locator final é `14`; `15` e `10` são partes da data. Há casos como
`Huras, 26 babeh (23 oct.), 13 note.`, `Isaac de Hounin, 22 barmondah (17 avril),
25, note du 19.` e `Irène, sœur d'Athanase, 2 ou 3 hatour (29 ou 30 oct.), 13
note et 14.`. `note du 19` pode remeter à nota de uma data, não à nota número
19. Preservar a qualificação sem a converter automaticamente.

`Jean-Baptiste` continua em outro parágrafo iniciado por `— décollation`.
O pai é plausível, mas deve ser uma ligação explícita e auditável; uma regra
que sempre reinicia o pai em linha em branco perderia essa continuidade.

## PO014: nomes, abreviações e subentradas

PO014/858 tem entradas que terminam em ponto e spans de várias linhas:

```text
Eugenia, deaconess and archimandritess,
443, 444.
Hippocrates, scholastic of Alexandria, 144-
151.
```

`bp.`, `presb.`, `archim.`, `Epistulae` e referências a obras citadas não são
fronteiras de verbete. `Eleutheropolis. 255.` e `Georgia, patrician. 291.` mostram
que ponto também substitui vírgula antes do locator. Manter `144-\n151` no raw,
com leitura normalizada separada se necessário.

`Epiphanius, bp. of Tyre, 153, 154.` é seguido por `— Isaurian bishop, 351.`;
o travessão repete o nome, mas identifica outra pessoa. Preservar ambas as
unidades e o pai contextual sem fundir as ocorrências materiais. O mesmo ocorre
com Gregory e John. `Isaac, scholastic, 119, 120.` e `— Monastery of, 308-310.`
mostram que a subentrada pode mudar o tipo de entidade.

`Ephesus, 344; Synod of (431), 135; (449), 92, 94-97.` mistura locators e anos
descritivos. `John ... (I), 42-44` e `(II), 42-44` usam algarismos romanos para
desambiguação de pessoas. Não são tomos. `461 (?)` deve preservar a dúvida.

O cabeçalho combina `846` e `[482]`: essas duas paginações da página do índice
não identificam, por si sós, o namespace de todos os destinos. Não usar o
sufixo físico 858 para deduzir paginação editorial.

## PO015: nomes gregos e tabela bíblica são formatos diferentes

PO015/293 informa que os destinos usam a paginação entre colchetes do
fascículo e que itálico significa simples alusão. O OCR não preserva essa
tipografia de forma suficiente para reconstituir o atributo em todas as linhas.

```text
GEN., I, 1. . . . . . . . . . . . 32, 4
— — 14. . . . . . . . . . . . 31, 10
```

O lado esquerdo é referência bíblica, o direito é locator do texto. O padrão
direito é compatível com página/linha, mas a nota citada só explicita a página;
uma interpretação canônica de linha deve citar a convenção adequada, não apenas
a regex. Dotted leaders são uma fronteira sintática útil. Não interpretar
`I, 1` como duas páginas nem levar `32, 4` para capítulo/versículo.

PO015/295 contém `ISA., LIII, 5-6 b.`, `— — 7-8 a.`,
`JEREM., XXXVIII (XXXI), 31-32` e linhas apenas com travessões à esquerda.
Preservar os versos com subdivisões, numeração alternativa, repetições e
intervalos abertos `s.`/`ss.`. A mesma abreviação à direita qualifica o
locator de destino; não presumir que todo `ss.` seja versículo bíblico.

PO015/297 e 299 são onomásticos:

```text
Ἀαρών 28, 2; 34, 1; 50, 2; 78, 12; 79, 10;
83, 12.
Ἀδάμ 29, 3, 4; 30, 2; 31, 5, 11; 33, 11, 12;
56, 11; 81, 4, 5; 96, 8.
```

Um novo grupo começa após `;`; a vírgula organiza o locator dentro do grupo.
Não achatar a primeira sequência para páginas `[28,2,34,1,...]`. Há nomes
compostos como `Ἀρταξέρξης ὁ μακρόχειρ` e `Γάϊος Ἰούλιος Καῖσαρ`, portanto
primeira palavra não é necessariamente o lema completo.

`Ἀλέξανδρος 98, 11, 12 (cf. Πτολεμαῖος 9ᵃ).` contém remissão qualificada dentro
da entrada. `9ᵃ`, `11ᵃ` e `8⁰` não devem virar novas páginas. A forma
`Ὥρ 79 10.` em 299 perdeu a vírgula: manter ambiguidade, não inventar separador.
Na entrada longa Χριστός, `33, 14, 34, 8` pode conter pontuação faltante; não
forçar todos os números após a primeira vírgula a serem linhas. A ocorrência
`66, 10 (Χ. Κυρίου)` é uma qualificação interna, não início de outro lema.

## Casos de regressão sugeridos

1. PO010/145: distinguir data/menológio/página/linha; manter `note 15`, `V.` e `cf.` externo.
2. PO010/168: produzir zero associações materiais a partir do corpo sem números.
3. PO010/292: refs finais de Honorius; travessão após linha em branco preserva continuidade pendente.
4. PO014/853,863,868: zero candidatos alfabéticos; registrar motivo de ownership.
5. PO014/858: Eugenia e Hippocrates multilinha; anos 431/449 não são destinos.
6. PO014/858: subentradas de Epiphanius e Isaac preservadas e separadas.
7. PO015/293,295: separar `lhs_raw` bíblico de `references_raw` após leaders, sem herança não verificada.
8. PO015/297: Aaron e Adam multilinha preservam a pontuação dos grupos.
9. PO015/297: nomes gregos compostos; `cf. Πτολεμαῖος 9ᵃ` não termina antecipadamente a entrada.
10. PO015/299: Χριστός continua pelas linhas; `Ὥρ 79 10.` fica ambíguo.

## Fontes e hashes SHA-256

Os arquivos estão em `teste/{volume}/text/{nome}`. Hashes registrados após a
leitura; nenhuma fonte foi modificada.

| Volume | Nome | SHA-256 |
| --- | --- | --- |
| PO010 | 443f655a-b94b-49bb-80b3-0f73fa3f93da-145.txt | 2ea053cae43b075be5fdb83fd9d27ecccf4dd73ff1c8388662cf216ac56004c0 |
| PO010 | 443f655a-b94b-49bb-80b3-0f73fa3f93da-168.txt | f424ec84b97f7e65fc1f4f7eaeba8f35b19c74a91f53241618a77e16d3185a8a |
| PO010 | f7dd0ba1-7827-4d85-8408-0ea9341b1b94-292.txt | ebd894b8a6527f104ef5c3b3e159e2c9bbbc19e4a478105104b7420624c5adfb |
| PO014 | 740adcbf-b82c-420a-9452-141b681730bc-853.txt | 4fe1e3e00efaa987e3911078e6c43bc78f7138ed8657009cb439419593116683 |
| PO014 | 740adcbf-b82c-420a-9452-141b681730bc-858.txt | 9d93f01554aa90548843a5509b44c67b55a359904df4f78d9d1bdefb9d698387 |
| PO014 | 740adcbf-b82c-420a-9452-141b681730bc-863.txt | c7e73c2dfde7d06576d73013031ba527a778d7a491d89c41f7b77501afe81347 |
| PO014 | 740adcbf-b82c-420a-9452-141b681730bc-868.txt | 0828d470e56636315b46a3351cf695f5817eb3a35f8a990010561c8c620dc15f |
| PO015 | 127a4528-a58f-4ad4-8e84-43f9817c2384-293.txt | 938025f6e9d5c5cce24e4403d4a79d4430a28da5e90abe6c4fb830057a52508b |
| PO015 | 127a4528-a58f-4ad4-8e84-43f9817c2384-295.txt | 8c94bcab4f1c865481c43e7edaab40fe85e793e63178851475e7768594796b3c |
| PO015 | 127a4528-a58f-4ad4-8e84-43f9817c2384-297.txt | 3d054e602f6f2a5acf76f18690cdc87221f7968dd9fc1aabbd5b9c714fb5be6a |
| PO015 | 127a4528-a58f-4ad4-8e84-43f9817c2384-299.txt | 247ddfeb5b44b7a5bbc3dbd9c14e164c4757a8b6659c9692520acc966248c9cf |
