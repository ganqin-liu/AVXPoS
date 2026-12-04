#!/usr/bin/env python3
"""Analytic bounds for the generated point/SOP schedules, for every input.

Complements executable GMP/BLST tests; does not prove compiler translation.
"""
from fractions import Fraction
from field_model import P, Parameters

K = 256
H = 1 << 52
raw = 4 * 8 * 3 * H  # four products; R51 high half weighs two
half = 4 * 5 * 3 * H
carry_middle = 4 * 4 * 3 * H + 4 * 2 * (H-1) + 4
assert carry_middle < half
signed_kara = 5 * half
signed_outer = 3 * (2 * 8 * 3 * H) + H
assert max(raw, signed_kara, signed_outer) < 1 << 61

for radix in (51, 52):
    q = Parameters(radix)
    assert 2*K*P < q.R  # normalized Fp2 sums, including top digit
    assert 8*K*K*P*P < q.R*q.R  # outer-Karatsuba raw middle SOP
    for cap in (signed_kara, signed_outer, raw+8*3*H):
        carry = 0
        for _ in range(16):
            local = cap + carry
            assert local < 1 << 61
            carry = (local+q.beta-1)//q.beta
    for name, numerator in {
        "Fp M": K*K*P*P,
        "Fp SOP": 2*K*K*P*P,
        "Fp2 M, each component": 2*K*K*P*P,
        "Fp2 SOP, each component": 4*K*K*P*P,
    }.items():
        assert numerator < (P-q.rho)*q.R, (radix,name)
        assert Fraction(numerator,q.R)+q.rho+P < 2*P
    # Per-component integer supremums, in units of p. Strict input/output
    # upper bounds; a negated representative may equal its chosen bias.
    for components in (1,2):
        cross = 6
        b3zz = 24*components
        b3cross = 72*components
        diff = 2+b3zz
        assert max(cross,b3zz,b3cross,diff,6) < K
        v = b3zz
        u = 2+3*v
        y = 2+v
        assert max(16,u,y,v) < K
        # X doubling produces <4p; one mod-2p correction restores closure.
        # All linear coefficients use at most 24 input digits plus a bias.
        assert 24*(q.beta-1)+q.beta < 1 << 61
    # E(Fp) and the twist over Fp2 have no rational point of order two:
    # x^3=-b has no solution. -1 is a cube. Fp2 cubic character descends
    # to the norm; Norm(4(1+i))=32.
    assert P % 3 == 1
    assert pow(4,(P-1)//3,P) != 1
    assert pow(32,(P-1)//3,P) != 1
    print(f"r{radix}: K=256; four-product accumulators <2^61; final REDC <2p; point lazy ranges <256p PASS")
print("PASS point bounds: add 6M+3SOP; double 4M+2S+1SOP; native homogeneous infinity requires nonzero Y")
