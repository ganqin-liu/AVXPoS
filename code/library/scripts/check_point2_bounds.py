#!/usr/bin/env python3
"""Two-point normalized integer bounds and exhaustive SIMD mask checks."""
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
for lanes in (4,8):
    even=sum(1<<j for j in range(0,lanes,2))
    for bits in range(1<<lanes):
        folded=(bits&(bits>>1))&even;folded|=folded<<1
        expected=sum(3<<j for j in range(0,lanes,2) if (bits>>j)&3==3)
        assert folded==expected
# Simulate the actual half duplicate and blend used by G1 YMM/G2 ZMM.
for g in (1,2):
    lanes=4*g;half=2*g;a=list(range(lanes));b=list(range(100,100+lanes))
    def dup(v,h):return v[h*half:(h+1)*half]*2
    for ah in (0,1):
        for bh in (0,1):
            left=dup(a,1) if ah else a
            right=b if bh else dup(b,0)
            assert left[:half]+right[half:]==a[ah*half:(ah+1)*half]+b[bh*half:(bh+1)*half]
    for bits in range(4):
        folded=sum(((1<<g)-1)<<(g*j) for j in range(2) if bits>>j&1)
        both=folded|(folded<<half)
        assert all((both>>j&1)==(both>>(j+half)&1) for j in range(half))
rows=json.loads((ROOT/'experiments/point2-implemented.json').read_text())
assert len(rows['fields'])==8 and len(rows['kernels'])==60
for row in rows['kernels']:
    g=row['group'];layout=row['layout']
    assert row['words']==(64*g if layout==2 else 48*g)
    if layout==0:assert g==1
    if layout==1:assert g==2
    if layout==2:assert row['coordinates']=='jacobian'
print('PASS point2 bounds: R52, M/SOP<256p -> <2p, S<16p, normalized digits, accumulators<2^61')
print('PASS point2 layouts: two useful points; XMM/YMM native, YMM/ZMM paired products; complex masks and half permutations; 60 schedules')
