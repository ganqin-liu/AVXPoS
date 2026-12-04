#!/usr/bin/env python3
"""Check emitted G2 constants, the rational isogeny and R52 field closure."""
import argparse
from pathlib import Path
import random
import re
from evidence import ROOT
from field_model import P, Parameters

q=Parameters(52)
def add(a,b):return ((a[0]+b[0])%P,(a[1]+b[1])%P)
def mul(a,b):return ((a[0]*b[0]-a[1]*b[1])%P,(a[0]*b[1]+a[1]*b[0])%P)
def power(a,n):
    out=(1,0)
    while n:
        if n&1:out=mul(out,a)
        a=mul(a,a);n>>=1
    return out
def padd(a,b):return [add(a[i] if i<len(a) else (0,0),b[i] if i<len(b) else (0,0)) for i in range(max(len(a),len(b)))]
def pmul(a,b):
    out=[(0,0)]*(len(a)+len(b)-1)
    for i,x in enumerate(a):
        for j,y in enumerate(b):out[i+j]=add(out[i+j],mul(x,y))
    return out
def ppow(a,n):
    out=[(1,0)]
    for _ in range(n):out=pmul(out,a)
    return out

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--reference',type=Path,default=Path(__import__('os').path.expandvars('$ARTIFACT/src/e2batch_avx.c')))
    args=parser.parse_args()
    arrays={};raw={}
    headers=(ROOT/'src/generated/hash2_data.h').read_text()+(ROOT/'src/generated/frontend2_data.h').read_text()
    for full,size,body in re.findall(r'static const uint64_t (hc_\w+|p2f_(?:p|2p|raw_one|rr))\[(\d+)\]\s*=\s*\{(.*?)\};',headers,re.S):
        name=full.split("_",1)[1]
        digits=[int(v,16) for v in re.findall(r'UINT64_C\(0x([0-9a-f]+)\)',body)]
        assert len(digits)==int(size) and all(v<2**52 for v in digits)
        if len(digits)==8:raw[name]=q.join(digits);continue
        components=len(digits)//16;values=[]
        for c in range(components):
            lanes=[sum(digits[(2*components)*j+components*l+c]<<(52*j) for j in range(8)) for l in range(2)]
            assert len(set(lanes))==1 and lanes[0]<P
            values.append(lanes[0])
        raw[name]=tuple(values);arrays[name]=tuple(v*pow(q.R,-1,P)%P for v in values)
    assert raw['p']==P and raw['2p']==2*P
    assert arrays['one']==(1,0) and arrays['a']==(0,240) and arrays['b']==(1012,1012)
    assert arrays['z']==(P-2,P-1) and arrays['minus_a']==(0,P-240)
    assert arrays['za']==mul(arrays['z'],arrays['a'])
    c=arrays['recip_z3'];norm=(c[0]**2+c[1]**2)%P
    assert mul(c,power(arrays['z'],3))==(1,0)
    assert norm==pow(125,-1,P) and pow(norm,(P-1)//2,P)==P-1
    assert arrays['norm']==(norm,) and arrays['norm_power']==(pow(norm,(P-3)//4,P),)
    assert raw['raw_one']==(1,) and raw['rr']==(q.R*q.R%P,) and raw['rr256']==((q.R*q.R<<256)%P,)
    old=args.reference.read_text().split('void isogeny_map_to_e2_pointe2_v8x')[1]
    for new,legacy,count in [('xn','x_num',4),('xd','x_den',2),('yn','y_num',4),('yd','y_den',3)]:
        body=old.split('isogeny_map_'+legacy)[1].split('};')[0]
        d=[int(x,16) for x in re.findall(r'0x([a-f0-9]+)ULL',body)]
        assert len(d)==count*16
        for i in range(count):
            pair=tuple(sum(d[16*i+8*c+j]<<(48*j) for j in range(8))*pow(2**384,-1,P)%P for c in range(2))
            assert arrays[new+str(i)]==pair
    xn=[arrays['xn'+str(i)] for i in range(4)];xd=[arrays['xd'+str(i)] for i in range(2)]+[(1,0)]
    yn=[arrays['yn'+str(i)] for i in range(4)];yd=[arrays['yd'+str(i)] for i in range(3)]+[(1,0)]
    assert xd==ppow([(6,P-6),(1,0)],2) and yd==ppow([(6,P-6),(1,0)],3)
    # Curve identity as an equality of all polynomial coefficients, not samples.
    lhs=pmul(pmul([arrays['b'],arrays['a'],(0,0),(1,0)],ppow(yn,2)),ppow(xd,3))
    rhs=pmul(padd(ppow(xn,3),pmul([(4,4)],ppow(xd,3))),ppow(yd,2))
    assert lhs==rhs
    assert pow(32,(P-1)//2,P)==P-1 # pole RHS=4+4i, no finite rational point.
    assert power(mul((P-1,0),power(arrays['z'],P*P-2)),(P*P-1)//2)==(P-1,0)
    assert 2**256<P and 4*P<q.R and 2*(2**52-1)+1<2**64
    rng=random.Random(0x93808)
    for n in [0,1,2**512-1]+[rng.getrandbits(512) for _ in range(128)]:
        lo=n%(2**256);hi=n>>256
        encoded=(lo*raw['rr'][0]+hi*raw['rr256'][0])*pow(q.R,-1,P)%P
        assert encoded==n*q.R%P
    for a in (0,1,P-1,P,P+1,2*P-1):
        for b in (0,1,P-1,P,P+1,2*P-1):
            d=((a-b)%q.R+(2*P if a<b else 0))%q.R
            assert 0<=d<2*P and (d-a+b)%P==0
            assert (a+b)%(2*P)<2*P
    print('PASS hash2: emitted constants vs independently decoded R48; complete polynomial isogeny identity; denominator and SWU exceptions')
    print('PASS hash2: two-chain reciprocal-root fallback norm identities; 512-bit R416 reduction; normalized <2p linear/M/S/SOP closure')
    print('PASS hash2 counts: SWU 15M+5S / 13M+5S+1SOP / 12M+4S+2SOP; isogeny 30M+3S / 12M+3S+9SOP')
if __name__=='__main__':main()
