"""Export current OCR markers and a standalone HTML report from the project root."""

import argparse
import html
import json
import logging
import re
import sqlite3
import sys
from multiprocessing import Pool
from contextlib import closing
from pathlib import Path
from statistics import median

ROOT = Path(__file__).resolve().parents[1]
if __name__ == "__main__":
    sys.path.insert(0, str(ROOT))

from scripts.limpeza_ocr import clean_ocr_text_optimized

TERMS = ("ANNO DOMINI", "CIRCA ANNUM", "FLOREBAT", "OBIIT", "SAECULO",
         "SÆCULO", "ANTE ANNUM", "POST ANNUM", "SCRIPTUM ANNO")
MARKER = re.compile(r"\b(?:" + "|".join(TERMS) + r")\b", re.I)
BLOCK = re.compile(r"</?(?:bloco|cabecalho|rodape)\b[^>]*>", re.I)
TAG = re.compile(r"</?[a-zA-Z][^>]*>")
# Protect complete markers at column breaks and numeric ranges from cleanup.
COLUMN_BREAK = re.compile(r"-\s*\n\s*(?=(?:anno|circa|florebat|obiit|saeculo|sæculo|ante|post|scriptum)\b)", re.I)
RANGE = re.compile(r"(?<=[0-9MDCLXVI])\s*[-–—]\s*(?=[0-9MDCLXVI]+\b)")
ROMAN = re.compile(r"M{0,3}(?:CM|CD|D?C{0,4})(?:XC|XL|L?X{0,4})(?:IX|IV|V?I{0,4})")
VALUES = dict(zip("MDCLXVI", (1000, 500, 100, 50, 10, 5, 1)))
NUMBER = r"(?:[0-9]{1,4}|[MDCLXVI]+(?: [MDCLXVI]+\b)*)\b"
DATE = re.compile(r"[\s.,:–—-]*(?:(?i:domini) )?(" + NUMBER + r")(?: *[-–—] *(" + NUMBER + r"))?")


def number(token):
    if not token:
        return None
    if token.isdecimal():
        return int(token) or None
    token = token.replace(" ", "")
    if not ROMAN.fullmatch(token):
        return None
    values = [VALUES[c] for c in token]
    return sum(-a if a < b else a for a, b in zip(values, values[1:] + [0]))


def occurrences(text, page, ocr_id):
    for block in BLOCK.split(text):
        plain = html.unescape(TAG.sub("", block)).replace("‐", "-").replace("\u00ad", "")
        if not plain.strip():
            continue
        plain = COLUMN_BREAK.sub(" ", plain)
        plain = RANGE.sub("__OCR_RANGE__", plain)
        cleaned, _ = clean_ocr_text_optimized(plain)
        s = cleaned.replace("__OCR_RANGE__", "–")
        for match in MARKER.finditer(s):
            a, b = match.span()
            spelling = match.group()
            term = spelling.upper()
            date = DATE.match(s[b:])
            start = number(date[1]) if date else None
            end = number(date[2]) if date else None
            century = term in ("SAECULO", "SÆCULO")
            if century and start and start > 30:
                start = None
            anchor = (a == 0 and spelling == term and term in ("ANNO DOMINI", "CIRCA ANNUM")
                      and start is not None and (not end or end >= start))
            yield dict(page=page, ocr_id=ocr_id, spelling=spelling, term=term,
                       before=s[max(0, a-100):a], after=s[b:b+160],
                       year=None if century else start, century=start if century else None,
                       end_year=end if start and not century else None, anchor=anchor)


def page_hits(row):
    page, key, text = row
    return list(occurrences(text, page, key))


def extract(db, pool=None):
    db.execute("PRAGMA query_only = ON")
    db.execute("BEGIN")
    volumes = []
    # Avoid scanning historic versions on databases with the partial current index.
    source = "ocr_results"
    if db.execute("SELECT 1 FROM sqlite_master WHERE type='index' AND name='idx_ocr_results_vol_page_current'").fetchone():
        source += " INDEXED BY idx_ocr_results_vol_page_current"
    for (volume,) in db.execute(f"SELECT DISTINCT volume_id FROM {source} WHERE is_current=1 ORDER BY volume_id"):
        rows = db.execute(f"""
            SELECT page_num, id, text_content FROM {source}
            WHERE volume_id=? AND is_current=1 ORDER BY page_num, id
        """, (volume,))
        hits = []
        pages = 0
        batches = pool.imap(page_hits, list(rows), chunksize=16) if pool else map(page_hits, rows)
        for batch in batches:
            pages += 1
            hits.extend(batch)
        logging.debug("%s: %d páginas", volume, pages)
        volumes.append(dict(id=volume, pages=pages, hits=hits))
    return volumes


def chronology(volumes):
    previous = {}
    for volume in volumes:
        series = re.match(r"\D+", volume["id"])[0]
        dates = [hit["year"] for hit in volume["hits"] if hit["anchor"]]
        volume.update(series=series, anchors=len(dates), median=median(dates) if dates else None,
                      info=None)
        if not dates:
            continue
        prior = previous.get(series)
        if prior and volume["median"] < prior["median"]:
            message = (f'{volume["id"]} ({volume["median"]:g}) anterior a '
                       f'{prior["id"]} ({prior["median"]:g}) pela mediana dos anos iniciais.')
            volume["info"] = message
            logging.info(message)
        previous[series] = volume


def write_report(volumes, output):
    chronology(volumes)
    payload = json.dumps(dict(terms=TERMS, volumes=volumes), ensure_ascii=False,
                         separators=(",", ":"))
    template = (ROOT / "templates/chronology.html").read_text(encoding="utf-8")
    output.mkdir(parents=True, exist_ok=True)
    (output / "cronologia.json").write_text(payload, encoding="utf-8")
    # Keep the standalone report safe even if OCR contains a closing script tag.
    (output / "index.html").write_text(template.replace("__OCR_DATA__", payload.replace("<", r"\u003c")),
                                       encoding="utf-8")
    logging.info("%d volumes, %d páginas, %d ocorrências", len(volumes),
                 sum(v["pages"] for v in volumes), sum(len(v["hits"]) for v in volumes))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--db", type=Path, default=ROOT / "data/ocr_versions.db")
    parser.add_argument("--output", type=Path, default=ROOT / "build/cronologia")
    args = parser.parse_args()
    logging.basicConfig(level=logging.INFO, format="%(levelname)s %(message)s")
    try:
        with Pool(8) as pool, closing(sqlite3.connect(args.db.resolve().as_uri() + "?mode=ro", uri=True)) as db:
            volumes = extract(db, pool)
        write_report(volumes, args.output)
    except (OSError, sqlite3.Error) as error:
        parser.error(str(error))


if __name__ == "__main__":
    main()
