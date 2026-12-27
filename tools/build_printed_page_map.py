#!/usr/bin/env python3
"""Gera o mapa página do PDF → coluna (PG/PL) ou página impressa (PO).

A numeração vem dos cabeçalhos do OCR. Como o OCR erra algarismos, uma página
isolada não basta: procura-se, no volume inteiro, a sequência de numeração mais
coerente (Viterbi). O que não puder ser sustentado pelas páginas próximas fica
ausente.

Migne numera de dois modos: em geral cada página traz duas colunas novas; em
volumes como os de Crisóstomo (PG 47-64), grego e latim ficam em páginas opostas
que repetem os mesmos números de coluna.

Em PG e PL, `tools/indexing/editorial_page_estimator.py` completa as lacunas: suas
correções manuais prevalecem sempre, e suas estimativas entram como deduzidas só
quando validadas por cabeçalhos dos dois lados. O cache dele é apenas lido.

Saída por volume (`<out>/<VOLUME>.json.gz`):
  unit        "column" (duas colunas por página) ou "page"
  first_page  página do PDF do primeiro item de `numbers`
  numbers     número impresso por página do PDF (coluna esquerda); 0 = ausente
  inferred    páginas do PDF cujo número foi deduzido das vizinhas
"""
from __future__ import annotations

import argparse
import gzip
import json
import re
import sys
from collections import Counter
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path
from typing import NamedTuple

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

from tools.indexing.editorial_page_estimator import (  # noqa: E402
    COLLECTIONS_SUPPORTED,
    best_guess_pages,
    estimate_editorial_pages,
)

BLOCK = re.compile(r"<bloco\b([^>]*)>(.*?)</bloco>", re.S)
PAGE_FILE = re.compile(r"-(\d+)\.txt$")
NUMBER = re.compile(r"(?<![\d.,])\d{1,4}(?!\d)")
SWITCH_PENALTY = 10.0
MAX_DETOUR = 40
MAX_GAP = 4
MIN_SUPPORT = 3


def header_numbers(raw: str, unit: str) -> set[int]:
    header = " ".join(
        re.sub(r"<[^>]+>", " ", text)
        for attrs, text in BLOCK.findall(raw)
        if 'tipo="cabecalho"' in attrs
    )
    numbers = set()
    for match in NUMBER.finditer(header):
        # Na PO, colchetes marcam a paginação do fascículo, não a do tomo.
        bracketed = (
            header[: match.start()].rstrip().endswith("[")
            or header[match.end():].lstrip().startswith("]")
        )
        if unit == "page" and bracketed:
            continue
        value = int(match.group())
        if value:
            numbers.add(value)
    return numbers


