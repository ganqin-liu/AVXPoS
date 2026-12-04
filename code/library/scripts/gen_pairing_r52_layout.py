#!/usr/bin/env python3
"""Preserve the submitted R48 coefficient graphs over normalized R52 fields.

The checked-in reference contains exact function excerpts, not a second field
implementation. Changes: static linkage, alias-safe words in packing bridges,
and the reduced concat loop's digit count. The field adapter defines the new
storage lengths, normalizes arithmetic, and replaces old radix round trips.

Two-Fp2 values use the non-split YMM fp2_2x2x1 layout, like the two-way
scalar multiplication, instead of the original ZMM j/j+4 limb split
(fp2_2x2x2). Coefficient-to-slot placement is unchanged: slot k of the split
layout becomes slot k of [re0,im0,re1,im1] per digit. The mechanical rules in
Y_NAMES/translate_y rename split types and operations, and compress each split
permutation that moves low/high digit lanes as pairs. Three adapters that
address split lanes directly are replaced by Y_GLUE in the field adapter;
their pinned originals are rendered separately as a test reference.
"""
import argparse
import hashlib
import json
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[1]
REFERENCE = ROOT / 'reference/r48_pairing_layout.json'
FUNCTIONS = {
    'src/fp12_avx.c': [
        'line_dbl_vec_v2', 'line_add_vec_v1',
        'line_by_Px2_4x2x1w', 'line_by_Px2_2x2x2w',
        'sqr_fp4_2x2x2x1w_v1', 'sqr_fp4_1x2x2x2w_v1',
        'cyclotomic_sqr_fp12_vec_v1',
        'mul_fp6x2_2x2x2x1w', 'mul_fp6x2_4x2x1x1w', 'mul_fp6x2_1x2x2x2w',
        'sqr_fp12_vec_v1', 'mul_by_xy00z0_fp6x2_2x2x2x1w',
        'mul_by_xy00z0_fp6x2_4x2x1x1w', 'mul_by_xy00z0_fp12_vec_v1',
        'mul_fp12_vec_v3',
    ],
    'src/fp12_2x_avx.c': [
        'sqr_fp12_vec_v1_prepare_local', 'sqr_fp12_vec_v1_finish_local',
        'pack_mul_fp6_sqrx2_8x1x1w_local', 'unpack_mul_fp6_sqrx2_to_t_local',
        'dup_low_half_fp2_4x2x1w_local', 'dup_high_half_fp2_4x2x1w_local',
        'pack_concat_fp2_4x2x1_to_8x1x1_local',
        'unpack_concat_fp2x2_8x1x1_to_4x2x1_local',
        'mul_by_xy00z0_fp12_vec_v1_finish_local',
        'line_add_2x_impl', 'line_dbl_2x_impl', 'mul_by_xy00z0_fp12_2x',
        'pack_line_mul_inputs_packed_2x_local',
        'line_add_2x_packed_local', 'line_dbl_2x_packed_local',
        'sparse_acc_to_sqr_inputs_local', 'dense_acc_to_mul_inputs_local',
        'sparse_acc_to_mul_inputs_local', 'sqr_sparse_fp12_2x_to_dense_local',
        'line_sparse_to_sparse_acc_2x_local', 'sparse_mul_by_line_fp12_2x_local',
        'dense_mul_by_line_fp12_2x_local',
    ],
}


