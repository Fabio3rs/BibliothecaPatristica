# Extração de conceitos e grafos a partir do OCR

Revisão de 25/12/2026. Para a pergunta “onde se discute este assunto e com que argumento?”, começaria pela navegação v1.1. Para “quem atribui qual tese a quem?”, usaria o contrato de discurso v3.1 em uma avaliação própria. Uma busca por assunto pode acertar a página mesmo quando uma relação de autoria está invertida.

## O que aprendemos com os testes

As observações vêm dos arquivos locais de revisão. São diagnósticos de casos individuais. Os links em `.work/` dependem da cópia local e o banco atual já não contém essas execuções.

| Caso | Observação | Critério de revisão |
|---|---|---|
| [PG026:72, 1730/c4](../../.work/kg_navigation_v1/multimodel_review_notes.md) | O conceito diz que as obras permanecem. O argumento a2 preserva o contraste do latim “Ipsi peribunt, tu autem permanes”. | Conferir separadamente quem perece e quem permanece no significado e no argumento. |
| [PG026:72, 1743/a6](../../.work/kg_navigation_v1/run_1743_review.md) | As dez citações foram localizadas exatamente. A de a6 começa depois do trecho que identifica Paulo e introduz uma hipótese. | Exigir a introdução e a passagem citada quando ambas sustentam a formulação. |
| [PG001:595, 1083](../../.work/kg_ab_stance_v24/source_quality_note.md) | O resumo situa o autor depois de Orígenes. O proêmio latino argumenta pela anterioridade quanto à escrita. | Registrar o conflito, preservar o sentido do proêmio e distinguir a datação atribuída a Dodwell. |

Uma redação possível para 1743/a6 seria “Se os adversários retomassem uma comparação semelhante, as palavras atribuídas a Paulo serviriam de resposta”. Quem lê apenas a citação bíblica não consegue reconstruir a condição. A evidência precisa incluir também a oração iniciada por *Verum si rursus*. Se só a citação estiver legível, reduzir o argumento ao que ela permite dizer.

## Onde os prompts diferem

O [registro](../../tools/knowledge_graph/prompts/registry.json) mostra como o sistema combina instruções, modo e esquema. Uma variante registrada pode nunca ter passado por inferência. Os [testes com vários modelos](../../.work/kg_navigation_v1/ollama_three_models_v6_review.md) variaram inclusive a presença de imagem, o que limita comparações.

| Família | O que vale preservar | Limite para este uso |
|---|---|---|
| [Conceitos v1.4](../../tools/knowledge_graph/prompts/extract_concepts_v1.4.system.txt) e [v2.3–2.5](semantics_ab_v25.md) | Separação de original e tradução, cobertura de assuntos secundários, exemplos de atribuição e distinção entre assunto e participante. | Uma resposta que mistura indexação e relações exige avaliar cada tarefa separadamente. A confiança declarada ainda requer calibração. |
| [v2.6](kg_field_contract_v26.md) e [v2.7](../../tools/knowledge_graph/prompts/extract_concepts_v2.7.system.txt) | Direção de relações, evidência de sujeito, condição e negação, trechos separados e aviso para apoio exclusivo em resumo. | Uma relação pode ligar duas entidades corretas com um predicado incorreto. Ler a relação inteira como frase durante a revisão. |
| [Segunda passagem de atribuição](../../tools/knowledge_graph/prompts/verify_stance_v1.system.txt) | Permite corrigir ou dividir uma proposição e rever as arestas correspondentes. | O contrato proíbe editar conceitos. A inversão de 1730/c4 ficaria fora de seu alcance. |
| [Proposições v3](../../tools/knowledge_graph/prompts/extract_statements_v3.system.txt) e [discurso v3.1](../../tools/knowledge_graph/prompts/extract_discourse_v3.1.system.txt) | Distinguir a voz que apresenta a citação, a voz citada, a ação descrita e a posição assumida. | A estrutura aninhada exige referência anotada para aferir quem enuncia e quem endossa. |
| [Navegação v1](../../tools/knowledge_graph/prompts/extract_navigation_v1.system.txt) e [v1.1](../../tools/knowledge_graph/prompts/navigation_unicode_v1.rules.txt) | Assuntos em português, sentido contextual, argumentos e trechos verificáveis. A v1.1 acrescenta instruções de Unicode. | A versão curta perde parte das instruções de evidência da v2.7. A ausência de arestas de atribuição impede avaliar autoria. |

## O que a literatura sugere testar

