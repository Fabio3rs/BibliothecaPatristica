import json
import random
import sqlite3
import sys
import unicodedata
from pathlib import Path

import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

import sample


def make_page_pairs(root):
    volume = root / "PG002"
    (volume / "images").mkdir(parents=True)
    (volume / "text").mkdir()
    for number in (377, 378, 489):
        (volume / "images" / f"scan-uuid-{number}.png").write_bytes(b"image")
        (volume / "text" / f"text-uuid-{number}.txt").write_text("verbum", encoding="utf-8")
    return volume


def test_explicit_pages_use_existing_pairs_without_sampling(tmp_path, monkeypatch):
    volume = make_page_pairs(tmp_path / "teste")
    conn = sample.open_db(str(tmp_path / "ocr.db"))
    report = sample.create_ingestion_report(db_path=str(tmp_path / "ocr.db"), root=str(volume.parent), mode="append", per_volume=1)
    monkeypatch.setattr(sample, "select_prioritized_pages", lambda *a, **kw: pytest.fail("Não deve sortear"))
    sample.sample_and_ingest(volume.parent, conn, 1, "manual", volume_names={"PG002"},
                             page_numbers={377, 489}, dry_run=True, report=report)
    assert report["volumes"]["PG002"]["page_ids"] == ["PG002-377", "PG002-489"]
    assert report["summary"]["pages_planned"] == 2
    assert conn.execute("SELECT COUNT(*) FROM sessions").fetchone()[0] == 0
    conn.close()


def test_explicit_page_missing_text_fails_before_session(tmp_path):
    volume = make_page_pairs(tmp_path / "teste")
    (volume / "text" / "text-uuid-377.txt").unlink()
    conn = sample.open_db(str(tmp_path / "ocr.db"))
    with pytest.raises(sample.IngestionError, match="sem par imagem/texto"):
        sample.sample_and_ingest(volume.parent, conn, 10, "manual", volume_names={"PG002"}, page_numbers={377, 489})
    assert conn.execute("SELECT COUNT(*) FROM sessions").fetchone()[0] == 0
    conn.close()


def test_explicit_page_repeat_preserves_human_review(tmp_path):
    volume = make_page_pairs(tmp_path / "teste")
    conn = sample.open_db(str(tmp_path / "ocr.db"))
    session = sample.create_session(conn, "original", 1, ["PG002"])
    sample.insert_line(conn, session, make_line(page_id="PG002-0377", image_path=str(volume / "images" / "scan-uuid-377.png")))
    conn.execute("UPDATE lines SET reviewed_text='correção humana', status='corrected'")
    conn.commit()
    sample.sample_and_ingest(volume.parent, conn, 10, "manual", volume_names={"PG002"}, page_numbers={377})
    assert tuple(conn.execute("SELECT reviewed_text, status FROM lines").fetchone()) == ("correção humana", "corrected")
    assert conn.execute("SELECT COUNT(*) FROM sessions").fetchone()[0] == 1
    conn.close()


def test_manual_dry_run_does_not_create_database(tmp_path, monkeypatch, capsys):
    volume = make_page_pairs(tmp_path / "teste")
    db = tmp_path / "new.db"
    monkeypatch.setattr(sys, "argv", ["sample.py", "--root", str(volume.parent), "--db", str(db),
                                      "--volume", "PG002", "--page", "377", "--page", "377", "--dry-run"])
    sample.main()
    assert not db.exists()
    assert "1 página(s) seriam processadas" in capsys.readouterr().out


@pytest.mark.parametrize("options", [[], ["--volume", "PG001", "--volume", "PG002"],
                                    ["--volume", "PG002", "--resample"]])
def test_manual_pages_reject_ambiguous_or_destructive_options(tmp_path, monkeypatch, options):
    monkeypatch.setattr(sys, "argv", ["sample.py", "--root", str(tmp_path), "--page", "377", *options])
    with pytest.raises(SystemExit) as exc:
        sample.main()
    assert exc.value.code == 2


def make_line(
    *,
    page_id: str = "PG001-001",
    image_path: str,
    bbox: dict | None = None,
    text: str = "linea",
) -> dict:
    return {
        "page_id": page_id,
        "volume": page_id.split("-", 1)[0],
        "image_path": image_path,
        "line_index": 0,
        "bbox": bbox or {"x": 10, "y": 20, "w": 90, "h": 30},
        "line_image": b"png",
        "tesseract_text": text,
        "detected_lang": "Latin",
    }


