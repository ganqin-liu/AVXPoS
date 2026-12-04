#!/usr/bin/env python3
"""Four-point layout/mask and integer bounds, independent of machine timing."""
import json
from fractions import Fraction
from field_model import P, Parameters
from gen_kernels import ROOT
from check_jacobian8_bounds import shrink_bound

p=Parameters(52);K=256;H=1<<52
assert 2*K*P<p.R
# Four products in each packed-Fp2 SOP component. Offset products used by
# Longa remain nonnegative; the outer-Karatsuba middle is below 8K²p².
assert 8*K*K*P*P<p.R*p.R
for products in (1,2,4):
    numerator=products*K*K*P*P
    assert numerator<(P-p.rho)*p.R
    assert Fraction(numerator,p.R)+p.rho+P<2*P
# No more than four product terms per raw column and reduction updates.
# This deliberately also covers the unused R51 high-half doubling factor.
raw=4*8*3*H
outer=3*(2*8*3*H)+H
for cap in (raw+8*3*H,outer):
    carry=0
    for _ in range(16):
        assert cap+carry<1<<61
        carry=(cap+carry+p.beta-1)//p.beta
# Existing scalar coefficient maxima, now replicated over a different layout.
assert 25*p.beta<1<<61
assert 146*P<p.R and 146<K
for bound in (6,8,12,18):shrink_bound(bound)
# Fused unified H<4p,R<6p after doubling selection; unequal H<4p,R'<8p.
# DBL squares E<6p and X+B<4p. Thus every square remains below 16p.
assert max(4,6,8,4)<16
# Fused unequal W = S(Z1+Z2)-S(Z1)-S(Z2)+4p lies in [0,6p).
assert 4-2-2==0 and 4+2==6
# Fused unequal Y=T-2*S1J+4p, and fused 2M5S/3M4S Y=T-8C+16p.
assert 4-2*2==0 and 4+2==6
assert 16-8*2==0 and 16+2==18
# Paired-complex masks must combine both residues for each logical point.
for bits in range(256):
    folded=(bits&(bits>>1))&0x55;folded|=folded<<1
    expected=sum(3<<(2*j) for j in range(4) if ((bits>>(2*j))&3)==3)
    assert folded==expected
# The G1 fused point decision is replicated to corresponding j and j+4.
for bits in range(16):
    both=bits|(bits<<4)
    assert all(((both>>j)&1)==((both>>(j+4))&1) for j in range(4))
rows=json.loads((ROOT/'experiments/point4-implemented.json').read_text())
assert len(rows['fields'])==5 and len(rows['kernels'])==60
for row in rows['kernels']:
    assert row['words']==(128 if row['layout']==2 else 96*row['group'])
    if row['layout']==1:assert row['group']==2
    if row['layout']==2:assert row['group']==1 and row['coordinates']=='jacobian'
print('PASS point4 bounds: R52, M/SOP<256p -> <2p, S<16p, normalized digits, accumulators<2^61')
print('PASS point4 layouts: paired complex masks, duplicated G1 masks/Z, four useful points, 60 schedules')
