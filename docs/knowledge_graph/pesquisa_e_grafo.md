# Pesquisa por questões, grafo local e revisão E2-R

Proposta de implementação para o piloto PL010. As [estruturas física e editorial](arquitetura_e_marcos.md) continuam independentes das unidades de inferência. O primeiro teste do produto usa uma questão, três posições e cinco relações já avaliadas. O segundo testa o efeito de uma revisão de voz nos resultados.

![Comparação dos relatos sobre Marcelo e da profissão oriental](PL010-q16.svg)

## Um percurso compartilhado

1. Pesquisar “Marcelo de Ancira”, “Marcellus” ou “reino sem fim”. Preservar os resultados por página e oferecer questões relacionadas com indicação de cobertura. Iniciar em português com aliases verificados. Guardar idioma e proveniência de cada forma para futuras traduções.
2. Abrir a questão 16, comparar os titulares e apresentadores e distinguir a leitura sinodal, a acusação oriental e a profissão oriental. Oferecer lista acessível e diagrama local com o mesmo estado na URL. Agrupar relações pelo par, permitindo abrir cada dimensão separadamente. Expandir um vizinho por vez.
3. Selecionar uma relação para ler escopo, natureza explícita ou inferida, revisão e evidências de cada lado. Oferecer texto anterior e posterior, página física, referência impressa quando verificada e link ao OCR bruto. Mostrar o trecho original antes de qualquer tradução.
4. Permitir o caminho inverso do visualizador às questões da página. Uma lacuna de cobertura do piloto precisa aparecer como tal.

## Dados estáticos e agente

Gerar em C++23 um pacote público derivado de E2.1, E3-M e manifesto OCR. Exportar apenas campos permitidos. A publicação estática não deve enviar pedidos a modelos. Um manifesto versionado aponta para catálogo pesquisável, arquivos por questão, mapa de página para questões e arquivos de evidência. Identificar separadamente volume, ocorrência da obra, documento imediato se conhecido, posição e revisão. Resolver IDs locais dentro da versão de origem. Manter redirecionamentos explícitos entre versões verificadas. Guardar âncoras de bloco, intervalo em bytes UTF-8 e hash da transcrição. Se o trecho mudou, abrir a página com aviso e suspender a citação automática daquele intervalo.

Compartilhar um leitor JS entre Astro e [as ferramentas do agente](../../web/src/scripts/agent-chat-tools.js). Começar com busca lexical no pequeno catálogo e comparar com o PatrologiaIndexer atual. Ao ampliar a cobertura, indexar questões separadamente e reconstruir mapas de docids por versão. Carregar somente o recorte solicitado.

- `search_knowledge` recebe consulta, idioma, escopo e limite. Retorna questões, nomes e cobertura.
- `get_issue` recebe ID, filtros de relação e estado. Retorna posições, escopos, relações e âncoras com páginas do visualizador.
- `get_page_ocr` continua sendo a fonte citável. Reutilizar o registro de `source_id` do agente. Quando a busca por parágrafo falhar, ler a página por cursor. Se a âncora não puder ser conferida, explicitar a limitação.

Usar relações confirmadas pelos modelos como pistas por padrão, com revisão humana registrada em campo independente. Expor condicionais apenas com ressalva. Reservar divergências, hipóteses exclusivas do juiz e posições inválidas para a revisão. Uma ligação semântica nunca estabelece sozinha dependência histórica.

## E2-R por demanda

O piloto começa após o primeiro julgamento. O E2-R revisa uma posição por vez e gera uma proposta vinculada à revisão original. No processamento futuro, aplicar verificações determinísticas antes da descoberta e priorizar casos de alto impacto depois do juiz.

1. Ordenar por risco de atribuição errada, número de pares distintos afetados e existência de contexto adicional. Incluir controles aprovados e uma amostra independente do OCR para detectar omissões. A fila atual começa com p142, depois p144 e p145 na q32, p169 e p172 na q34 e p26 na q9.
2. Recuperar a citação, o bloco integral, os vizinhos pertinentes, rubricas locais e o caminho editorial. Distinguir o texto que introduz uma citação do conteúdo citado. Descrever limites documentais incertos. O revisor recebe a posição congelada e a fonte, sem as relações que ganhariam confirmação.
3. Devolver KEEP, REVISE, NEEDS_CONTEXT ou HUMAN_REVIEW. Cada proposta registra campo, valor anterior, valor sugerido, âncoras, justificativa, versão do OCR e hash da entrada. Se a proposição mistura vozes, encaminhar para revisão de divisão. Uma troca de titular, polaridade, proposição ou escopo exige revisão editorial no piloto.
4. Validar referências, hash e valor anterior. Propostas ficam separadas da versão ativa. Uma revisão aceita cria nova versão e preserva o histórico. Um resultado KEEP também deve registrar sua evidência.
5. Recalcular os pares incidentes e reavaliar as duas pontas com juiz cego. Ao mudar de questão, recalcular também os candidatos das questões de origem e destino. Reutilizar os demais resultados somente após verificar as dependências. O E3-M atual exige o mesmo hash global, portanto a reutilização entre versões requer um mapa explícito de dependências e origem. Não alterar hashes dos relatórios existentes para fazê-los coincidir.

### Experimento p142

O recorte s2:e47 começa em “Unum quidem ingenitum”. O bloco PL010:p330:b5@0 inclui “Profitentur enim ita” antes da fórmula. Revisar a hipótese de citação explícita, mesmo em construção indireta. Manter titular, apresentador e proposição congelados neste teste. Julgar novamente os pares com p143, p144 e p145. As duas últimas posições têm ressalvas próprias. Registrar separadamente mudança de atribuição, suporte de cada relação e qualidade da resposta ao leitor.

## Critérios de decisão

| Caso | Verificação |
|---|---|
| q16 | O leitor e o agente chegam às páginas 322, 334 e 342. A resposta distingue relatos sobre Marcelo da profissão dos orientais. |
| q24 | O paralelo de procedimentos não se transforma em concordância sobre os decretos. |
| q32 | A busca encontra a fórmula latina. A resposta distingue a profissão reproduzida da crítica de Hilário. |
| q34 | O mesmo trecho pode ser citado e interpretado. O mapa preserva as duas relações. |
| Controle | Perguntas sem cobertura permitem recorrer à busca comum e declarar incerteza. |

Comparar busca atual e busca com grafo nas mesmas perguntas, incluindo variantes em outro idioma e perguntas inéditas. Medir localização das páginas esperadas entre os cinco primeiros resultados, precisão de atribuição em revisão humana, citações verificáveis, tempo até a fonte, chamadas e tokens do agente, bytes transferidos e latência móvel. Registrar separadamente cobertura e acerto. Ampliar para outra obra quando o percurso for útil e as fontes continuarem auditáveis.
