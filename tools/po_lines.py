"""Seleção Unicode das linhas da Patrologia Orientalis."""

import logging
import unicodedata
from pathlib import Path
from xml.etree import ElementTree

import regex
from rapidfuzz import fuzz


LETTER = regex.compile(r"(?P<Latin>\p{Script=Latin})|(?P<Greek>\p{Script=Greek})")
ILLEGIBLE = regex.compile(r"\[ileg[ií]vel\]", regex.IGNORECASE)


def line_script(text: str) -> str | None:
    """Ignora diacríticos, pontuação e números. Uma letra externa veta a linha."""
    scripts = set()
    for char in unicodedata.normalize("NFC", text):
        if not char.isalpha():
            continue
        match = LETTER.fullmatch(char)
        if not match:
            return None
        scripts.add(match.lastgroup)
    if len(scripts) == 2:
        return "Mixed"
    return next(iter(scripts), None)


def _key(text: str) -> str:
    # Apenas para cotejo. O texto original e seus diacríticos continuam no banco.
    return "".join(c for c in unicodedata.normalize("NFD", text.casefold()) if c.isalpha())


def references(path: Path) -> list[tuple[str, str]]:
    """Lê conteúdo transcrito sem atributos XML nem notas editoriais."""
    text = path.read_text(encoding="utf-8-sig")
    if text.lstrip().startswith("<"):
        try:
            root = ElementTree.fromstring(text)
        except ElementTree.ParseError as exc:
            logging.getLogger("sample").warning("XML inválido em %s: %s", path, exc)
            return []
        blocks = (
            "".join(block.itertext()) for block in root.iter()
            if block.tag in {"bloco", "cabecalho", "rodape"}
        )
    else:
        blocks = [text]
    result = []
    for block in blocks:
        for line in block.replace("[br]", "\n").splitlines():
            script = line_script(line)
            if script and not ILLEGIBLE.search(line):
                result.append((_key(line), script))
    return result


def priority(refs: list[tuple[str, str]]) -> str | None:
    scripts = {script for _, script in refs}
    if not scripts:
        return None
    if "Mixed" in scripts or len(scripts) > 1:
        return "mixed"
    return "greek" if "Greek" in scripts else "other"


def match_line(text: str, refs: list[tuple[str, str]]) -> str | None:
    """Confere o OCR com a transcrição para rejeitar falso latim do migne."""
    if not line_script(text):
        return None
    key = _key(text)
    best_score = 0
    best_script = None
    for ref, script in refs:
        if key == ref:
            return script
        if len(key) < 8 or len(ref) < 0.8 * len(key):
            continue
        # Uma linha do XML pode conter um parágrafo inteiro. Exigir semelhança
        # com a linha OCR inteira evita aceitar apenas um fragmento coincidente.
        hit = fuzz.partial_ratio_alignment(key, ref, score_cutoff=80)
        if hit:
            fragment = ref[hit.dest_start:hit.dest_end]
            score = fuzz.ratio(key, fragment)
            if score >= 80 and score > best_score:
                best_score = score
                best_script = line_script(fragment)
    return best_script
