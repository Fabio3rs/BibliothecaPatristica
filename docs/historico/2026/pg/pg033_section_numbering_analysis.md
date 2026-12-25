# PG033 — paginação beneditina por seção

Experimento de 2026-11-06, sem alterações de OCR, SQLite original, resoluções ou
resolvedores de produção. Reutiliza `experiment_internal_section_map.py`; não
introduz outro algoritmo de localização.

## Convenção e limites conferidos

O fac-símile **PG033/828** mostra o fim do trabalho anterior na parte superior;
`INDEX RERUM` começa somente abaixo. O aviso diz:

> Paginæ sunt editionis Benedictinæ quarum seriem typis crassioribus expressimus in textu. Numerus Romanus dissertationes, Arabicus contextum et notas designat.

Portanto, os números de cabeçalho Migne não são os destinos deste índice. A série
arábica está impressa em números grandes no texto latino paralelo. Os chamados
numéricos sobrescritos, os parágrafos romanos e as citações bíblicas são outras
camadas. O piloto não usa posições bbox nem converte o sufixo físico em página.

O fac-símile **PG033/869** conserva doze entradas nomeadas (`Voluntas` a `Zythus`)
e um fragmento vindo de868 **acima** do título `ORDO RERUM`. A regra anterior
828–868 corta cedo demais. O próprio OCR já conserva esse material. Os dois
blocos do índice em869 são os intervalos brutos `[198,1046)` e `[1125,1978)` no
snapshot examinado; em828, os verbetes começam nos blocos `[3200,4971)` e
`[5051,6825)`. Os hashes correspondentes estão em `editorial_evidence.json`.

Esses offsets são evidência do snapshot, não constantes para fontes corrigidas.
A rotina de evidências reencontra os textos e calcula os spans novamente. O mapa
mantém o consumo da auditoria antiga em828–868;869 precisa de extração/auditoria
regional renovada antes de integrar sua população. Não se deve ampliar o limite
numérico da regra e incluir o catálogo inteiro da parte inferior.

## Piloto mecânico e ganho controlado

Perfil: `docs/data/pg033_benedictine_text_map_v1.json`.

- Destinos físicos397–449, números editoriais186–228, com229 como limite final.
- Três âncoras visuais:186@397,202@417,229@449.
- As janelas preservam todos os arquivos entreN eN+1, incluindo o arquivo deN+1.
- Texto principal `latino` e, explicitamente neste perfil, `misto`; aparato crítico,
  notas e cabeçalhos continuam fora do conjunto de marcadores de texto.
- Cada ocorrência conserva origem/hash/span, número impresso, conjunto anterior,
  candidato novo e estado de qualidade separado. Nenhuma promoção automática.

| Medida | Latino apenas (`map_002`) | Latino e misto (`map_003`) |
|---|---:|---:|
| OCRs de destino lidos |53|53|
| Números solicitados |43|43|
| Números com janela delimitada |14|16|
| Ocorrências do índice examinadas |670|670|
| Ocorrências com janela candidata |243|279|
| Ocorrências com limite pendente |427|391|

As279 ocorrências finais distribuem-se em231 janelas de dois arquivos e48 de
três.73 não tinham candidato anterior;206 têm conjuntos disjuntos dos antigos
cabeçalhos. São candidatos, sem certificação geral da atribuição ao verbete.

O ganho de36 ocorrências veio de uma correção mecânica de classificação:
**PG033/431 já contém214 no OCR**, mas o bloco é `script="misto"`, pois inclui
uma citação grega dentro do texto latino. O filtro anterior o ignorava. A imagem
confirma214 grande. A configuração opt-in evita abrir indiscriminadamente todos
os blocos mistos de outros volumes. As duas janelas recuperadas são213 e214.

`map_001` é um probe inicial menor186–201, sem cadeia longa suficiente; não deve
ser somado aos resultados. `map_002` serve ao comparativo; `map_003` é o final.

## Romanos exigem contexto: contraexemplo confirmado

A interpretação do aviso não pode virar a regra universal “todo romano é página
das dissertações”. Em828 está impresso:

