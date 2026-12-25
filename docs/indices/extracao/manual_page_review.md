# Ingestão e revisão de páginas escolhidas manualmente

O seletor `--page` usa o número físico do arquivo, não a página/coluna impressa.
Os pares continuam sendo resolvidos em `teste/VOLUME/images/*-NNN.png` e
`teste/VOLUME/text/*-NNN.txt`, inclusive quando os nomes contêm UUIDs.

```bash
python sample.py --root ./teste --db ocr.db --append \
  --volume PG002 --page 377 --page 489 --session "gold manual" --dry-run

python sample.py --root ./teste --db ocr.db --append \
  --volume PG002 --page 377 --page 489 --session "gold manual"

python review.py --db ocr.db --port 5001
```

Abra `http://127.0.0.1:5001/pages`. Também há um link **Revisar página** na
revisão individual de cada linha. O banco indicado em `--db` é usado tanto para
leitura quanto para salvamento.

`--page` pode ser repetido, exige exatamente um volume e ignora o sorteio e a
cota de `--per-volume`. Se faltar qualquer par solicitado, a execução falha antes
de criar uma sessão ou ingerir outras páginas. Páginas já presentes são informadas
e ignoradas; suas linhas e revisões são preservadas. O `--dry-run` funciona também
quando o banco ainda não existe e não o cria. Use `--report caminho.json` para
registrar páginas planejadas, inserções, conflitos e erros.

As regras de processamento existentes continuam valendo: o modelo de segmentação
é `migne`, páginas com menos de dez linhas são ignoradas e o modo funcional de
pré-processamento é `adaptive_soft`. `--tesseract-lang` e `--tessdata-dir` continuam
sendo opções do recálculo, não da segmentação inicial. A imagem e seu `.txt`
correspondente precisam existir.

## Revisão

- O facsímile recebe o mesmo deskew usado para calcular os bboxes. O destaque e
  a imagem compartilham coordenadas SVG e escalam juntos no zoom.
- Hover destaca uma linha em azul; clique, toque ou foco mantém a linha ativa
  em amarelo. O zoom centraliza a linha ativa.
- Cada linha tem crop, versões OCR disponíveis, editor e ações de aprovar,
  corrigir ou rejeitar. O salvamento mantém a página aberta e avança para uma
  linha ainda não revisada. Textos alterados em outros editores são preservados.
- Erros de salvamento mantêm o texto no editor. Sair com alterações não salvas
  ou um salvamento em andamento aciona o aviso do navegador. Enquanto a linha é
  salva, seu editor e todos os botões que alteram seu texto ficam bloqueados.
  O texto salvo é normalizado em NFC.
- A revisão pode começar em `pending`, sem executar `infer.py` antes. Uma linha
  aprovada certifica a transcrição daquele recorte, não limites de verbetes.
- O progresso inclui linhas aprovadas, corrigidas e rejeitadas. Uma imagem
  ausente ou bbox inválido gera aviso, sem impedir a leitura das transcrições.
- Bancos antigos sem `line_versions` podem ser revisados usando os textos
  Tesseract/Qwen disponíveis, sem criar a tabela de versões.

## Exportação de gold

```bash
python export_training.py --db ocr.db --mode lines \
  --reviewed-only --per-volume 10000 --out ./gold_manual
```

`--reviewed-only` seleciona apenas `approved`/`corrected` com `reviewed_text`
não vazio, sem exigir score ou consenso automático. Também funciona em `bundles`.
Os limites, filtros de texto/imagem e regras de composição de cada modo continuam
valendo; em `lines`, a cota `--per-volume` pode amostrar o conjunto revisado.
A seleção padrão permanece igual quando a opção não é fornecida. O modo `lines`
exige um destino inexistente ou um diretório vazio, com ou sem `--reviewed-only`.
Um destino com arquivos é recusado antes da exportação, preservando todo o seu
conteúdo. Use um novo `--out` para cada conjunto, inclusive ao repetir uma exportação
interrompida. Isso evita que arquivos antigos sejam incluídos no treino por engano.

## Validação local

Use um banco temporário para testar ingestão, revisão e exportação. Neste ambiente,
suba o Flask e rode Playwright pelo Native Lab para compartilhar o mesmo localhost.
Não use o banco principal como fixture de testes.

```bash
python -m pytest -q tests/test_sample_ingestion.py tests/test_review_pages.py \
  tests/test_review_tesseract_filter.py tests/test_review_nfc_storage.py \
  tests/test_export_training.py
```

O review é Flask com templates e assets diretos: não requer o build Astro/Pagefind
de `web/`.

Para a regressão de salvamento no browser, abra uma página local com linhas e
execute a função de `tests/browser/review_page_save_regression.js` com
`browser_evaluate` do Playwright. O teste simula resposta atrasada, falha de rede
e retry, sem gravar no banco; verifica o bloqueio das versões, prevenção de envio
duplicado e aviso ao sair com trabalho pendente.
