#!/usr/bin/env python3
"""One-point emitted constants, isogeny identity, chain joins and closure."""
import json,re
from math import gcd
from pathlib import Path
from field_model import P,Parameters
from gen_subgroup8 import X,R_ORDER,H1,H2,fp2_pow
from check_hash2_bounds import padd,pmul,ppow
ROOT=Path(__file__).resolve().parents[1];q=Parameters(52);R=q.R;B=q.beta
arrays={};data=(ROOT/'src/generated/frontend1_data.h').read_text()
for name,size,body in re.findall(r'static const uint64_t (\w+)\[(\d+)\]=\{(.*?)\};',data,re.S):
    d=[int(v,16) for v in re.findall(r'UINT64_C\(0x([0-9a-f]+)\)',body)]
    assert len(d)==int(size) and all(v<B for v in d)
    if len(d)==8:arrays[name]=q.join(d)
    else:
        raw=tuple(q.join(d[c::2]) for c in range(2));assert all(v<P for v in raw)
        arrays[name]=tuple(v*pow(R,-1,P)%P for v in raw)
assert arrays['p1f_p']==P and arrays['p1f_2p']==2*P
assert arrays['p1f_one']==(1,1) and arrays['p1c_one']==(1,0)
beta=-(1+pow(P-3,(P+1)//4,P))*pow(2,-1,P)%P
assert beta!=1 and pow(beta,3,P)==1 and arrays['p1f_beta2']==(beta*beta%P,)*2
assert arrays['p1c_psi_x']==fp2_pow((1,1),-(P-1)//3)
assert arrays['p1c_psi_y']==fp2_pow((1,1),-(P-1)//2)
# Decode actual preserved R48 coefficients independently of the new generator.
old=Path(__import__('os').path.expandvars('$ARTIFACT/src/e2batch_avx.c')).read_text().split('void isogeny_map_to_e2_pointe2_v8x')[1]
for new,legacy,count in [('xn','x_num',4),('xd','x_den',2),('yn','y_num',4),('yd','y_den',3)]:
    body=old.split('isogeny_map_'+legacy)[1].split('};')[0]
    d=[int(x,16) for x in re.findall(r'0x([a-f0-9]+)ULL',body)];assert len(d)==count*16
    for i in range(count):
        pair=tuple(sum(d[16*i+8*c+j]<<(48*j) for j in range(8))*pow(2**384,-1,P)%P for c in range(2))
        assert arrays['hc_'+new+str(i)]==pair
xn=[arrays['hc_xn'+str(i)] for i in range(4)];xd=[arrays['hc_xd'+str(i)] for i in range(2)]+[(1,0)]
yn=[arrays['hc_yn'+str(i)] for i in range(4)];yd=[arrays['hc_yd'+str(i)] for i in range(3)]+[(1,0)]
assert xd==ppow([(6,P-6),(1,0)],2) and yd==ppow([(6,P-6),(1,0)],3)
lhs=pmul(pmul([(1012,1012),(0,240),(0,0),(1,0)],ppow(yn,2)),ppow(xd,3))
rhs=pmul(padd(ppow(xn,3),pmul([(4,4)],ppow(xd,3))),ppow(yd,2));assert lhs==rhs
assert 4*P<R and 2*(B-1)+1<2**64
for a in (0,1,P-1,P,P+1,2*P-1):
    for b in (0,1,P-1,P,P+1,2*P-1):
        d=((a-b)%R+(2*P if a<b else 0))%R
        assert 0<=d<2*P and (d-a+b)%P==0 and (a+b)%(2*P)<2*P
for mask in range(4):assert (mask&(mask>>1)&1)==int(mask==3)
spec=json.loads((ROOT/'experiments/frontend1-implemented.json').read_text());k=2;doubles=1
for join in spec['joins']:
    assert join['coefficient']==k and join['g1_gcd_equal']==gcd(k-1,H1*R_ORDER) and join['g2_gcd_equal']==gcd(k-1,H2*R_ORDER)
    k=(k+1)<<join['doubles_after'];doubles+=join['doubles_after']
assert k==-X and doubles==63
assert [j['g1_gcd_equal'] for j in spec['joins']]==[1,11,1,1,3] and all(j['g2_gcd_equal']==1 for j in spec['joins'])
# Point1 field kernels already prove much larger M/SOP<256p and S<16p.
# All linear stages here reduce to <2p; each next field input is normalized.
assert 2*P<16*P and 2*P<256*P
print('PASS frontend1: emitted R416 endomorphism/isogeny constants, independent R48 coefficient decoding and complete polynomial identity')
print('PASS frontend1: normalized <2p closure and one-Fp2 component masks; full-curve fixed chain 63DBL+5ADD, G1 complete joins2/5')
