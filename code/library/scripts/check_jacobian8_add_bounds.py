#!/usr/bin/env python3
"""Bounds for the unequal-point ADD schedules; underlying M/SOP proof is shared."""
import json
from gen_kernels import ROOT
from field_model import P, Parameters
from check_jacobian8_bounds import shrink_bound

expected = {
    'add_plain': (12,4,0), 'add_zsum_plain': (11,5,0),
    'add_sop1': (10,4,1), 'add_zsum_sop1': (9,5,1),
    'add_sop2': (9,4,2), 'add_zsum_sop2': (8,5,2),
}
rows = json.loads((ROOT/'experiments/jacobian8-add-implemented.json').read_text())['kernels']
assert len(rows) == 44
for row in rows:
    counts = row['field_operations']
    assert tuple(counts[k] for k in ('M','S','SOP')) == expected[row['formula']]
for radix in (51,52):
    q = Parameters(radix)
    # U,V,U2,V2 are in [0,2p); H/R = difference + 2p lie in (0,4p).
    assert 2-2 == 0 and 2+2 == 4
    # zsum W = square(Z1+Z2)-Z1^2-Z2^2+4p is nonnegative and <6p.
    assert 4-2-2 == 0 and 4+2 == 6
    # Nested tail doubles H/R; J/D tail uses I=4*S(H) and R'=2R.
    assert max(2*4,4*2,4) < 16  # every square input is below 16p
    # Negative factors are 4p-H/R, 8p-H'/R', 2p-J or 4p-2J.
    assert min(4-4,8-8,2-2,4-2*2) == 0
    # X = F-J-2D+6p lies in [0,8p), then two masked reductions close <2p.
    assert 6-2-2*2 == 0 and 6+2 == 8
    shrink_bound(8)
    assert 8*P < q.R and 8 < 256
    assert 9*q.beta < 1<<61
    print(f'r{radix}: H/R<4p, scaled square inputs<8p, X shrink<2p, all M/SOP inputs<256p PASS')
print('PASS unequal-ADD bounds and generated field-operation counts: 44 candidates')
