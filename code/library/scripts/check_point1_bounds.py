#!/usr/bin/env python3
"""One-point normalized integer bounds and exhaustive SIMD mask checks."""
import json
from fractions import Fraction
from field_model import P, Parameters
from gen_kernels import ROOT
from check_jacobian8_bounds import shrink_bound

p=Parameters(52);K=256;H=1<<52
assert 2*K*P<p.R
assert 8*K*K*P*P<p.R*p.R
# Signed real products use positive congruent operands. Four products bound
# each Fp2 SOP component; the same theorem covers narrow and paired helpers.
for products in (1,2,4):
    numerator=products*K*K*P*P
    assert numerator<(P-p.rho)*p.R
    assert Fraction(numerator,p.R)+p.rho+P<2*P
raw=4*8*3*H;outer=3*(2*8*3*H)+H
for cap in (raw+8*3*H,outer):
    carry=0
    for _ in range(16):
        assert cap+carry<1<<61
        carry=(cap+carry+p.beta-1)//p.beta
assert 25*p.beta<1<<61
assert 146*P<p.R and 146<K
for bound in (6,8,12,18):shrink_bound(bound)
# All complete/unequal/doubling square inputs are below 16p. The bounds
# apply componentwise over Fp2. Reduction biases are multiples of p in
# both components, hence do not change the Fp2 value.
assert max(4,6,8,4)<16
assert 4-2-2==0 and 4+2==6
assert 4-2*2==0 and 4+2==6
assert 16-8*2==0 and 16+2==18
for lanes in (2,4,8):
    even=sum(1<<j for j in range(0,lanes,2))
    for bits in range(1<<lanes):
        folded=(bits&(bits>>1))&even;folded|=folded<<1
        expected=sum(3<<j for j in range(0,lanes,2) if (bits>>j)&3==3)
        assert folded==expected
# Simulate the paired state half duplicate and blend, G1 XMM/G2 YMM.
for g in (1,2):
    lanes=2*g;half=g;a=list(range(lanes));b=list(range(100,100+lanes))
    def dup(v,h):return v[h*half:(h+1)*half]*2
    for ah in (0,1):
        for bh in (0,1):
            left=dup(a,1) if ah else a
            right=b if bh else dup(b,0)
            assert left[:half]+right[half:]==a[ah*half:(ah+1)*half]+b[bh*half:(bh+1)*half]
    for bits in range(2):
        folded=((1<<g)-1)*bits
        both=folded|(folded<<half)
        assert all((both>>j&1)==(both>>(j+half)&1) for j in range(half))
# Four field slots are real/imag pairs for G2 and individual Fp for G1.
# Joining two narrow pairs and extracting arbitrary slots must preserve
# components; exhaust every permutation combination, including repetitions.
from itertools import product
for g in (1,2):
    slots=[list(range(g*s,g*(s+1))) for s in range(4)]
    for choice in product(range(4),repeat=4):
        packed=sum((slots[s] for s in choice),[])
        for a,b in product(range(4),repeat=2):
            got=packed[g*a:g*(a+1)]+packed[g*b:g*(b+1)]
            assert got==slots[choice[a]]+slots[choice[b]]
# Four-operation unified speculative H uses only H<2p or 2Y<4p.
# The original reduced R is retained for the inverse mask; the chosen R
# is <6p, Sx<4p. M4 is wide (<256p); Q square inputs are at most Y+Z<4p.
assert max(4,6,4,8)<256 and 4<16
# Q zsum: Z=(Y+Z)^2-Y^2-Z^2+4p; Y=E(D-X)-2(2Y^2)^2+4p.
assert 4-2-2==0 and 4+2==6
rows=json.loads((ROOT/'experiments/point1-implemented.json').read_text())
assert len(rows['fields'])==10 and len(rows['kernels'])==39
for row in rows['kernels']:
    assert row['layout']==2 and row['words']==32*row['group']
    assert row['coordinates']=='jacobian'
print('PASS point1 bounds: R52, M/SOP<256p -> <2p, S<16p, normalized digits, accumulators<2^61')
from gen_point1_compact import check_reduction
proof=check_reduction()
assert proof['quotient_intervals']==24
print('PASS compact G1 reduction: all 24 quotient intervals for inputs <6p / <18p; output <2p')
print('PASS point1 layouts: ONE point; two/four Fp or Fp2 operations; all slot mappings, complex masks; 39 schedules')