def test_bbox_virtual_columns_are_indexed_and_exact_duplicates_are_rejected(tmp_path):
    db_path = tmp_path / "ocr.db"
    image_path = tmp_path / "page.png"
    conn = sample.open_db(str(db_path))
    session_id = sample.create_session(conn, "teste", 0, [])

    sample.insert_line(conn, session_id, make_line(image_path=str(image_path)))
    conn.commit()

    columns = {row[1] for row in conn.execute("PRAGMA table_xinfo(lines)")}
    assert {"bbox_x", "bbox_y", "bbox_w", "bbox_h"} <= columns
    assert tuple(
        conn.execute(
            "SELECT bbox_x, bbox_y, bbox_w, bbox_h FROM lines"
        ).fetchone()
    ) == (10, 20, 90, 30)

    conn.execute(
        "UPDATE lines SET bbox = ? WHERE id = 1",
        (json.dumps({"x": 12, "y": 22, "w": 88, "h": 28}),),
    )
    assert tuple(
        conn.execute(
            "SELECT bbox_x, bbox_y, bbox_w, bbox_h FROM lines"
        ).fetchone()
    ) == (12, 22, 88, 28)

    indexes = {row[1] for row in conn.execute("PRAGMA index_list(lines)")}
    assert "idx_lines_page_bbox_lookup" in indexes
    assert "idx_lines_image_bbox_lookup" in indexes
    assert "idx_lines_created_at" in indexes
    assert "uq_lines_page_bbox_exact" in indexes
    query_plan = " ".join(
        str(value)
        for row in conn.execute(
            "EXPLAIN QUERY PLAN SELECT id FROM lines WHERE page_id=? AND bbox_x<?",
            ("PG001-001", 100),
        )
        for value in row
    )
    assert "USING INDEX" in query_plan or "USING COVERING INDEX" in query_plan

    with pytest.raises(sqlite3.IntegrityError):
        sample.insert_line(
            conn,
            session_id,
            make_line(
                image_path=str(tmp_path / "alias.png"),
                bbox={"x": 12, "y": 22, "w": 88, "h": 28},
            ),
        )
    conn.close()


def test_bbox_iou_and_material_conflict_threshold(tmp_path):
    first = {"x": 0, "y": 0, "w": 90, "h": 20}
    at_threshold = {"x": 10, "y": 0, "w": 90, "h": 20}
    assert sample.bbox_iou(first, at_threshold) == pytest.approx(0.8)

    db_path = tmp_path / "ocr.db"
    image_path = tmp_path / "page.png"
    conn = sample.open_db(str(db_path))
    session_id = sample.create_session(conn, "teste", 0, [])
    sample.insert_line(
        conn,
        session_id,
        make_line(image_path=str(image_path), bbox=first),
    )
    conn.commit()

    assert sample.find_bbox_conflict(
        conn, "PG001-001", str(tmp_path / "alias.png"), at_threshold
    ) == 1
    assert sample.find_bbox_conflict(
        conn, "PG999-001", str(image_path), at_threshold
    ) == 1
    assert sample.find_bbox_conflict(
        conn,
        "PG001-001",
        str(image_path),
        {"x": 200, "y": 0, "w": 90, "h": 20},
    ) is None
    conn.close()


def test_nonconflicting_page_insert_is_atomic_and_normalizes_nfc(tmp_path):
    db_path = tmp_path / "ocr.db"
    image_path = tmp_path / "page.png"
    conn = sample.open_db(str(db_path))
    session_id = sample.create_session(conn, "teste", 0, [])
    sample.insert_line(
        conn,
        session_id,
        make_line(
            image_path=str(image_path),
            bbox={"x": 0, "y": 0, "w": 90, "h": 20},
        ),
    )
    conn.commit()

    decomposed = "λόγος Cafe\u0301"
    result = {
        "page_id": "PG001-001",
        "volume": "PG001",
        "image_path": str(image_path),
        "detected_lang": "Greek",
        "rows": [
            {
                "line_index": 1,
                "bbox": {"x": 10, "y": 0, "w": 90, "h": 20},
                "line_image": b"conflict",
                "tesseract_text": "duplicada",
            },
            {
                "line_index": 2,
                "bbox": {"x": 0, "y": 100, "w": 90, "h": 20},
                "line_image": b"new",
                "tesseract_text": decomposed,
            },
        ],
    }

    assert sample.insert_nonconflicting_page(conn, session_id, result) == (1, 1)
    stored = conn.execute(
        "SELECT tesseract_text FROM lines WHERE line_index = 2"
    ).fetchone()[0]
    assert stored == unicodedata.normalize("NFC", decomposed)
    assert unicodedata.is_normalized("NFC", stored)
    conn.close()


