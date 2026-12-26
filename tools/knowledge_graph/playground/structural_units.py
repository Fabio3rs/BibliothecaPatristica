"""Optional local cppsemanticchunker adapter for the exact KG model text."""
from __future__ import annotations

import json
from collections import defaultdict
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory

from .common import digest, dumps
from .ocr_adapter import prepare_model_ocr

INSTRUCTIONS = (
    'OCR STRUCTURE\n'
    'ocr.structure describes provisional divisions within each OCR block. Each starts_with '
    'is a short literal prefix. Read across boundaries when needed. Script codes describe '
    'writing systems only. Check parallel passages against their actual content. '
    'Use the original ocr.blocks IDs and text for OCR evidence. Never cite a unit ID.'
)


def _spans(spans, data, cursor, positions):
    """Validate a lossless partition and convert UTF-8 boundaries to Python indices."""
    if not isinstance(spans, list) or not spans:
        raise ValueError('Missing structural spans')
    for span in spans:
        start, end = span['start_byte'], span['end_byte']
        if (type(start) is not int or type(end) is not int or start != cursor
                or not start < end <= len(data)):
            raise ValueError('Invalid or non-contiguous structural spans')
        positions[end] = positions[start] + len(data[start:end].decode('utf-8'))
        cursor = end
    return cursor


def project(ocr, page):
    if (page['schema_version'] != 'chunk-page-v1' or page['offset_basis'] != 'input_block_utf8_bytes'
            or page['input_format'] != 'kg-blocks' or page['options']['mode'] != 'structural'):
        raise ValueError('Incompatible cppsemanticchunker contract')
    blocks = ocr['blocks']
    if [b['id'] for b in page['blocks']] != [b['id'] for b in blocks]:
        raise ValueError('Chunker changed OCR block order or IDs')
    script_warnings = defaultdict(set)
    for warning in page['warnings']:
        if 'script' in warning['code']:
            script_warnings[warning['block_id']].add(warning['code'])
    structure, records = [], []
    units = iter(page['units'])
    sentences = iter(page['sentences'])
    seen = set()
    for original, block in zip(blocks, page['blocks']):
        bid, text = original['id'], original['text']
        data = text.encode('utf-8')
        if text != block['text'] or digest(data) != block['text_sha256']:
            raise ValueError(f'Chunker changed OCR text for {bid}')
        positions = {0: 0}
        if (data or block['script_runs']) and _spans(block['script_runs'], data, 0, positions) != len(data):
            raise ValueError(f'Incomplete script coverage for {bid}')
        summary = {'block_id': bid, 'scripts': block['script_observed'], 'units': []}
        if bid in script_warnings:
            summary['script_warnings'] = sorted(script_warnings[bid])
        cursor = 0
        while cursor < len(data):
            unit = next(units)
            if unit['block_id'] != bid or unit['id'] in seen:
                raise ValueError('Invalid structural unit order or ID')
            seen.add(unit['id'])
            end = _spans(unit['spans'], data, cursor, positions)
            begin = positions[cursor]
            for sid in unit['sentence_ids']:
                sentence = next(sentences)
                if sentence['id'] != sid or sid in seen or sentence['block_id'] != bid:
                    raise ValueError('Invalid structural sentence reference')
                seen.add(sid)
                cursor = _spans(sentence['spans'], data, cursor, positions)
            if cursor != end:
                raise ValueError('Sentence coverage disagrees with structural unit')
            item = {'id': unit['id'], 'kind': unit['kind']}
            if unit.get('section') is not None:
                item['section'] = unit['section']
            if begin or end < len(data):
                item['starts_with'] = text[begin:positions[end]].lstrip()[:40]
            summary['units'].append(item)
            records.append(dict(unit, start=begin, end=positions[end]))
        structure.append(summary)
    if next(units, None) is not None or next(sentences, None) is not None:
        raise ValueError('Unexpected trailing structural records')
    audit = {k: page[k] for k in ('schema_version', 'algorithm_version', 'transform_version',
                                   'offset_basis', 'options', 'source_sha256', 'warnings')}
    audit['blocks'] = [{k: b[k] for k in ('id', 'text_sha256', 'script_declared', 'script_effective',
                                        'script_source', 'script_runs')} for b in page['blocks']]
    audit['units'] = records
    audit['sentences'] = [{k: s[k] for k in ('id', 'block_id', 'spans')} for s in page['sentences']]
    return structure, audit


def segment(snapshot, executable):
    ocr, _ = prepare_model_ocr(snapshot['ocr'])
    raw = dumps({'ocr': ocr}).encode('utf-8')
    with TemporaryDirectory(prefix='kg-structure-') as tmp:
        path = Path(tmp) / 'blocks.json'
        path.write_bytes(raw)
        try:
            result = subprocess.run(
                [Path(executable).resolve(), '--input', path, '--input-format', 'kg-blocks',
                 '--mode', 'structural', '--format', 'jsonl'],
                capture_output=True, timeout=60, check=True)
        except subprocess.CalledProcessError as exc:
            raise ValueError(f'Chunker failed ({exc.returncode}): {exc.stderr[:500].decode(errors="replace")}') from exc
        except (OSError, subprocess.TimeoutExpired) as exc:
            raise ValueError(f'Cannot run structural chunker: {exc}') from exc
    try:
        page = json.loads(result.stdout)
        if page['source_sha256'] != digest(raw):
            raise ValueError('Chunker input hash mismatch')
        return project(ocr, page)
    except (KeyError, TypeError, StopIteration, ValueError) as exc:
        raise ValueError(f'Invalid structural chunker result: {exc}') from exc
