import json
import subprocess
from copy import deepcopy
from pathlib import Path

import pytest

from tools.knowledge_graph.playground.common import digest, dumps
from tools.knowledge_graph.playground.experiment_runner import plan_experiment
from tools.knowledge_graph.playground.snapshot_v2 import demo_snapshot
from tools.knowledge_graph.playground.storage import Store
from tools.knowledge_graph.playground.structural_units import segment


def fake_chunker(command, **kwargs):
    raw = Path(command[2]).read_bytes()
    block, = json.loads(raw)['ocr']['blocks']
    assert block['text'] == 'ἀρχή. Verbum.'
    boundaries = [0, len('ἀρχή. '.encode()), len(block['text'].encode())]
    spans = [dict(start_byte=a, end_byte=b) for a, b in zip(boundaries, boundaries[1:])]
    block.update(text_sha256=digest(block['text']), script_declared='latino',
                 script_observed=['Grek', 'Latn'], script_effective='mixed',
                 script_source='ocr+icu', script_runs=[dict(s, script=code) for s, code in
                                                       zip(spans, ['Grek', 'Latn'])])
    page = dict(schema_version='chunk-page-v1', algorithm_version='structural-1',
                transform_version='test', source_sha256=digest(raw), options={'mode': 'structural'},
                warnings=[], input_format='kg-blocks', offset_basis='input_block_utf8_bytes',
                blocks=[block], units=[], sentences=[])
    for i, span in enumerate(spans):
        page['units'].append(dict(id=f'u{i}', kind='paragraph', block_id='b1',
                                  sentence_ids=[f's{i}'], spans=[span]))
        page['sentences'].append(dict(id=f's{i}', block_id='b1', spans=[span]))
    return subprocess.CompletedProcess(command, 0, stdout=dumps(page).encode())


def sample():
    snap = demo_snapshot()
    snap['ocr']['blocks'] = [{'id': 'b1', 'script': 'latino', 'text': 'ἀρχή. Ver-\nbum.'}]
    return snap


def test_optional_structure_is_local_and_reused(tmp_path, monkeypatch):
    calls = []

    def invoke(command, **kwargs):
        calls.append(Path(command[2]))
        return fake_chunker(command, **kwargs)

    monkeypatch.setattr(subprocess, 'run', invoke)
    store = Store(tmp_path / 'test.db')
    case = store.case(sample())
    before = deepcopy(case)
    configs = [{'provider': 'fixture', 'model': 'starter-demo'}]

    def prepare(**options):
        exp = plan_experiment(store, [case], configs, modes=['concepts_only', 'concepts_relations'],
                              variants=['navigation-v1.1-unicode-topics-arguments'], **options)
        return store.get_run(store.list_runs(exp)[0]['id'])['prepared']

    a = prepare()
    b = prepare(structural_chunker=tmp_path / 'chunker')
    assert case == before and len(calls) == 1 and not calls[0].exists()
    assert a['schema_hash'] == b['schema_hash'] and a['input_hash'] != b['input_hash']
    assert 'structure' not in a['user_payload']['ocr']
    ocr = b['user_payload']['ocr']
    assert ocr['blocks'] == a['user_payload']['ocr']['blocks']
    assert ocr['structure'][0]['units'][1]['starts_with'] == 'Verbum.'
    assert 'start_byte' not in b['user_prompt']
    unit = b['ocr_preparation']['structure']['units'][1]
    assert ocr['blocks'][0]['text'][unit['start']:unit['end']] == 'Verbum.'


@pytest.mark.parametrize('defect', ['hash', 'text', 'split', 'gap', 'reference', 'missing', 'duplicate'])
def test_invalid_chunker_result(monkeypatch, defect):
    def invoke(command, **kwargs):
        result = fake_chunker(command, **kwargs)
        page = json.loads(result.stdout)
        if defect == 'hash':
            page['source_sha256'] = 'wrong'
        elif defect == 'text':
            page['blocks'][0]['text'] = 'changed'
        elif defect == 'split':
            page['blocks'][0]['script_runs'][0]['end_byte'] = 1
        elif defect == 'gap':
            page['units'][1]['spans'][0]['start_byte'] += 1
        elif defect == 'reference':
            page['sentences'][0]['block_id'] = 'b2'
        elif defect == 'missing':
            page['units'].pop()
        elif defect == 'duplicate':
            page['units'][1]['id'] = 'u0'
        result.stdout = dumps(page).encode()
        return result

    monkeypatch.setattr(subprocess, 'run', invoke)
    with pytest.raises(ValueError, match='Invalid structural chunker result'):
        segment(sample(), 'chunker')


def test_chunker_unavailable(tmp_path):
    with pytest.raises(ValueError, match='Cannot run structural chunker'):
        segment(sample(), tmp_path / 'missing')


def test_icu_integration():
    import os
    from tools.knowledge_graph.playground.ocr_adapter import parse_blocks

    executable = os.environ.get('CPPSEMANTICCHUNKER')
    if not executable:
        pytest.skip('Set CPPSEMANTICCHUNKER to the local executable for the ICU test')
    ocr = parse_blocks('<pagina><bloco script="latino">Ἐν ἀρχῇ ἦν ὁ λόγος</bloco>'
                       '<bloco script="latino">Verbum (λόγος) erat.</bloco>'
                       '<bloco>D\u0435us</bloco><bloco>α\u0313\u0301 𝛂.</bloco></pagina>')
    structure, audit = segment({'ocr': ocr}, executable)
    assert structure[0]['scripts'] == ['Grek']
    assert 'script_conflict_review_ocr' in structure[0]['script_warnings']
    assert structure[1]['scripts'] == ['Latn', 'Grek']
    assert 'short_script_change_inside_word' in structure[2]['script_warnings']
    assert audit['blocks'][0]['script_declared'] == 'latino'
    assert audit['units'][-1]['end'] == len(ocr['blocks'][-1]['text'])
