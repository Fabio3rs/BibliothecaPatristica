"""Adaptador do main2 para o gerador local de XML regional."""
from dataclasses import dataclass
import hashlib
import json
import os
from pathlib import Path
import subprocess
import tempfile
import xml.etree.ElementTree as ET

ROOT = Path(__file__).resolve().parents[1]


@dataclass(frozen=True)
class TesseractDraft:
    text: str
    content: str
    model: str
    status: str
    source: str | None = None


def regional_draft(image: Path, page: int, *, force: bool = False) -> TesseractDraft:
    volume = image.parent.parent.resolve()
    output = ROOT / os.getenv("PDFOCR_REGIONAL_OUT", ".work/ocr-blocos")
    if force:
        output.mkdir(parents=True, exist_ok=True)
        output = Path(tempfile.mkdtemp(prefix="recompute-", dir=output))

    # O gerador confere a chave completa (PNG, layout, classificação,
    # referência editorial e modelos) antes de reaproveitar o rascunho.
    result = subprocess.run(
        [
            "./tools/ocr/cli/ocr-volume.cpp", str(volume),
            "--first", str(page), "--last", str(page),
            "--db", os.getenv("PDFOCR_REGIONAL_DB", "pdfocr-idiomas.sqlite3"),
            "--out", str(output), "--fallback", "osd-migne", "--execute",
        ],
        cwd=ROOT, capture_output=True, encoding="utf-8", check=False,
    )
    if result.returncode:
        raise RuntimeError(f"ocr-volume ({result.returncode}) {image}: {result.stderr.strip()}")
    row = json.loads(result.stdout)
    if (row["volume"] != volume.name or row["page"] != page
            or Path(row["image"]).resolve() != image.resolve()):
        raise ValueError(f"ocr-volume selecionou outra imagem para {image}")

    status = row["status"]
    model = "regional-xml-v1"
    if status in {"missing_layout", "missing_classification", "missing_model", "no_text"}:
        print(f"[TESSERACT] {image.name} — {status}, sem rascunho regional")
        return TesseractDraft("", "", model, status)
    if status not in {"ok", "review"}:
        raise ValueError(f"Estado inesperado de ocr-volume para {image}: {status}")

    data = json.loads((ROOT / row["json"]).read_bytes())
    xml = (ROOT / row["xml"]).read_bytes()
    if not (data["png_sha256"] == row["png_sha256"] == hashlib.sha256(image.read_bytes()).hexdigest()
            and data["draft_sha256"] == hashlib.sha256(xml).hexdigest()):
        raise ValueError(f"Rascunho regional inconsistente para {image}")
    if ET.fromstring(xml).tag != "pagina" or not data["text"].strip():
        raise ValueError(f"Rascunho regional inválido para {image}")
    return TesseractDraft(data["text"], xml.decode("utf-8"), model, status, row["json"])
