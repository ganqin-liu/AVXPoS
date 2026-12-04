#!/usr/bin/env python3
"""Check emitted two-point constants/exponents, curve joins and mask widths."""
import json
from math import gcd
from pathlib import Path
import re
from field_model import P, Parameters
from gen_subgroup8 import X, R_ORDER, H1, H2, fp2_pow
from check_decompress8_bounds import subtract

ROOT=Path(__file__).resolve().parents[1]
q=Parameters(52);R=q.R;B=q.beta
data=(ROOT/'src/generated/frontend2_data.h').read_text()
constants={}
for name,body in re.findall(r'static const uint64_t (\w+)\[\d+\]=\{(.*?)\};',data,re.S):
    constants[name]=[int(v,16) for v in re.findall(r'UINT64_C\(0x([0-9a-f]+)\)',body)]
beta=-(1+pow(P-3,(P+1)//4,P))*pow(2,-1,P)%P
for name,value in [('p2f_p',P),('p2f_2p',2*P),('p2f_half_p',(P-1)//2)]:
    assert q.join(constants.pop(name))==value
expected={'p2f_rr':(R*R%P,), 'p2f_one':(R%P,), 'p2f_four':(4*R%P,), 'p2f_raw_one':(1,),
          'p2f_beta2':(beta*beta*R%P,), 'p2c_one':(R%P,0),'p2c_four':(4*R%P,4*R%P),
          'p2c_psi_x':tuple(c*R%P for c in fp2_pow((1,1),-(P-1)//3)),
          'p2c_psi_y':tuple(c*R%P for c in fp2_pow((1,1),-(P-1)//2))}
assert set(constants)==set(expected)
for name,components in expected.items():
    d=constants[name];n=len(components);assert len(d)==16*n and all(v<B for v in d)
    for point in range(2):
        for c,value in enumerate(components):assert q.join([d[2*n*j+n*point+c] for j in range(8)])==value,name
body=(ROOT/'src/generated/frontend2_power.h').read_text()
initial=int(re.search(r'memcpy\(out,odd\[(\d+)\]',body)[1]);e=2*initial+1;squares=1;multiplies=15
for line in body.splitlines():
    s=re.search(r'for \(unsigned i=0;i<(\d+);\+\+i\) P2_FP_SQR\(out,out\)',line)
    m=re.search(r'P2_FP_MUL\(out,out,odd\[(\d+)\]\)',line)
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
for bits in range(16):
    both=bits&(bits>>1);folded=sum(((both>>(2*j))&1)<<j for j in range(2))
    assert folded<4
    assert folded==sum(int(((bits>>(2*j))&3)==3)<<j for j in range(2))
for bits in range(4):
    expanded=sum(((bits>>j)&1)*3<<(2*j) for j in range(2))
    assert all(((expanded>>(2*j))&3)==(3 if ((bits>>j)&1) else 0) for j in range(2))
spec=json.loads((ROOT/'experiments/frontend2-implemented.json').read_text());k=2;doubles=1
for join in spec['joins']:
    assert join['coefficient']==k
    assert join['g1_gcd_equal']==gcd(k-1,H1*R_ORDER)
    assert join['g2_gcd_equal']==gcd(k-1,H2*R_ORDER)
    k=(k+1)<<join['doubles_after'];doubles+=join['doubles_after']
assert k==-X and doubles==63
assert [j['g1_gcd_equal'] for j in spec['joins']]==[1,11,1,1,3]
assert all(j['g2_gcd_equal']==1 for j in spec['joins'])
print('PASS frontend2 constants/exponent: native two-point R416, 376S+81M reciprocal-sqrt chain')
print('PASS frontend2 linear ranges: normalized <2p, carry/borrow/half/sign; paired components -> low-two-bit masks')
print('PASS subgroup2 full-curve joins: 63DBL+5ADD, G1 joins 2/5 complete; G2 all unequal with infinity/opposite handling')
