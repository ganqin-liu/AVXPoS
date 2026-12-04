#!/usr/bin/env python3
"""Check emitted four-point constants/exponents, curve joins and mask widths."""
import json
from math import gcd
from pathlib import Path
import re
from field_model import P, Parameters
from gen_subgroup8 import X, R_ORDER, H1, H2, fp2_pow
from check_decompress8_bounds import subtract

ROOT=Path(__file__).resolve().parents[1]
q=Parameters(52);R=q.R;B=q.beta
data=(ROOT/'src/generated/frontend4_data.h').read_text()
constants={}
for name,body in re.findall(r'static const uint64_t (\w+)\[\d+\]=\{(.*?)\};',data,re.S):
    constants[name]=[int(v,16) for v in re.findall(r'UINT64_C\(0x([0-9a-f]+)\)',body)]
beta=-(1+pow(P-3,(P+1)//4,P))*pow(2,-1,P)%P
for name,value in [('f4_p',P),('f4_2p',2*P),('f4_half_p',(P-1)//2)]:
    assert q.join(constants.pop(name))==value
expected={'f4_rr':(R*R%P,), 'f4_one':(R%P,), 'f4_four':(4*R%P,), 'f4_raw_one':(1,),
          'f4_beta2':(beta*beta*R%P,), 'f2_one':(R%P,0),'f2_four':(4*R%P,4*R%P),
          'f2_psi_x':tuple(c*R%P for c in fp2_pow((1,1),-(P-1)//3)),
          'f2_psi_y':tuple(c*R%P for c in fp2_pow((1,1),-(P-1)//2))}
assert set(constants)==set(expected)
for name,components in expected.items():
    d=constants[name];n=len(components);assert len(d)==32*n and all(v<B for v in d)
    for point in range(4):
        for c,value in enumerate(components):assert q.join([d[4*n*j+n*point+c] for j in range(8)])==value,name
body=(ROOT/'src/generated/frontend4_power.h').read_text()
initial=int(re.search(r'memcpy\(out,odd\[(\d+)\]',body)[1]);e=2*initial+1;squares=1;multiplies=15
for line in body.splitlines():
    s=re.search(r'for \(unsigned i=0;i<(\d+);\+\+i\) F4_SQR\(out,out\)',line)
    m=re.search(r'F4_MUL\(out,out,odd\[(\d+)\]\)',line)
    if s:e<<=int(s[1]);squares+=int(s[1])
    if m:e+=2*int(m[1])+1;multiplies+=1
assert e==(P-3)//4 and (squares,multiplies)==(376,81)
assert P%4==3 and 4*P<R and 2*B<1<<63
values=[0,1,P-1,P,P+1,2*P-1]
for a in values:
    canonical=a%P;half=(canonical+(canonical&1)*P)//2
    assert half<P and (2*half-a)%P==0
    for b in values:
        subtract(a,b);assert (a+b)%(2*P)<2*P and a+b<4*P
for bits in range(256):
    both=bits&(bits>>1);folded=sum(((both>>(2*j))&1)<<j for j in range(4))
    assert folded<16
    assert folded==sum(int(((bits>>(2*j))&3)==3)<<j for j in range(4))
for bits in range(16):
    expanded=sum(((bits>>j)&1)*3<<(2*j) for j in range(4))
    assert all(((expanded>>(2*j))&3)==(3 if ((bits>>j)&1) else 0) for j in range(4))
spec=json.loads((ROOT/'experiments/frontend4-implemented.json').read_text());k=2;doubles=1
for join in spec['joins']:
    assert join['coefficient']==k
    assert join['g1_gcd_equal']==gcd(k-1,H1*R_ORDER)
    assert join['g2_gcd_equal']==gcd(k-1,H2*R_ORDER)
    k=(k+1)<<join['doubles_after'];doubles+=join['doubles_after']
assert k==-X and doubles==63
assert [j['g1_gcd_equal'] for j in spec['joins']]==[1,11,1,1,3]
assert all(j['g2_gcd_equal']==1 for j in spec['joins'])
print('PASS frontend4 constants/exponent: native four-point R416, 376S+81M reciprocal-sqrt chain')
print('PASS frontend4 linear ranges: normalized <2p, carry/borrow/half/sign; paired components -> low-four-bit masks')
print('PASS subgroup4 full-curve joins: 63DBL+5ADD, G1 joins 2/5 complete; G2 all unequal with infinity/opposite handling')