@pytest.mark.parametrize(
    ("text", "expected"),
    [
        ('<bloco script="misto">λόγος verbum</bloco>', "mixed"),
        ('<bloco script="grego">λόγος</bloco><bloco script="latino">verbum</bloco>', "greek"),
        ("λόγος verbum", "mixed"),
        ("μόνος", "greek"),
        ("verbum", "other"),
    ],
)
def test_classify_ocr_text(text, expected):
    assert sample.classify_ocr_text(text) == expected


def test_priority_counts_use_50_40_10_and_redistribute_shortages():
    assert sample.priority_targets(10) == {"mixed": 5, "greek": 4, "other": 1}
    assert sample.priority_targets(1) == {"mixed": 1, "greek": 0, "other": 0}
    assert sample.allocate_priority_counts(
        10, {"mixed": 2, "greek": 20, "other": 20}
    ) == {"mixed": 2, "greek": 7, "other": 1}


def test_prioritized_selection_is_reproducible_and_excludes_existing_material(tmp_path):
    pairs = []
    classes = ["mixed"] * 6 + ["greek"] * 5 + ["other"] * 2
    for index, script_class in enumerate(classes):
        image = tmp_path / f"PG001-{index:03d}.png"
        text = tmp_path / f"source-{index:03d}.txt"
        content = {
            "mixed": '<bloco script="misto">λόγος verbum</bloco>',
            "greek": '<bloco script="grego">λόγος</bloco>',
            "other": '<bloco script="latino">verbum</bloco>',
        }[script_class]
        text.write_text(content, encoding="utf-8")
        pairs.append((image, text, f"PG001-{index:03d}"))

    kwargs = {
        "pairs": pairs,
        "per_volume": 10,
        "existing_page_ids": {"PG001-000"},
        "existing_image_paths": set(),
    }
    selected_a, counts_a, existing_a = sample.select_prioritized_pages(
        rng=random.Random(42), **kwargs
    )
    selected_b, counts_b, existing_b = sample.select_prioritized_pages(
        rng=random.Random(42), **kwargs
    )

    assert [pair[2] for pair in selected_a] == [pair[2] for pair in selected_b]
    assert counts_a == counts_b == {"mixed": 5, "greek": 4, "other": 1}
    assert existing_a == existing_b == 1
    assert "PG001-000" not in {pair[2] for pair in selected_a}


def test_bbox_migration_is_idempotent(tmp_path):
    db_path = tmp_path / "ocr.db"
    legacy = sqlite3.connect(db_path)
    legacy.executescript(sample.DDL)
    legacy.execute(
        """
        INSERT INTO lines(page_id, volume, image_path, line_index, bbox)
        VALUES ('PG001-001', 'PG001', '/tmp/page.png', 0, ?)
        """,
        (json.dumps({"x": 4, "y": 5, "w": 6, "h": 7}),),
    )
    legacy.commit()
    legacy.close()

    conn = sample.open_db(str(db_path))
    columns = [row[1] for row in conn.execute("PRAGMA table_xinfo(lines)")]
    assert columns.count("bbox_x") == 1
    assert columns.count("bbox_y") == 1
    assert columns.count("bbox_w") == 1
    assert columns.count("bbox_h") == 1
    assert tuple(
        conn.execute(
            "SELECT bbox_x, bbox_y, bbox_w, bbox_h FROM lines"
        ).fetchone()
    ) == (4, 5, 6, 7)
    conn.close()

    sample.open_db(str(db_path)).close()


