"""Regression test to guarantee that no volume has 0 works in patristic_indices.db or manifest.json."""

import json
import sqlite3
from pathlib import Path

DB_PATH = Path('/homessddata/Projects/pdfocr/data/patristic_indices.db')
MANIFEST_PATH = Path('/homessddata/Projects/pdfocr/web/public/indices/manifest.json')
TARGET_VOLUMES = ['PG024', 'PG116', 'PL124', 'PL167', 'PL171', 'PL218']
EXPECTED_MIN_WORKS = {
    'PG024': 11,
    'PG116': 4,
    'PL124': 12,
    'PL167': 14,
    'PL171': 12,
    'PL218': 5,
}


def test_no_zero_works_in_db():
    assert DB_PATH.exists()
    conn = sqlite3.connect(DB_PATH)
    cursor = conn.cursor()
    try:
        cursor.execute("""
            SELECT v.volume_id 
            FROM volumes v 
            LEFT JOIN works w ON v.volume_id = w.volume_id 
            GROUP BY v.volume_id 
            HAVING count(w.work_key) = 0
        """)
        zero_vols = [r[0] for r in cursor.fetchall()]
        assert zero_vols == [], f"Volumes with 0 works found in database: {zero_vols}"

        for vol_id, min_count in EXPECTED_MIN_WORKS.items():
            cursor.execute("SELECT count(*) FROM works WHERE volume_id = ?", (vol_id,))
            count = cursor.fetchone()[0]
            assert count >= min_count, f"{vol_id} has {count} works, expected at least {min_count}"
    finally:
        conn.close()


def test_no_zero_works_in_manifest():
    assert MANIFEST_PATH.exists()
    with open(MANIFEST_PATH, 'r', encoding='utf-8') as f:
        manifest = json.load(f)

    vols = manifest.get('volumes', manifest) if isinstance(manifest, dict) else manifest
    vol_dict = {v['volume_id']: v for v in vols if 'volume_id' in v}

    zero_vols = [vid for vid, v in vol_dict.items() if v.get('works_total', 0) == 0]
    assert zero_vols == [], f"Volumes with works_total == 0 found in manifest: {zero_vols}"

    for vol_id, min_count in EXPECTED_MIN_WORKS.items():
        assert vol_id in vol_dict, f"{vol_id} not in manifest"
        assert vol_dict[vol_id].get('works_total', 0) >= min_count, (
            f"{vol_id} in manifest has {vol_dict[vol_id].get('works_total')} works, expected at least {min_count}"
        )