- **Construção do grafo.** [EDC, Zhang e Soh, 2024](https://aclanthology.org/2024.emnlp-main.548/) separa extração, definição de esquema e canonicalização. [KGGen, 2025](https://papers.nips.cc/paper_files/paper/2025/hash/2b368455e832d2b1a60bcad8c4c6481f-Abstract-Conference.html) explora agrupamento de entidades e retenção de informação. Aqui convém preservar cada ocorrência com seu sentido e sua fonte. Numa etapa posterior, propor equivalências entre páginas e revisar falsos agrupamentos, sobretudo termos polissêmicos como *logos*. Agrupar entidades e identificar equivalência entre conceitos teológicos são problemas diferentes.
- **Evidência por item.** [DREEAM, Ma et al., 2023](https://aclanthology.org/2023.eacl-main.145/) usa evidência na extração de relações em documentos. [ALCE, Gao et al., 2023](https://aclanthology.org/2023.emnlp-main.398/) avalia a sustentação por citações em textos gerados. A adaptação proposta é medir se os trechos vinculados bastam e se cada trecho contribui. A busca literal de uma sequência cobre apenas localização.
- **Voz e modalidade.** [Saurí e Pustejovsky, 2012](https://aclanthology.org/J12-2002/) estudam como o texto apresenta acontecimentos sob diferentes perspectivas e graus de factualidade. Na Patrística, uma objeção imaginada, o relato de uma opinião e a adesão do narrador precisam de avaliações distintas.
- **Ruído de digitalização.** [Alleviating Digitization Errors, 2020](https://aclanthology.org/2020.conll-1.35/) avalia reconhecimento de entidades em jornais históricos franceses e alemães. Para grego e latim, vale estratificar os erros por legibilidade e comparar imagem ligada e desligada em outro teste. Os resultados dos jornais não estimam o efeito nesta coleção.

## Variante experimental e comparação

A é `navigation-v1.1-unicode-topics-arguments`. B acrescenta [uma conferência por item](../../tools/knowledge_graph/prompts/navigation_support_candidate.txt) ao texto-base. O acréscimo recupera regras da v2.7 e pede consistência entre conceitos e argumentos. Nenhum exemplo de PG026 entra no prompt. O carregador acrescenta as regras Unicode e o modo aos dois braços. Não registrar a variante como padrão antes de medir o efeito.

Preparação local a partir da raiz, com banco temporário. O nome do modelo é apenas um parâmetro de preparação. O comando não envia requisições.

```bash
work=$(mktemp -d)
prompts=tools/knowledge_graph/prompts
cat "$prompts/extract_navigation_v1.system.txt" "$prompts/navigation_support_candidate.txt" > "$work/B.txt"
common=(--db "$work/test.db" --pages PG026:72 --provider ollama --model gemma4
        --prompts navigation-v1.1-unicode-topics-arguments --mode concepts_relations
        --facsimile off --dry-run)
python scripts/playgrounds/kg_extractor_playground.py run "${common[@]}"
python scripts/playgrounds/kg_extractor_playground.py run "${common[@]}" --system-prompt-file "$work/B.txt"
```

Na preparação de PG026:72, A e B usaram o mesmo caso e o mesmo hash da entrada do usuário. A estimativa local passou de 7.336 para 7.787 tokens. O custo real e a qualidade dependem de inferência. Guardar o hash do sistema para identificar os braços, pois a substituição mantém o nome da variante.

### Protocolo proposto

1. Usar os dois casos acima para desenvolvimento. Reservar 12 outras páginas antes de gerar respostas, três por dificuldade predominante — paralelo grego/latim, polêmica com vozes aninhadas, aparato editorial e OCR danificado. Incluir páginas com pouco conteúdo temático. Anotar assuntos esperados, contrastes e perguntas de busca antes de ver as saídas.
2. Fixar snapshots, modelo, parâmetros e modalidade. Alternar a ordem de A e B e repetir duas vezes por página, totalizando 48 respostas de avaliação. Preservar falhas e saídas vazias. Ocultar o braço do revisor.
3. Para cada conceito e argumento, ler primeiro os trechos vinculados e classificar o suporte como completo, parcial, contraditório ou ausente. Depois ler a página inteira para distinguir seleção incompleta de interpretação incorreta. Registrar omissões e citações dispensáveis separadamente.
4. Comparar a fração de itens com suporte completo por tipo e por página, a cobertura dos assuntos anotados, inversões, falhas de geração e tokens. Saída vazia em página com assuntos esperados tem cobertura zero e precisão indefinida. Para busca, comparar resumo sozinho, resumo + A e resumo + B com o [mesmo método de recuperação](navigation_ab_v23.md) e conferir páginas relevantes entre as cinco primeiras.
5. Preferir B somente se o suporte melhorar sem perda de cobertura nem aumento de inversões. Mostrar contagens e diferenças por página. A amostra é exploratória. Em caso de queda de cobertura, testar separadamente a instrução de reduzir ou omitir itens. Para avaliar relações de autoria, preparar outro conjunto com locutor, proposição, atitude e evidência anotados.