> Abrenuntiationum forma,304,VII, et305,VII etVIII.

Em **PG033/538**, os números beneditinos304 e305 aparecem no *Monitum*, com o
parágrafo **VII** discutindo justamente os ritos de abrenunciação. Nesse caso o
romano após o arábico é uma subdivisão local. O numeral304/305 também está no OCR
em texto principal misto, outro motivo para não restringir toda a obra a latino.

A varredura delimitada encontrou230 padrões `arábico, romano` nas42 páginas
828–869. Eles são uma **fila de classificação**, não230 pares página/parágrafo:
alguns representam referências independentes ao texto e às dissertações. Não
transformar todos esses romanos em números de página nem herdar todos como
parágrafos. O perfil atual não resolve a série romana.

## Conferência visual e limites

Foram vistos12 fac-símiles, registrados com SHA256 em `visual_review.json`:
828,869,397,417,449,401,431,434,408,425,426,538.

- Amostra sorteada antes da conferência: seed33,434 e408.434 continua o texto sem
  novo marcador grande; isso não indica omissão.408 contém195 impresso, ausente
  no OCR atual: permanece pendente, sem inserir leitura manual no mapa.
-209 em425–426 foi conferido:425 trata do mês Xanthicus e da ressurreição;
 426 continua o paralelo criação/ressurreição antes de210. A entrada `Xanticus`
  em869 cita209, confirmando um vínculo fora da população antiga da auditoria.
-189 em401 aparece no trecho sobre Judas, preço de sangue e *abominabile pretium*,
  coerente com `Abominabilis` em828. A falta de cadeia suficiente mantém algumas
  janelas anteriores a202 pendentes; a conferência não reduziu o limiar global.

O piloto ancora a **série do texto**. O aviso também inclui notas, mas a distribuição
completa das notas históricas pela edição Migne ainda não foi auditada. Não tomar
estas janelas como prova de cobertura integral de qualquer referência ao aparato.
As conferências são pequenas e dirigidas, sem estimativa de precisão ou recall.

## Reexecutar

Após uma correção do OCR de destino, execute com saída nova:

```bash
python scripts/experiment_internal_section_map.py \
  --profile docs/data/pg033_benedictine_text_map_v1.json \
  --audit data/index_entry_parser/header_target_audit_002/audit.sqlite \
  --seed 33 --sample 2 \
  --out data/index_entry_parser/section_maps_pg033_after_ocr_001
```

Alterações do índice pedem renovar a extração e auditoria, passando o novo banco.
Mudança de aviso, âncora ou imagem interrompe a execução e exige revisão; não
atualizar hashes cegamente. Saídas: `map.json`, `map.sqlite` emWAL, `summary.json`,
`config.json` e `report.md`.

Para regenerar as evidências locais e a fila contextual de romanos:

```bash
python data/index_entry_parser/section_maps_pg033_001/rebuild_evidence.py \
  --out data/index_entry_parser/section_maps_pg033_evidence_after_ocr_001
```

Esse utilitário não declara automaticamente que um fac-símile novo continua
confirmando a observação anterior. Ele exige citações únicas, recalcula spans e
hashes e preserva candidatos não classificados. O registro visual permanece
vinculado às imagens efetivamente vistas.

Próximos alvos: incorporar a região superior869 sem o catálogo; reconstruir as
subdivisões locais antes de abordar os romanos; estender a série arábica por
intervalos com âncoras e limites explícitos; estudar em separado a continuidade
das notas. Recuperação de195 no OCR fica para a campanha de fontes adiada.

Validação: **21 testes passaram** (`test_internal_section_map_experiment.py` e
`test_parser_target_experiment.py`). A checagem adicional do piloto conferiu
**762 spans literais em 85 fontes distintas**, sem divergências, e todas as
670 ocorrências estavam atuais e dentro do escopo declarado. Resultados em
`evidence_checks.json`; evidências regionais finais em
`section_maps_pg033_001/evidence_002/editorial_evidence.json`.
