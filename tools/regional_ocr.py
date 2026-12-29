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

    osd_dir = ROOT / os.getenv("PDFOCR_REGIONAL_OSD", ".work/benchmark-osd/models/real")
    options = ["--reclassify"]
    if (osd_dir / "osd.traineddata").is_file():
        options.extend(["--rescan-osd", str(osd_dir), "--editorial-split"])
    elif "PDFOCR_REGIONAL_OSD" in os.environ:
        raise FileNotFoundError(osd_dir / "osd.traineddata")
    else:
        print(f"[TESSERACT] {image.name} — OSD local ausente, usando apenas --reclassify")

    # O gerador confere a chave completa (PNG, layout, classificação,
    # referência editorial e modelos) antes de reaproveitar o rascunho.
    result = subprocess.run(
        [
            "./tools/ocr/cli/ocr-volume.cpp", str(volume),
            "--first", str(page), "--last", str(page),
            "--db", os.getenv("PDFOCR_REGIONAL_DB", "pdfocr-idiomas.sqlite3"),
            "--out", str(output), "--fallback", "osd-migne", *options, "--execute",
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
    model = "regional-xml-v3" if "--rescan-osd" in options else "regional-xml-v2"
    if status in {"missing_layout", "missing_classification", "missing_model", "no_text"}:
        print(f"[TESSERACT] {image.name} — {status}, sem rascunho regional")
        return TesseractDraft("", "", model, status)
    if status not in {"ok", "review"}:
        raise ValueError(f"Estado inesperado de ocr-volume para {image}: {status}")

    source = row["json"]
    data = json.loads((ROOT / source).read_bytes())
    xml_path = ROOT / row["xml"]
    if model == "regional-xml-v3":
        audit = row["osd_rescan"]
        after = audit["after"]["mean"]
        final = audit["final"]["mean"]
        if after is not None and (final is None or final < after):
            # O gerador vincula o XML editorial ao rascunho OSD pelo hash do JSON.
            source = row["reclassified_json"]
            parent = ROOT / source
            raw = parent.read_bytes()
            expected = data["inputs"]["editorial_split"]["reclassified_sha256"]
            if hashlib.sha256(raw).hexdigest() != expected:
                raise ValueError(f"Origem do rascunho editorial inconsistente para {image}")
            data = json.loads(raw)
            xml_path = parent.with_name("draft.xml")
            status = data["summary"]["status"]
        print(f"[TESSERACT] {image.name} — OSD={after} editorial={final} fonte={source}")
    xml = xml_path.read_bytes()
    if not (data["png_sha256"] == row["png_sha256"] == hashlib.sha256(image.read_bytes()).hexdigest()
            and data["draft_sha256"] == hashlib.sha256(xml).hexdigest()):
        raise ValueError(f"Rascunho regional inconsistente para {image}")
    if ET.fromstring(xml).tag != "pagina" or not data["text"].strip():
        raise ValueError(f"Rascunho regional inválido para {image}")
    return TesseractDraft(data["text"], xml.decode("utf-8"), model, status, source)
