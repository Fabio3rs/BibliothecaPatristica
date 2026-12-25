# Correções do banco a partir das extrações literais

## Lote aplicado em 2026-11-04

Banco atualizado: `data/alphabetical_indices.db`.

As extrações `literal20_gpt54_001` e `literal20_001`, já realizadas pelo usuário,
foram comparadas entre si, com o OCR e com os registros atuais do SQLite. O lote
corrige **atribuição de referências a lemas**, sem localizar páginas de destino.
Nenhuma chamada de API, agente ou inferência adicional foi executada.

| Volume | Arquivo físico do índice | Referências reatribuídas | Verbetes separados criados |
|---|---:|---:|---:|
| PG113 | 653 | 67 | 51 |
| PG148 | 739 | 24 | 16 |
| Total | 2 arquivos | 91 | 67 |

Os fac-símiles integrais dessas duas páginas foram inspecionados durante a
revisão. A aplicação ficou restrita aos casos corroborados pelos critérios abaixo;
não houve correção manual de grafias, números ou associações ambíguas.

Exemplos concretos:

- PG113: `Murgule, 128` estava ligado ao registro concatenado `Mundraga,`.
- PG113: as referências `126`, `127` e `147` de `Nicomedia` também estavam
  nesse registro concatenado; agora pertencem ao verbete separado.
- PG113: `Rhegii pons, 139` estava ligado a `Rastoiza,`.
- PG148: `Charybdis, 241, 860, 1039` estava ligado ao registro `Cavaler`.

O texto integral de cada novo verbete é conservado, mas a transferência pode ser
**parcial**: números repetidos no registro concatenado continuam nele até uma
revisão específica. Portanto, um novo verbete com várias referências no texto
pode ter recebido apenas algumas associações normalizadas. Isto não certifica
extração completa, nem autoriza importar automaticamente todo o DTO literal.

## Por que esses casos puderam ser aplicados

O script `scripts/apply_literal_index_repairs.py` exige:

1. Duas respostas arquivadas distintas, válidas pelo schema, com hashes de
   resposta/checkpoint e das mesmas fontes OCR/imagens conferidos.
2. Concordância sobre o texto completo de um verbete independente. Cabeçalhos
   isolados `A`–`Z` podem agrupar esses verbetes; filhos de verbetes, seções com
   contexto herdado e continuações ficam excluídos.
3. Correspondência integral e única com o OCR, sem conflito de spans, dentro de
   um bloco `texto_principal`. Não usa bbox para decidir recortes ou associação.
4. Forma simples `lema, número[, número…]`, sem tomo, linha, intervalo ou outro
   qualificador. Isto é uma restrição deste lote, não um parser geral dos índices.
5. Um único registro antigo contendo o texto, e uma única ocorrência do número
   nele. A referência existente deve ser única, já classificada como página e
   sem campos de linha, coluna ou intervalo. A interpretação numérica é mantida.
6. Referência pendente, sem destino, sem vínculo bíblico, sem evidência de
   localização e sem localização editorial revisada.

A comparação literal mantém caixa, acentos e pontuação; apenas espaços e
quebras alfabéticas reconhecidas são tratados mecanicamente. A concordância de
modelos é evidência auxiliar, não substitui o vínculo verificável com o OCR.

O plano é reconstruído com o banco sob `BEGIN IMMEDIATE` antes de aplicar. Mudança
de fontes ou registros invalida o plano. Cada aplicação exige novos caminhos de
backup e auditoria. Reaplicar o mesmo plano é recusado.

## Preservação e auditoria

- Backup anterior à aplicação:
  `data/index_reextraction/db_repairs_20261104_001/main.before.sqlite`.
- Plano aplicado: `data/index_reextraction/db_repairs_20261104_001/plan_v2.json`.
- Relação legível de todas as mudanças, com IDs, lemas anteriores/novos e linhas:
  `data/index_reextraction/db_repairs_20261104_001/changes.csv`.
- Resultado da aplicação:
  `data/index_reextraction/db_repairs_20261104_001/main.apply.json`.