def test_unexpected_integrity_error_is_raised_and_reported(tmp_path):
    conn = sample.open_db(str(tmp_path / "ocr.db"))
    report = sample.create_ingestion_report(
        db_path=str(tmp_path / "ocr.db"),
        root=str(tmp_path),
        mode="append",
        per_volume=1,
    )
    result = {
        "page_id": "PG001-001",
        "volume": "PG001",
        "image_path": str(tmp_path / "page.png"),
        "detected_lang": "Latin",
        "rows": [
            {
                "line_index": 0,
                "bbox": {"x": 0, "y": 0, "w": 20, "h": 20},
                "line_image": b"png",
                "tesseract_text": "linea",
            }
        ],
    }

    with pytest.raises(sqlite3.IntegrityError):
        sample.insert_nonconflicting_page(conn, 999999, result, report=report)

    assert conn.execute("SELECT COUNT(*) FROM lines").fetchone()[0] == 0
    assert report["issues"][0]["code"] == "unexpected_integrity_error"
    assert report["issues"][0]["sqlite_errorname"] == "SQLITE_CONSTRAINT_FOREIGNKEY"
    conn.close()


def test_interrupted_ingestion_removes_empty_session_and_records_issue(
    tmp_path, monkeypatch
):
    volume = tmp_path / "teste" / "PG001"
    (volume / "images").mkdir(parents=True)
    (volume / "text").mkdir()
    (volume / "images" / "PG001-001.png").write_bytes(b"not-opened")
    (volume / "text" / "source-001.txt").write_text(
        '<bloco script="misto">λόγος verbum</bloco>', encoding="utf-8"
    )
    conn = sample.open_db(str(tmp_path / "ocr.db"))
    report = sample.create_ingestion_report(
        db_path=str(tmp_path / "ocr.db"),
        root=str(volume.parent),
        mode="append",
        per_volume=1,
    )

    class BrokenPool:
        def __init__(self, *args, **kwargs):
            pass

        def __enter__(self):
            raise RuntimeError("worker startup failed")

        def __exit__(self, *args):
            return False

    monkeypatch.setattr(sample.mp, "Pool", BrokenPool)
    with pytest.raises(RuntimeError, match="worker startup failed"):
        sample.sample_and_ingest(
            volume.parent,
            conn,
            1,
            "teste",
            jobs=1,
            report=report,
        )

    assert conn.execute("SELECT COUNT(*) FROM sessions").fetchone()[0] == 0
    assert report["session_id"] is None
    assert report["status"] == "failed"
    assert "ingestion_interrupted" in {
        issue["code"] for issue in report["issues"]
    }
    conn.close()


def test_interrupted_session_preserves_partial_counts(tmp_path):
    conn = sample.open_db(str(tmp_path / "ocr.db"))
    session_id = sample.create_session(conn, "teste", 0, [])
    sample.insert_line(
        conn,
        session_id,
        make_line(image_path=str(tmp_path / "page.png")),
    )
    conn.commit()

    count, volumes = sample.finalize_interrupted_session(conn, session_id)

    assert count == 1
    assert volumes == ["PG001"]
    row = conn.execute(
        "SELECT sample_size, volumes FROM sessions WHERE id = ?", (session_id,)
    ).fetchone()
    assert row["sample_size"] == 1
    assert json.loads(row["volumes"]) == ["PG001"]
    conn.close()


def test_no_volumes_is_a_reported_failure(tmp_path):
    conn = sample.open_db(str(tmp_path / "ocr.db"))
    report = sample.create_ingestion_report(
        db_path=str(tmp_path / "ocr.db"),
        root=str(tmp_path),
        mode="append",
        per_volume=1,
    )

    with pytest.raises(sample.IngestionError, match="Nenhum volume"):
        sample.sample_and_ingest(tmp_path, conn, 1, "teste", report=report)

    assert report["issues"][0]["code"] == "no_volumes"
    conn.close()


def test_cli_failure_exits_nonzero_and_writes_json_report(tmp_path, monkeypatch):
    report_path = tmp_path / "report.json"
    monkeypatch.setattr(
        sys,
        "argv",
        [
            "sample.py",
            "--root",
            str(tmp_path),
            "--db",
            str(tmp_path / "ocr.db"),
            "--append",
            "--report",
            str(report_path),
        ],
    )

    with pytest.raises(SystemExit) as exc_info:
        sample.main()

    assert exc_info.value.code == 1
    payload = json.loads(report_path.read_text(encoding="utf-8"))
    assert payload["status"] == "failed"
    assert payload["finished_at"]
    assert "no_volumes" in {issue["code"] for issue in payload["issues"]}