class Sequence(NamedTuple):
    """Regra que leva da página do PDF ao primeiro número impresso nela."""

    layout: str  # "page", "column" ou "facing" (páginas opostas, mesma coluna)
    offset: int
    phase: int = 0

    def numbers(self, page: int) -> tuple[int, ...]:
        if self.layout == "page":
            return (page + self.offset,)
        first = 2 * (page if self.layout == "column" else (page + self.phase) // 2) + self.offset
        return (first, first + 1)


def candidate_sequences(numbers: set[int], page: int, unit: str) -> set[Sequence]:
    if unit == "page":
        return {Sequence("page", number - page) for number in numbers}
    found = set()
    for number in numbers:
        if number + 1 in numbers:
            found.add(Sequence("column", number - 2 * page))
            found.update(
                Sequence("facing", number - 2 * ((page + phase) // 2), phase) for phase in (0, 1)
            )
    return found


def is_misread(seen: int, printed: int) -> bool:
    """Um só algarismo trocado, fora da unidade (343 lido como 543)."""
    a, b = str(seen), str(printed)
    return len(a) == len(b) and a[-1] == b[-1] and sum(x != y for x, y in zip(a, b)) == 1


def drop_detours(chosen: dict[int, Sequence]) -> None:
    """Desfaz desvios curtos A→B→A: são algarismos mal lidos em páginas seguidas."""
    runs: list[tuple[Sequence, list[int]]] = []
    for page in sorted(chosen):
        if runs and runs[-1][0] == chosen[page]:
            runs[-1][1].append(page)
        else:
            runs.append((chosen[page], [page]))
    index = 0
    while index < len(runs):
        sequence = runs[index][0]
        for later in range(len(runs) - 1, index, -1):
            detour = [page for _sequence, run in runs[index + 1:later] for page in run]
            if runs[later][0] == sequence and len(detour) <= MAX_DETOUR:
                chosen.update((page, sequence) for page in detour)
                index = later - 1
                break
        index += 1


def best_sequences(pages: dict[int, set[int]], unit: str) -> dict[int, Sequence]:
    """Sequência mais provável em cada página, penalizando mudanças."""
    support = Counter(
        sequence for page, numbers in pages.items() for sequence in candidate_sequences(numbers, page, unit)
    )
    states = [sequence for sequence, count in support.items() if count >= MIN_SUPPORT]
    if not states:
        return {}
    # Desempate mínimo: a paginação do tomo atravessa os fascículos.
    bonus = {sequence: 0.2 * support[sequence] / len(pages) for sequence in states}
    order = sorted(pages)
    score = {sequence: 0.0 for sequence in states}
    back: list[dict[Sequence, Sequence]] = []
    for page in order:
        leader = max(score, key=score.__getitem__)
        switched = score[leader] - SWITCH_PENALTY
        previous, current = {}, {}
        for sequence in states:
            previous[sequence] = sequence if score[sequence] >= switched else leader
            printed = sequence.numbers(page)
            hits = sum(value in pages[page] for value in printed)
            misread = sum(is_misread(seen, value) for value in printed for seen in pages[page])
            gain = 2.0 * hits if unit == "page" else (0.0, 1.0, 3.0)[hits]
            gain += 0.5 * min(misread, len(printed) - hits)
            current[sequence] = max(score[sequence], switched) + gain + bonus[sequence]
        back.append(previous)
        score = current
    state = max(score, key=score.__getitem__)
    chosen = {}
    for page, previous in zip(reversed(order), reversed(back)):
        chosen[page] = state
        state = previous[state]
    drop_detours(chosen)
    return chosen


def resolve_volume(pages: dict[int, set[int]], unit: str) -> dict[int, tuple[int, bool]]:
    """Página do PDF → (número impresso, deduzido?). Omite o que é ambíguo."""
    chosen = best_sequences(pages, unit)
    complete = {
        page for page, sequence in chosen.items() if pages[page].issuperset(sequence.numbers(page))
    }

    def supported(page: int, direction: int) -> bool:
        nearby = (page + direction * step for step in range(1, MAX_GAP + 1))
        return any(other in complete and chosen[other] == chosen[page] for other in nearby)

    resolved = {}
    for page, sequence in chosen.items():
        first = sequence.numbers(page)[0]
        if first < 1:
            continue
        before, after = supported(page, -1), supported(page, 1)
        if page in complete:
            if before or after:
                resolved[page] = (first, False)
            continue
        # Um par coerente que contradiz a sequência indica salto ou folha repetida,
        # salvo quando difere dela só por um algarismo mal lido.
        contradicted = unit == "column" and any(
            number + 1 in pages[page] and number != first and not is_misread(number, first)
            for number in pages[page]
        )
        if before and after and not contradicted:
            resolved[page] = (first, True)
    return resolved


def apply_estimator(resolved: dict[int, tuple[int, bool]], files: list[dict]) -> None:
    for item in files:
        guess, page = best_guess_pages(item["best_guess"]), item["file_seq"]
        if not guess or page is None:
            continue
        if "override_applied" in item["warnings"]:
            resolved[page] = (guess[0], False)
        elif page not in resolved and item["sequence_validation"]["validated"]:
            resolved[page] = (guess[0], True)


def build_volume(volume_id: str, ocr_root: Path) -> dict:
    unit = "page" if volume_id.startswith("PO") else "column"
    pages: dict[int, set[int]] = {}
    for path in (ocr_root / volume_id / "text").glob("*.txt"):
        match = PAGE_FILE.search(path.name)
        if match:
            raw = path.read_text(encoding="utf-8", errors="replace")
            pages[int(match.group(1))] = header_numbers(raw, unit)
    resolved = resolve_volume(pages, unit)
    collection = volume_id[:2]
    if collection in COLLECTIONS_SUPPORTED:
        estimate = estimate_editorial_pages(
            volume_id=volume_id,
            source_root=ocr_root / volume_id / "text",
            collection=collection,
            readonly_cache=True,
        )
        if not estimate["files"]:
            raise RuntimeError(f"{volume_id}: o estimador editorial não encontrou arquivos")
        apply_estimator(resolved, estimate["files"])
    first, last = min(pages, default=1), max(pages, default=0)
    return {
        "schema_version": 1,
        "volume": volume_id,
        "unit": unit,
        "first_page": first,
        "numbers": [resolved.get(page, (0, False))[0] for page in range(first, last + 1)],
        "inferred": sorted(page for page, (_value, inferred) in resolved.items() if inferred),
    }


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--public", type=Path, default=Path("web/public"))
    parser.add_argument("--ocr-root", type=Path, default=Path("teste"))
    parser.add_argument("--out", type=Path, help="padrão: <public>/printed-pages/v1")
    parser.add_argument("--volumes", help="lista separada por vírgulas; padrão: todos")
    args = parser.parse_args()

    out = args.out or args.public / "printed-pages" / "v1"
    volumes = [item["id"] for item in json.loads((args.public / "volumes.json").read_text())["volumes"]]
    if args.volumes:
        wanted = set(args.volumes.split(","))
        volumes = [volume for volume in volumes if volume in wanted]
    missing = [volume for volume in volumes if not (args.ocr_root / volume / "text").is_dir()]
    if missing:
        raise SystemExit(f"OCR ausente para: {', '.join(missing)}")

    out.mkdir(parents=True, exist_ok=True)
    totals: dict[str, Counter] = {}
    with ProcessPoolExecutor() as pool:
        for result in pool.map(build_volume, volumes, [args.ocr_root] * len(volumes)):
            path = out / f"{result['volume']}.json.gz"
            payload = json.dumps(result, separators=(",", ":")).encode()
            # mtime fixo: regerar sem mudanças produz os mesmos bytes.
            path.write_bytes(gzip.compress(payload, 9, mtime=0))
            total = totals.setdefault(result["volume"][:2], Counter())
            resolved = sum(number > 0 for number in result["numbers"])
            total.update(
                volumes=1,
                pages=len(result["numbers"]),
                read=resolved - len(result["inferred"]),
                inferred=len(result["inferred"]),
            )
    for collection, total in sorted(totals.items()):
        print(
            f"{collection}: {total['volumes']} volumes, {total['pages']} páginas, "
            f"{total['read'] / total['pages']:.1%} lidas, {total['inferred'] / total['pages']:.1%} deduzidas"
        )


if __name__ == "__main__":
    main()