Y_NAMES = {
    'fp2_2x2x2w': 'fp2_2x2x1w', 'fp2x2_2x2x2w': 'fp2x2_2x2x1w',
    'fp4_1x2x2x2w': 'fp4_1x2x2x1w', 'fp4x2_1x2x2x2w': 'fp4x2_1x2x2x1w',
    'add_fp2_2x2x2w': 'add_fp2_2x2x1w', 'sub_fp2_2x2x2w': 'sub_fp2_2x2x1w',
    'as_fp2_2x2x2w': 'as_fp2_2x2x1w', 'sa_fp2_2x2x2w': 'sa_fp2_2x2x1w',
    'mul_fp2_2x2x2w': 'mul_fp2_2x2x1w', 'sqr_fp2_2x2x2w': 'sqr_fp2_2x2x1w',
    'add_fp2x2_2x2x2w': 'add_fp2x2_2x2x1w', 'add_fp2x2_2x2x2w_local': 'add_fp2x2_2x2x1w',
    'sub_fp2x2_2x2x2w': 'sub_fp2x2_2x2x1w',
    'mul_fp2x2_2x2x2w': 'mul_fp2x2_2x2x1w', 'sqr_fp2x2_2x2x2w': 'sqr_fp2x2_2x2x1w',
    'mul_by_u_plus_1_fp2x2_2x2x2w': 'mul_by_u_plus_1_fp2x2_2x2x1w',
    'mul_by_u_plus_1_fp2x2_2x2x2w_local': 'mul_by_u_plus_1_fp2x2_2x2x1w',
    'redc_fp2x2_2x2x2w': 'redc_fp2x2_2x2x1w', 'redc_fp2x2_2x2x2w_local': 'redc_fp2x2_2x2x1w',
    # One-Fp2 four-product and four-Fp products: split ZMM -> non-split YMM.
    'mul_fp2x2_1x4x2w': 'mul_fp2x2_1x4x1w',
    'mul_fpx2_4x2w': 'mul_fpx2_4x1w', 'redc_fpx2_4x2w': 'redc_fpx2_4x1w',
    'blend_0x0F_hl': 'blend_0x03_y', 'blend_0x0F_vl': 'blend_0x03_y',
    'perm_var_hl': 'perm_var_y', 'perm_var_vl': 'perm_var_y',
    # Both convert a component-duplicated D vector to a two-Fp2 vector.
    'conv_dltovl': 'conv_dtoy', 'conv_sltohl': 'conv_dtoy',
    'line_by_Px2_2x2x2w': 'line_by_Px2_2x2x1w',
    'sqr_fp4_1x2x2x2w_v1': 'sqr_fp4_1x2x2x1w_v1',
    'mul_fp6x2_1x2x2x2w': 'mul_fp6x2_1x2x2x1w',
}
Y_GLUE = ('sparse_acc_to_sqr_inputs_local', 'sparse_acc_to_mul_inputs_local',
          'line_sparse_to_sparse_acc_2x_local')
SPLIT_LEFT = re.compile(r'\b(?:\w*2x2x2w(?:_local)?|\w+_(?:hl|vl)|\w*1x4x2w|\w*fpx2_4x2w|VWORDS)\b')


