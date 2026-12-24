import io
import json
import subprocess
import sys
from pathlib import Path

from PIL import Image
import pytest

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))

import infer
import sample


@pytest.fixture
def db(tmp_path):
    path = tmp_path / "test.db"
    buffer = io.BytesIO()
    Image.new("L", (120, 32), 240).save(buffer, format="PNG")
    conn = sample.open_db(str(path))
    for _ in range(3):
        conn.execute(
            "INSERT INTO lines (line_image, tesseract_text, qwen_text) VALUES (?, ?, ?)",
            (buffer.getvalue(), "λόγος", "anterior"),
        )
    conn.commit()
    conn.close()
    return path


@pytest.mark.parametrize(
    "mode,error,skipped",
    [
        ("audit", False, False),
        ("apply", False, True),
        ("apply", True, False),
    ],
)
def test_native_command_and_worker_limit(
    db, monkeypatch, mode, error, skipped
):
    calls = []

    def native(command, **kwargs):
        calls.append(command)
        assert kwargs["check"]
        if len(calls) == 1:
            assert command == [str(infer.JEV_BIN), "--init-db", str(db)]
            return subprocess.CompletedProcess(command, 0)
        assert command == [
            str(infer.JEV_BIN), "--evaluate", "--store", str(db), "1",
            "offline", mode, "pending", "line_image",
        ]
        assert kwargs["input"].startswith(b"\x89PNG")
        result = {"applied": skipped, "error": "transport" if error else ""}
        return subprocess.CompletedProcess(command, 0, json.dumps(result).encode())

    def ocr(*args, **kwargs):
        assert not skipped
        return "λόγος"

    monkeypatch.setattr(infer.subprocess, "run", native)
    monkeypatch.setattr(infer, "call_ollama_vision", ocr)
    monkeypatch.setenv("AI_GATEWAY_API_KEY", "offline")
    monkeypatch.setattr(
        sys,
        "argv",
        [
            "infer.py",
            "--db",
            str(db),
            "--jev-filter",
            mode,
            "--limit",
            "1",
            "--jobs",
            "1",
            "--run-id",
            "offline",
        ],
    )
    infer.main()
    conn = infer.connect_db(str(db))
    assert len(calls) == 2
    line = conn.execute("SELECT * FROM lines WHERE id=1").fetchone()
    if not skipped:
        assert line["status"] == "inferred"
    assert line["qwen_text"] == ("anterior" if skipped else "λόγος")
    assert line["runs"] == int(not skipped)
    assert (
        conn.execute("SELECT count(*) FROM lines WHERE status='pending'").fetchone()[0]
        == 2
    )
    assert conn.execute("SELECT count(*) FROM line_versions").fetchone()[0] == int(
        not skipped
    )
    conn.close()


@pytest.mark.parametrize("flag", ["--dry-run", "--auto-refuse", "--rerun-tesseract"])
def test_incompatible_modes_never_call_gateway(flag, db, monkeypatch):
    monkeypatch.setenv("AI_GATEWAY_API_KEY", "offline")
    monkeypatch.setattr(
        sys, "argv", ["infer.py", "--db", str(db), "--jev-filter", "audit", flag]
    )
    monkeypatch.setattr(infer.subprocess, "run", lambda *a, **kw: pytest.fail("chamada não esperada"))
    with pytest.raises(SystemExit) as exc:
        infer.main()
    assert exc.value.code == 2
