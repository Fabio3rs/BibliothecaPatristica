# Índices por livro/interrogação e letra/título

Campanha mecânica de 2026-11-06, incorporada ao catálogo experimental ativo.
Não houve inferência, alteração de OCR ou escrita nos bancos canônicos.

## Resultado incorporado

| Volume | Arquivos do índice | Registros | Com candidato físico | Sem candidato |
| --- | --- | ---: | ---: | ---: |
| PL096 | 298–301 | 227 | 221 | 6 |
| PG095 | 545–557 | 548 | 218 | 330 |
| Total | 17 arquivos | 775 | 439 | 336 |

Os registros geraram 478 ligações registro–arquivo. PG095 preserva as ocorrências
gregas e latinas separadamente: esses números não equivalem a conceitos únicos.
Todos os 775 registros têm spans de proprietário e referência conferidos contra
o OCR atual; isso não certifica a transcrição nem a atribuição editorial.

O catálogo passou de 376.850 para **377.625 registros**, de 293.288 para
**293.727 com candidatos**, de 83.562 para **83.898 sem candidatos** e de
791.933 para **792.411 ligações**. Há registros em **259 dos 407 volumes/partes**.
A cobertura candidata é 77,78%; a inclusão de material ainda pendente mudou o
denominador. Não é uma medição de precisão ou recall contra o impresso.

Resultado selecionado:
`data/index_catalog/internal_sections_20261106_004/`.
As rodadas `001`, `002` e `003` são diagnósticas e não foram incorporadas.

## Convenções e evidências

PL096 usa referências prefixadas como `(Lib. II, interrog. 45.)`, `(I, 12.)`
e `(II, 15, 16.)`. As proposições aparentemente contraditórias após o prefixo
pertencem à mesma entrada. O parser conserva ambas e todos os números citados.
O corpo do *Antikeimenon* foi pesquisado nos arquivos físicos 302–356,
com contexto de livro fornecido por abertura explícita ou cabeçalho.
`Alias` não substitui a numeração principal das interrogações.

PG095 organiza os *Sacra Parallela* por letra e título, com versões grega e
latina. Ordinais gregos em um bloco marginal só são associados ao bloco textual
imediatamente seguinte, sem saltar conteúdo intermediário. A numeração editorial
da página diante de um ordinal não inicia uma nova referência.
O índice termina dentro do arquivo 557, antes de `ΙΩΑΝΝΟΥ ΤΟΥ ΔΑΜΑΣΚΗΝΟΥ`;
o texto da obra começa mais abaixo, em `ΣΤΟΙΧΕΙΟΝ Α.`. A busca dos títulos nesta
campanha está limitada aos arquivos 557–848 deste volume.

Fac-símiles examinados durante o desenvolvimento:

| Imagem local | Evidência observada |
| --- | --- |
| `teste/PL096/images/PL096-298.png` | Abertura, prefixos de livro/interrogação e proposições pareadas |
| `teste/PL096/images/PL096-347.png` | Interrogação XLV do livro II: Abba/Pater, compatível com o índice |
| `teste/PG095/images/PG095-545.png` | Abertura bilíngue; títulos I–XXVIII / ordinais gregos |
| `teste/PG095/images/PG095-557.png` | Transição índice/obra e título I sobre a Trindade |
| `teste/PG095/images/PG095-570.png` | Título VI sobre anjos que pecaram e são castigados |

`visual_checks.json` registra IDs, rótulos, referências e arquivos dos três
destinos conferidos, correspondentes a cinco registros por causa do bilinguismo.
É uma conferência visual pelo agente durante desenvolvimento, não revisão humana
nem amostra independente para estimar precisão.

## Proteções e limites

- Referências internas nunca são tratadas como números de arquivo físico.
- Citações a outro livro dentro da prosa não alteram o livro ativo.
- Títulos bíblicos como `Tit. II, 10` não são aberturas de divisão.
- Uma nova letra no corpo invalida contexto antigo da língua paralela.
- Regressões na sequência das letras preservam o texto e geram diagnóstico,
  sem adivinhar a letra correta. Isso evita ligar uma leitura `A` depois de
  `K` aos títulos da seção alfa. A regra pressupõe uma seção alfabética contínua;
  obras que reiniciam a sequência exigem planos separados.
- Quando a mesma chave interna aparece em vários arquivos, todas as alternativas
  são mantidas com `same_internal_key_in_multiple_files`.