- Ensaio sobre cópia descartável:
  `data/index_reextraction/db_repairs_20261104_001/trial_v2.audit.json`.
  Os caminhos temporários desse ensaio já não existem; o backup principal acima
  permanece disponível.

`plan.json` e `trial.audit.json` registram a primeira versão mais restrita do
ensaio (26 referências), anterior ao suporte a cabeçalhos alfabéticos. Esse plano
não foi aplicado ao banco principal. Somente `plan_v2.json` foi aplicado.

A tabela adicional `alphabetical_literal_patches` contém 91 registros de
auditoria, com a referência e a entrada originais completas, a proposta e o hash
do plano. As entradas concatenadas antigas permanecem intactas; somente a
propriedade das referências selecionadas muda. Os novos verbetes recebem spans
de origem, hashes e ligação às respostas utilizadas. Sua ordem técnica é
acrescentada à seção para preservar os registros antigos; a posição física
permanece nos spans, sem fingir que a ordenação global foi reconstruída.

Foram preservados os IDs das referências e todos os campos numéricos. Não foram
criadas ou apagadas referências. As 91 continuam `unresolved`: a correção de lema
não demonstra o arquivo de destino. Probabilidades antigas ligadas à associação
anterior são zeradas para `NULL`, sem fabricar uma nova confiança. Bloqueios de
numeração/contexto são mantidos; apenas bloqueios de segmentação/origem não única
podem ser removidos mediante a nova evidência.

Os hashes antes/depois confirmam preservação integral de **1.042 referências com
destino registrado** e **2.151 registros de evidência de localização**, incluindo
as evidências existentes do Jev. O ensaio também comparou todas as entradas
originais e todos os campos das referências fora da lista explícita de alterações.
`PRAGMA integrity_check` e `PRAGMA foreign_key_check` passaram no banco principal.

## CLI e testes

Para preparar outro lote, usar caminhos novos e páginas previamente revisadas:

```bash
python scripts/apply_literal_index_repairs.py \
  --run data/index_reextraction/literal20_gpt54_001 \
  --corroborate-run data/index_reextraction/literal20_001 \
  --page PG113:653 --page PG148:739 \
  --plan data/index_reextraction/novo_lote/plan.json
```

O comando de planejamento abre o banco somente para leitura. A aplicação é
separada, explícita, transacional e exige backup:

```bash
python scripts/apply_literal_index_repairs.py \
  --plan data/index_reextraction/novo_lote/plan.json --apply \
  --backup data/index_reextraction/novo_lote/main.before.sqlite \
  --audit data/index_reextraction/novo_lote/main.apply.json
```

Não reutilizar o plano já aplicado. O adaptador inicial aceita apenas páginas
explícitas de PG113/PG148; outros volumes exigem revisão de suas convenções.

Validação executada: **120 testes passaram**, incluindo 13 novos testes de
reatribuição, proteção de evidências, cabeçalhos versus contexto herdado, fontes
alteradas, idempotência e rollback após falha durante a aplicação.

```bash
.venv/bin/python -m pytest -q \
  tests/test_apply_literal_index_repairs.py \
  tests/test_literal_reconcile.py \
  tests/test_repair_alphabetical_material.py \
  tests/test_multimodal_literal.py tests/test_multimodal_reading.py
```

## Próxima etapa

Há material aproveitável nas demais páginas, mas números repetidos, referências
deduplicadas pela extração antiga, lemas com continuação e namespaces editoriais
exigem regras/revisão adicionais. Não basta atribuir um número repetido ao
primeiro lema encontrado. PL010 e PG110 continuam exigindo preservação de edição,
tomo e página/linha; a concordância de PG040 é outro artefato, não uma lista de
destinos automaticamente resolvidos.

Antes de uma nova campanha Jev, reconstruir os candidatos mecânicos para as
referências modificadas: relatórios e resultados semânticos referentes ao antigo
par lema–referência não comprovam o novo par. Esta aplicação atualiza diretamente
o banco principal, mas não regenera relatórios de localização nem chama o Jev.