def translate_y(body):
    """Rename split two-Fp2 operations; compress pair-preserving permutations."""
    body = re.sub(r'\b(?:' + '|'.join(map(re.escape, sorted(Y_NAMES, key=len, reverse=True))) + r')\b',
                  lambda m: Y_NAMES[m[0]], body)
    used = sorted(set(re.findall(r'perm_var_y\([^;]*?\b(m\d+)\)', body)))
    for name in used:
        match = re.search(r'const __m512i ' + name + r' = VSET\(([^)]*)\);', body)
        assert match, name
        lanes = [int(v) for v in reversed(match[1].split(','))]
        # Split lane 2*s+h holds digit j+4h of component s; Y lane s holds digit j.
        assert all(lanes[2*k] % 2 == 0 and lanes[2*k+1] == lanes[2*k]+1 for k in range(4)), (name, lanes)
        compressed = ', '.join(str(lanes[2*k] // 2) for k in range(4))
        body = re.sub(r'(perm_var_y\([^;]*?)\b' + name + r'\)', r'\1y_' + name + ')', body)
        declaration = f'const __m256i y_{name} = _mm256_setr_epi64x({compressed});'
        if re.search(r'\b' + name + r'\b', body.replace(match[0], '')):
            body = body.replace(match[0], match[0] + '\n  ' + declaration)
        else:
            body = body.replace(match[0], declaration)
    # Original comments still describe the R48 split graph; check code only.
    code = re.sub(r'//[^\n]*|/\*.*?\*/', '', body, flags=re.S)
    left = SPLIT_LEFT.findall(code)
    assert not left, left
    return body


def extract(source, name):
    match = re.search(r'^(?:(?:static|inline)\s+)*void\s+' + name + r'\(', source, re.M)
    assert match, name
    brace = source.index('{', match.start())
    depth, end = 1, brace + 1
    while depth:
        depth += (source[end] == '{') - (source[end] == '}')
        end += 1
    return source[match.start():end], source.count('\n', 0, match.start()) + 1


def import_original(path):
    files, functions = {}, []
    for filename, names in FUNCTIONS.items():
        source = (path / filename).read_text()
        files[filename] = hashlib.sha256(source.encode()).hexdigest()
        for name in names:
            body, line = extract(source, name)
            functions.append(dict(name=name, source=filename, line=line, body=body,
                                  sha256=hashlib.sha256(body.encode()).hexdigest()))
    REFERENCE.parent.mkdir(exist_ok=True)
    REFERENCE.write_text(json.dumps(dict(files=files, functions=functions), indent=2) + '\n')


def pinned(item):
    body = item['body']
    assert hashlib.sha256(body.encode()).hexdigest() == item['sha256']
    body = re.sub(r'^(?:(?:static|inline)\s+)*void\s+', 'static void ', body)
    body = re.sub(r'\buint64_t\b', 'r52_layout_word', body)
    if item['name'] == 'unpack_concat_fp2x2_8x1x1_to_4x2x1_local':
        assert '2 * NWORDS' in body
        body = body.replace('2 * NWORDS', 'NWORDS')
    return body


def render():
    reference = json.loads(REFERENCE.read_text())
    functions = reference['functions']
    out = ['/* Generated by gen_pairing_r52_layout.py from pinned R48 graphs.',
           ' * Coefficient placement is unchanged. Two-Fp2 values use the',
           ' * non-split YMM fp2_2x2x1 layout (as two-way scalar multiplication),',
           ' * not the original split fp2_2x2x2; split permutation constants are',
           ' * compressed by the checked rules in the generator.',
           ' * All products here are already reduced R416 [0,2p); the historical',
           ' * x2/dl names describe provenance, NOT double-length storage.',
           ' * Original comments describe the R48 graph; see the field adapter.',
           ' * BLST-derived formulas: Copyright Supranational LLC, Apache-2.0.',
           ' * See third_party/blst/LICENSE. */',
           '#pragma GCC diagnostic push',
           '#pragma GCC diagnostic ignored "-Wunused-variable"',
           '/* Every pinned graph is rendered; some are reference-only (unused). */',
           '#pragma GCC diagnostic ignored "-Wunused-function"']
    bodies = []
    assert set(Y_GLUE) <= {item['name'] for item in functions}
    for item in functions:
        header = '/* ' + item['source'] + ':' + str(item['line']) + ' SHA256 ' + item['sha256']
        body = pinned(item)
        if item['name'] in Y_GLUE:
            bodies.append(header + '\n * Split-lane adapter replaced by the Y version in'
                          ' pairing_r52_layout_field.h. */')
            continue
        body = translate_y(body)
        bodies.append(header + ' */\n' + body)
        out.append(body[:body.index('{')].strip() + ';')
    out += bodies
    out.append('#pragma GCC diagnostic pop')
    return '\n\n'.join(out) + '\n'


def render_split_reference():
    """Original split-lane adapters, for bitwise differential tests only."""
    reference = {item['name']: item for item in json.loads(REFERENCE.read_text())['functions']}
    out = ['/* Generated by gen_pairing_r52_layout.py: pinned original split-lane\n'
           ' * adapters, renamed s_ref_*. Test reference only; not production code.\n'
           ' * Requires fp2_2x2x2w (__m512i[4]) and VWORDS (4) from the includer. */']
    for name in Y_GLUE:
        item = reference[name]
        body = re.sub(r'\b' + name + r'\b', 's_ref_' + name, pinned(item))
        out.append('/* ' + item['source'] + ':' + str(item['line']) + ' SHA256 ' + item['sha256'] + ' */\n' + body)
    return '\n\n'.join(out) + '\n'


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--import-original', type=Path)
    ap.add_argument('--check', action='store_true')
    args = ap.parse_args()
    if args.import_original:
        import_original(args.import_original)
    outputs = {ROOT / 'src/generated/pairing_r52_layout_graphs.h': render(),
               ROOT / 'tests/pairing_r52_split_reference.h': render_split_reference()}
    for target, expected in outputs.items():
        if args.check:
            assert target.read_text() == expected, 'stale R48 coefficient graph port: ' + str(target)
        else:
            target.write_text(expected)


if __name__ == '__main__':
    main()