- Interrogações reconhecidas em blocos OCR `aparato_critico` ficam marcadas como
  tal; o tipo do bloco pode estar errado ou a ocorrência pode ser uma nota.
- O destino é a abertura da divisão. Não representa todas as páginas de uma
  passagem longa nem uma localização exata do trecho.

Persistem seis registros de PL096 sem candidato: I/76 (duas ocorrências),
II/71, I/153, I/145 e II/114. Há quatro registros com possível continuação;
o mecanismo ainda não reúne fragmentos entre páginas. Números suspeitos não
foram corrigidos pelo contexto.

Em PG095 permanecem remissões não numeradas (`Habetur in littera...` e equivalentes
gregos), ordinais/formas de cabeçalhos não reconhecidos e títulos fora dos limites
pesquisados. O arquivo 556 foi processado sem novos registros; isso não significa
ausência de conteúdo. Os resíduos estão no suplemento. A conservação de cada
caractere e a completude frente ao impresso ainda não foram medidas nesta seção.

## Implementação e reprodução

- `tools/indexing/internal_index_formats.py`: gramáticas literais, selecionadas
  pela família declarada no plano, sem lista fixa de volumes.
- `tools/indexing/internal_index_targets.py`: mapas de divisões internas,
  alternativas e evidências de abertura.
- `scripts/recover_internal_index_sections.py`: seleção dos arquivos, limites
  literais, execução paralela, suplemento SQLite e relatório de localização.
- `docs/fixtures/internal_index_sections.json`: limites e convenções examinados.

Execute a partir da raiz, com um diretório de saída novo:

```bash
python scripts/recover_internal_index_sections.py \
  --plan docs/fixtures/internal_index_sections.json \
  --catalog data/index_catalog/consolidated_search_20261106_001/search.sqlite \
  --out data/index_catalog/internal_sections_replay_001 --workers 2
```

O plano explícito é reexecutável mesmo depois de os volumes aparecerem no catálogo.
O catálogo de entrada é aberto somente para leitura. O script escreve apenas no
novo diretório. Limites de caracteres são recalculados pelas expressões literais;
se a correção do OCR mudar essas expressões, ajuste o plano. Hashes são evidência
de versão, não uma proibição de ler OCR corrigido.

Artefatos: `plan.json`, `regions.jsonl`, `body_manifest.jsonl` (fontes e hashes
de todas as páginas do corpo), `target_anchors.jsonl`, `localization.json`
(inclui pendências, conflitos de contexto e hashes do código) e `extraction/`
(SQLite, execução por página, regiões e resíduos).

Incorporação realizada nesta rodada:

```bash
python scripts/consolidate_index_search.py add-supplement \
  --db data/index_catalog/consolidated_search_20261106_001/search.sqlite \
  --supplement data/index_catalog/internal_sections_20261106_004/extraction/search.sqlite
python scripts/consolidate_index_search.py report \
  --db data/index_catalog/consolidated_search_20261106_001/search.sqlite
python scripts/consolidate_index_search.py verify \
  --db data/index_catalog/consolidated_search_20261106_001/search.sqlite
```

Não reincorpore automaticamente outra execução sobre as mesmas ocorrências:
mudanças de interpretação ou de OCR precisam ser reconciliadas; a importação
recusa conflitos em vez de substituir registros silenciosamente.

Validação: 69 testes focados passaram, incluindo contexto entre páginas,
ambiguidade de destinos, limites literais, regressões negativas e replay com volume
já cadastrado. A verificação global preservou todos os registros/vínculos anteriores,
confirmou arquivos de destino existentes e `quick_check=ok`; FTS contém 377.625 linhas.

## Próximos alvos

Restam 148 volumes sem registros: sete com sinais de índice, 128 apenas com outros
materiais editoriais detectados e 13 sem sinais. Os sete são PG031, PG065, PG130,
PG150, PG160, PL129 e PL148. A próxima ampliação de cobertura pode atacar PG031
e PG065. Para aprofundar os volumes desta rodada, priorizar remissões explícitas
de PG095 e continuações de PL096, preservando as pendências de OCR separadas.

Atualização posterior: PG031/PG065 foram incorporados na campanha
[de regras e seções narrativas](ordinal_index_sections.md), acrescentando 263
registros com candidatos. O catálogo passou a 261 volumes; os números anteriores
deste documento descrevem a rodada PL096/PG095.