def test_resample_dry_run_is_rejected(tmp_path, monkeypatch, capsys):
    monkeypatch.setattr(
        sys,
        "argv",
        [
            "sample.py",
            "--root",
            str(tmp_path),
            "--db",
            str(tmp_path / "ocr.db"),
            "--resample",
            "--dry-run",
        ],
    )

    with pytest.raises(SystemExit) as exc_info:
        sample.main()

    assert exc_info.value.code == 2
    assert "--resample não pode ser combinado" in capsys.readouterr().err


@pytest.mark.parametrize(
    ("text", "expected"),
    [
        ("Église, co\u0308te, æ, œ. 123", "Latin"),
        ("Ἐν ἀρχῇ ἦν ὁ λόγος.", "Greek"),
        ("λόγος — verbum ¹", "Mixed"),
        ("123 — …", None),
        ("ܫܠܡܐ", None),
        ("العربية", None),
        ("ab ሀ", None),
        ("αβ Ϣ", None),  # copta no bloco Unicode Greek and Coptic
        ("version Евангеліе", None),
    ],
)
def test_po_unicode_scripts(text, expected):
    assert sample.po_lines.line_script(text) == expected


def test_po_priority_ignores_labels_and_notes(tmp_path):
    path = tmp_path / "page.txt"
    path.write_text(
        '<pagina><bloco script="latino">Ἐν ἀρχῇ</bloco>'
        '<notas>verbum</notas></pagina>', encoding="utf-8",
    )
    assert sample.page_priority("PO002-1", path) == "greek"
    path.write_text(
        '<pagina><bloco script="grego">ܫܠܡܐ\n[ilegivel]</bloco></pagina>',
        encoding="utf-8",
    )
    assert sample.page_priority("PO002-1", path) is None
    pairs = [(tmp_path / "page.png", path, "PO002-1")]
    assert sample.select_prioritized_pages(pairs, 1, random.Random(1))[0] == []
    path.write_text('<pagina><bloco script="latino">', encoding="utf-8")
    assert sample.page_priority("PO002-1", path) is None


def test_po_real_crops_keep_indices_and_per_line_script(tmp_path, monkeypatch):
    volume = tmp_path / "PO002"
    volume.mkdir()
    assert sample.find_volumes(tmp_path) == [volume]
    path = volume / "page.txt"
    path.write_text(
        '<pagina><bloco script="siriaco">Verbum Dei\nܫܠܡܐ\n'
        'Ἐν ἀρχῇ ἦν ὁ λόγος\nλόγος verbum\nFrançais Евангеліе</bloco></pagina>',
        encoding="utf-8",
    )
    assert sample.page_priority("PO002-237", path) == "mixed"
    texts = ["Verbum Dei", "falsum latinum", "Ἐν ἀρχῇ ἦν ὁ λόγοs", "λόγος verbum",
             "Français Евангеліе", "123"]
    lines = [
        {"text": text, "bbox": {"x": 2, "y": i * 20, "w": 70, "h": 15}}
        for i, text in enumerate(texts)
    ]
    image = sample.np.full((130, 80), 255, dtype=sample.np.uint8)
    monkeypatch.setattr(sample.cv2, "imread", lambda *_: image)
    monkeypatch.setattr(sample, "preprocess_image", lambda **_: (image, image))
    monkeypatch.setattr(sample, "tesseract_lines", lambda _: lines)
    monkeypatch.setattr(sample.pytesseract, "image_to_osd", lambda *a, **kw: pytest.fail("OSD"))
    result = sample._process_page("page.png", str(path), "PO002-237", "PO002", "adaptive_soft")
    assert result["filtered_lines"] == 3
    conn = sample.open_db(str(tmp_path / "test.db"))
    session = sample.create_session(conn, "teste", 1, ["PO002"])
    assert sample.insert_nonconflicting_page(conn, session, result) == (3, 0)
    rows = conn.execute(
        "SELECT line_index, detected_lang, tesseract_text FROM lines ORDER BY line_index"
    )
    assert [tuple(row) for row in rows] == [
        (0, "Latin", texts[0]), (2, "Greek", texts[2]), (3, "Mixed", texts[3]),
    ]
    conn.close()
