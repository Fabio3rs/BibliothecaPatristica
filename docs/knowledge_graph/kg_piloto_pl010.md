# PL010 — Hilário e Auxêncio no mesmo bloco

[Executar o playground C++23 por obra e seção](kg_work_cpp.md)

Estudo de 25/12/2026 · [Orçamento de tokens](kg_tokens_por_obra.md) · [Fronteiras bibliográficas](kg_delimitacao_indices.md)

**Hipótese a testar** — ler a obra inteira pode ajudar o modelo a atribuir uma
posição ao interlocutor correto quando se pede a extração de uma seção. A conferência
de 25/12 foi offline. O [balanço de 26/12](estado_e_resultados_2026-12-26.md)
registra as duas chamadas posteriores com a obra inteira, a reconciliação das
evidências e a reprodução do manifesto pela [POC de delimitação](kg_boundaries_cpp.md).
A comparação entre seção isolada e seção em contexto permanece aberta.

## O que foi medido

A chave `PL010_contra_arianos_auxentium` identifica *Liber contra Arianos vel
Auxentium*, atribuído a Hilário de Poitiers. As sete páginas físicas 307–313
têm limites explícitos, confiança alta no catálogo e nenhuma página disputada.

| Recorte | Método | Tokens o200k_base |
|---|---|---:|
| Intervalo 307–313 | Texto limpo por página | 11.837 |
| Perfil automático de texto principal | Tipos de bloco por página | 8.629 |
| Hilário, proposta manual | Soma de 21 trechos | 4.447 |
| Anexo de Auxêncio, proposta manual | Soma de 2 trechos | 1.092 |

Os trechos do manifesto somam 5.539 tokens. A contagem dos trechos usa o texto
preparado diretamente, enquanto a contagem por página normaliza espaços e NFC.
A diferença inclui tanto seleção quanto formatação. O custo do pedido final
depende ainda da junção de trechos, marcadores e instruções.

O título da obra está em `PL010:p309:b6`. O bloco `PL010:p313:b4` termina a
primeira seleção em [0, 263) e inicia a segunda em [263, 1907). O segundo trecho
começa com “(b) EXEMPLUM BLASPHEMIÆ AUXENTII.”. A seleção do anexo prossegue em
`PL010:p313:b6`. Verificar em revisão se o anexo continua fora do intervalo e
se a rubrica pertence à edição. A conferência dos hashes verifica identidade
textual, sem decidir a autoria de cada frase.

## Conferência reproduzível

O manifesto externo `cppsemanticchunker/build/PL010-piloto-kg.json` tem SHA-256
`7a1f0fe7bdc191d86a4f3ac341eb20529838ae7b6882c6b6895761ff5685941c`.
A partir da raiz do pdfocr, com Python 3.11, tiktoken 0.8.0 e vocabulários locais,
o trecho abaixo confere os hashes dos blocos completos antes de recortar bytes.
O adaptador e a representação do texto devem ser preservados. Ao mudar para a
entrada C++, conferir novamente IDs e hashes antes de transpor offsets.

```bash
c=/mnt/projects/Projects/cppsemanticchunker
PYTHONPATH="$c/tools" python3.11 -B - <<'PY'
from pathlib import Path
import hashlib
import json
import volume_tokens as vt
from tools.knowledge_graph.playground.ocr_adapter import parse_blocks, prepare_model_ocr

vt.modern, vt.classic = vt.offline_encodings()
path = Path("/mnt/projects/Projects/cppsemanticchunker/build/PL010-piloto-kg.json")
assert hashlib.sha256(path.read_bytes()).hexdigest() == "7a1f0fe7bdc191d86a4f3ac341eb20529838ae7b6882c6b6895761ff5685941c"
manifest = json.loads(path.read_text(encoding="utf-8"))
blocks = {}
clean = main = 0
for page in range(307, 314):
    source, = Path("teste/PL010/text").glob(f"*-{page}.txt")
    parsed = parse_blocks(source.read_text(encoding="utf-8-sig"))
    items = prepare_model_ocr(parsed)[0]["blocks"]
    a, b, *_ = vt.counts(items)
    clean += a
    main += b
    for item in items:
        blocks[page, item["id"]] = item["text"].encode("utf-8")
print(clean, main)
assert (clean, main) == (11837, 8629)
for name, spans in manifest["spans"].items():
    total = 0
    for span in spans:
        data = blocks[span["page"], span["block_id"]]
        assert hashlib.sha256(data).hexdigest() == span["block_sha256"]
        start, end = span["start_byte"], span["end_byte"]
        assert 0 <= start < end <= len(data)
        text = data[start:end].decode("utf-8")
        count = len(vt.modern.encode_ordinary(text))
        assert count == span["tokens"]
        total += count
    print(name, len(spans), total)
PY
```

## Desenho da comparação entre estratégias

Fixar um conjunto de trechos revisado, incluindo o anexo, e anotar antes das
chamadas quem enuncia cada proposição, quem a relata, quem a aceita ou refuta
e onde está a evidência literal. Marcar rubricas, hipóteses e casos incertos.
Manter os nomes das atribuições de referência fora dos marcadores de entrada.

| Variante | Contexto | Alvo de cada chamada |
|---|---|---|
| A | Uma página | Trechos da página |
| B | Uma unidade semântica | Trechos da unidade |
| C | Seleção completa | Todos os trechos |
| D | Seleção completa em prefixo estável | Uma seção indicada ao final |

Usar os mesmos alvos em B e D para isolar o efeito do contexto. Comparar C e D
após reunir e deduplicar as respostas por obra. Distinguir evidência do alvo e
apoio contextual externo. Pedir IDs de blocos e citações literais, resolver
offsets localmente e marcar correspondências ambíguas para revisão.

O contrato por obra já registra voz e posição. Faltam vínculos explícitos
entre seções e critérios comuns ao contrato por página. Medir argumentos recuperados sobre a referência por início, meio e fim,
inversões de posição, citações localizadas, vínculos entre seções, duplicatas,
truncamento e tokens totais por obra. Registrar modelo e revisão, configuração,
manifesto, hashes, pedido, resposta bruta, validação, duração e custo. Contabilizar
cache apenas quando informado pelo provedor.

Para variar a escala, considerar em PG026 *Tomus ad Antiochenos* (20.890 tokens),
*Vita S. Antonii* (159.689) e *Orationes adversus Arianos* (668.822). Todas as
páginas desses intervalos foram contadas no levantamento. Os três fins foram
inferidos pelo início seguinte e precisam de revisão antes do ensaio.
