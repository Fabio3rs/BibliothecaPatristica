# Revisão de PG127, PO022 e ampliação de PG113 — 2026-11-03

Foram examinadas as seis respostas pagas em `next_PG127_001`, `next_PO022_001`
e `next_PG113_001`, dentro de `data/index_reextraction/`. Os replays finais desta
etapa estão em `next_PG127_audit_002`, `next_PO022_audit_002` e
`next_PG113_audit_002` no mesmo diretório.

Nenhuma chamada paga adicional foi realizada. Respostas originais e SQLite
principal foram preservados. Os artefatos derivados não são importações aprovadas.

## Correções verificáveis

### PO022/318: subscritos não são continuação do número da página

O validador usava bordas de palavra para conferir se `45` e `13` constavam de
`cf. 45₁₃`. Como subscritos também contam como caracteres de palavra, a checagem
rejeitava ambos os eixos. A checagem tipográfica agora distingue dígitos da linha
de base dos subscritos, somente em referências já declaradas como página/linha.
Preserva-se `ref_raw` integralmente. Não se transforma `45₁₃` em página 4513.

A regra aceita um único localizador completo, com faixa de linhas quando
explicitamente impressa. Não combina eixos de localizadores diferentes, não
interpreta automaticamente refs `unresolved` e não normaliza indiscriminadamente
toda a notação Unicode.

### PO022/313: declaração editorial e referências numéricas com cf.

A declaração sobre paginação entre colchetes estava simultaneamente registrada
como regra da seção e exclusão de contexto. Quando a exclusão de contexto tem
exatamente a mesma evidência de uma declaração explícita já registrada, mantém-se
a regra e anota-se a reconciliação, sem gerar duas posses da mesma região.
Exclusões de fronteira e conflitos com conteúdo diferente continuam bloqueados.

O contrato canônico também rejeitava `cf. 68₂` e `cf. 95₁₀` por estarem sem campos
de página e começarem com `cf.`. Uma exceção estreita permite conservar essas
formas estritamente numéricas como `unresolved`, com todos os eixos ainda nulos.
Isso não as resolve nem transforma remissões nominais como `cf. Roma` em refs
materiais. Referências classificadas como página continuam exigindo âncora.

### PG113/660: lema herdado é contexto hierárquico

Em 14 subverbetes, o modelo repetiu o lema do pai, embora ele não constasse
literalmente da leitura do filho. Por exemplo, sob Martialius, o filho traz
`Hic erat particeps omnium imperatoris consiliorum, 33.`. O conversor tratava
isso incorretamente como reparo visual de um lema impresso no filho.

Quando o lema proposto coincide exatamente com o lema do pai que possui evidência
OCR, a relação é conservada em `parent_id`. Os campos de lema próprio do filho
ficam nulos e a interpretação original fica em
`alignment.json/mechanical_annotations`, tipo `parent_lemma_context`. Não se
inventa uma leitura visual. Um lema ausente que não coincide com o pai continua
sujeito à validação e revisão.

## Resultado por página

| Volume / arquivo físico | Entradas ancoradas | Referências | Estado após replay |
|---|---:|---:|---|
| PG127 / 750 | 126 | 133 | validation_failed |
| PG127 / 753 | 86 | 142 | partial_extraction |
| PO022 / 313 | 51 | 207 | partial_extraction |
| PO022 / 318 | 20 | 21 | partial_extraction |
| PG113 / 655 | 73 | 106 | partial_extraction |
| PG113 / 660 | 141 | 140 | partial_extraction |

Cinco páginas passam pelas validações estrutural e canônica. Nenhuma possui
cobertura completa comprovada nem está pronta para importação automática.
Essas contagens medem objetos derivados; não demonstram precisão ou recall.

### Bloqueio preservado: PG127/750

O mesmo trecho `Eum delinire conantur imperatoris ministri, 6.` foi serializado
como dois subverbetes, e44 e e93. Ambos apontam para o mesmo span e referência,
mas têm pais distintos:

- e32: `Alexius Theodoti consilio servatus, 62.`;
- e63: `Andronicus et ejus uxor eum generum optant, 106`.

Não se trata de duas ocorrências impressas nem de duplicatas com o mesmo dono.
A hierarquia do modelo é conflitante. A deduplicação automática permanece
bloqueada; é necessária revisão da estrutura do trecho antes de escolher o pai.

### Outras pendências que não devem ser confundidas com aprovação

- PG127/753: 53 ocorrências de âncora ambígua, 53 registros de revisão, uma
  continuação e 26 alertas de números fora de referências estruturadas.
- PO022/313: 13 registros de revisão e nove linhas com resíduos; as referências
  conservadas como `unresolved` continuam sem interpretação de eixos.
- PO022/318: nove ocorrências de âncora ambígua, uma não encontrada, 11 registros
  de revisão e sete linhas com resíduos.
- PG113/655: 106 `invalid_scripture_link`. O modelo forneceu números de ligação
  bíblica sem objetos bíblicos correspondentes. A conversão não inventou esses
  objetos: os vínculos ficaram nulos, com pendência explícita. Também há 32
  ocorrências de âncora ambígua, 37 registros de revisão e uma continuação.
- PG113/660: três continuações, dois textos não encontrados, uma ocorrência de
  âncora ambígua e dez registros de revisão; uma linha ainda tem resíduo.

As categorias podem se sobrepor e não representam quantidades independentes de
erros. A distribuição completa está nos `audit.json` e `alignment.json`.

## Verificação e próxima ação

**222 testes passaram**, incluindo servidor HTTP de loopback no Native Lab MCP.
As novas regressões cobrem subscritos e faixas de linha, rejeição de números
concatenados e notações mistas, contexto de lema pai, manutenção de fronteiras
conflitantes e a exceção conservadora para `cf.` estritamente numérico.

Não repetir essas seis chamadas. Priorizar o processamento das respostas salvas:
revisão da hierarquia em PG127/750, ligações bíblicas inconsistentes em PG113/655
e alinhamento das referências ambíguas de PG127/753. O modo de revisão dirigida
por fragmentos ainda precisa ser concluído antes de recomendar novas chamadas
pontuais para o material que restar.

Usar o auditor offline para novas revisões; `--resume` após mudanças no código
pode invalidar fingerprints e causar novas inferências.
