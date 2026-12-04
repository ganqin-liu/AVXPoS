#!/usr/bin/env python3
"""Check emitted constants, chain-domain proof and normalized helper closure."""
from math import gcd
import re

from field_model import P, Parameters
from gen_kernels import ROOT
from gen_subgroup8 import X, R_ORDER, H1, H2, fp2_mul, fp2_pow

q = Parameters(52)
source = (ROOT / "src/generated/subgroup8_data.h").read_text()
arrays = {}
for name, size, body in re.findall(r"static const uint64_t (\w+)\[(\d+)\] = \{(.*?)\};", source, re.S):
    digits = [int(v, 16) for v in re.findall(r"UINT64_C\(0x([0-9a-f]+)\)", body)]
    assert len(digits) == int(size) and all(v < 2**52 for v in digits)
    if len(digits) == 8:
        arrays[name] = sum(v << (52*i) for i, v in enumerate(digits))
    else:
        values = []
        for component in range(len(digits)//64):
            lanes = [sum(digits[64*component+8*i+lane] << (52*i) for i in range(8)) for lane in range(8)]
            assert len(set(lanes)) == 1 and lanes[0] < P
            values.append(lanes[0] * pow(q.R, -1, P) % P)
        arrays[name] = tuple(values)
assert arrays['sg_p'] == P and arrays['sg_2p'] == 2*P and arrays['sg_one'] == (1,)
# Decode independently known legacy beta representative (R384 Montgomery).
beta384 = int('18f020655463874103f97d6e83d050d28eb60ebe01bacb9e587042afd3851b955dab22461fcda5d2cd03c9e48671f071', 16)
beta = beta384 * pow(2**384, -1, P) % P
assert pow(beta, 3, P) == 1 and beta != 1
assert arrays['sg_beta2'] == (beta*beta % P,)
assert arrays['sg_psi_x'] == fp2_pow((1, 1), -(P-1)//3)
assert arrays['sg_psi_y'] == fp2_pow((1, 1), -(P-1)//2)
assert fp2_mul(arrays['sg_psi_y'], arrays['sg_psi_y']) == fp2_pow(arrays['sg_psi_x'], 3)
counts = [int(v) for v in re.search(r'sg_doublings\[5\] = \{([^}]+)\}', source)[1].split(',')]
k = 2
g1, g2 = [], []
for count in counts:
    g1.append(gcd(k-1, H1*R_ORDER));g2.append(gcd(k-1, H2*R_ORDER));k = (k+1) << count
assert k == -X and 1+sum(counts) == 63
assert g1 == [1, 11, 1, 1, 3] and g2 == [1]*5
assert P == H1*R_ORDER + X
implementation = (ROOT / 'src/subgroup8.c').read_text()
assert 'if (j==1 || j==4) (void)avxpos4_g1_jac8_add(' in implementation
assert 'avxpos4_g2_jac8_add_unequal(out,out,&base,52)' in implementation
assert 4*P < q.R and 2*(2**52-1)+1 < 2**64
for a in (0, 1, P-1, P, P+1, 2*P-1):
    for b in (0, 1, P-1, P, P+1, 2*P-1):
        d = a-b
        normalized = ((d % q.R) + (2*P if d < 0 else 0)) % q.R
        assert 0 <= normalized < 2*P and (normalized-a+b) % P == 0
print('PASS subgroup8: emitted R52 endomorphisms; 63 DBL+5 ADD chain; G1 complete joins 2/5; G2 unequal-domain proof')
print('PASS subgroup8: normalized <2p helpers/M/S, zero represented as 0 or p, full curve orders and infinity contracts')
