# Atlas onomástico local

O catálogo de origem permanece somente leitura. O banco auxiliar registra cada
ocorrência e um vetor por **rótulo completo distinto** (`items.label`), não por
token isolado. Rótulos iguais compartilham vetor, mas mantêm suas ocorrências,
volumes e referências separados. O preparo recusa reutilizar o banco auxiliar
quando o tamanho ou a data do catálogo muda.

```bash
python -m tools.indexing.onomastic_vector_playground prepare
python -m tools.indexing.onomastic_vector_playground import-cache
# Inicie o Ollama local com qwen3-embedding:8b antes do próximo comando.
python -m tools.indexing.onomastic_vector_playground embed --batch-size 16
python -m tools.indexing.onomastic_vector_playground serve --port 5055
```

Abra `http://127.0.0.1:5055`. `embed` grava cada lote e pode ser interrompido e
retomado. Para piloto, use `--limit 100`. O comando `import-cache` reaproveita
somente vetores de execuções marcadas `ollama_live` e cujo texto `Instruct/Query`
seja idêntico ao texto gerado para o rótulo. Vetores de `synthetic_test` são
ignorados. O banco auxiliar padrão é `data/index_catalog/onomastic_vectors.sqlite`.

O KNN usa cosseno sobre os vetores normalizados e percorre os vetores do banco
auxiliar em lotes. É uma busca exata, mas sua latência cresce com a cobertura;
com todos os 331 mil rótulos em dimensão 4096, cada consulta lê cerca de 5,4 GB
de vetores. Para uso interativo com cobertura total, um índice ANN separado será
necessário. A distância é `1 - cosseno`; ela não mede certeza da referência.
O grafo mostra o rótulo central e seus vizinhos semânticos. A lista de referências
mostra destinos candidatos, seus escores editoriais originais e o OCR da página
alvo quando o arquivo está disponível. Um destino candidato não equivale a
destino certificado.

Se `import-cache` não cobrir um rótulo, ele aparece com estado `sem vetor` até
ser processado pelo Ollama. O site continua útil para busca literal, referências
e estatísticas de cobertura durante a geração incremental.
