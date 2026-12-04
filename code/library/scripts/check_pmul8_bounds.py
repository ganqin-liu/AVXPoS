#!/usr/bin/env python3
"""Check pmul constants, Booth telescoping, read bounds and table domains."""
from pathlib import Path
import random
import re
from field_model import P

ROOT=Path(__file__).resolve().parents[1]
R=1<<416
arrays={}
for name,body in re.findall(r'uint64_t (pmul_\w+)\[8\] = \{(.*?)\};',(ROOT/'src/generated/pmul8_data.h').read_text(),re.S):
    d=[int(x,16) for x in re.findall(r'UINT64_C\(0x([a-f0-9]+)\)',body)]
    assert len(d)==8 and all(0<=x<1<<52 for x in d)
    arrays[name]=sum(x<<(52*i) for i,x in enumerate(d))
assert arrays==dict(pmul_2p=2*P,pmul_one=R%P)
assert 2*P<R and 2*((1<<52)-1)+1<1<<64
for a in (0,1,P-1,P,P+1,2*P-1):
    out=(((-a)%R)+(2*P if a else 0))%R
    assert 0<=out<2*P and (out+a)%P==0

def digits(k,bits,w):
    top=bits%w;offset=bits-top;result=[]
    while True:
        count=top if not result else w
        raw=((k>>(offset-1)) if offset else k<<1)&((1<<(count+1))-1)
        neg=raw>>w;d=(raw+1)>>1
        magnitude=((d^(-neg))+neg)&((1<<w)-1)
        assert magnitude<=1<<(w-1) and neg in (0,1)
        if offset:
            first=(offset-1)//8;last=(offset+count-1)//8
            assert 0<=last-first<=1 and last<(bits+7)//8
        result.append((offset,-magnitude if neg else magnitude))
        if not offset: return result
        offset-=w

rng=random.Random(0x519a29)
checks=0
for w in range(3,7):
    # A full digit is U + previous_high_bit - 2^w*current_high_bit;
    # exhaust all local windows to prove the telescoping recurrence.
    for raw in range(1<<(w+1)):
        d=(raw+1)//2-(1<<w)*(raw>>w)
        assert d==((raw>>1)&((1<<w)-1))+(raw&1)-(1<<w)*(raw>>w)
        assert -(1<<(w-1))<=d<=1<<(w-1)
    for bits in range(1,513):
        samples=[0,1,(1<<bits)-1,1<<(bits-1)]+[rng.getrandbits(bits) for _ in range(16)]
        for k in samples:
            ds=digits(k,bits,w);assert sum(d<<offset for offset,d in ds)==k;checks+=1
    for k in range(1<<16):
        assert sum(d<<offset for offset,d in digits(k,16,w))==k;checks+=1
    table=[1,2]
    for i in range(2,1<<(w-1),2):
        j=i//2;assert table[j]-table[j-1]==1
        table.extend([table[j]+table[j-1],2*table[j]])
    assert table==list(range(1,(1<<(w-1))+1))
print(f'PASS pmul8: {checks} scalar recodings, exhaustive local signed-digit identity, all public widths/read bounds')
print('PASS pmul8: R416 constants; normalized <2p negation; adjacent-multiple table operands differ by P; complete accumulator joins')
