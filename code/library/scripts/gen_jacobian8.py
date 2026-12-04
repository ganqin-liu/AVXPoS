#!/usr/bin/env python3
"""Eight-way a=0 Jacobian add/double using the measured M/S/SOP families.

Complete unified addition follows BLST ec_ops.h's shared add/double tail;
the nested SOP Y identity is H^2*(R*U-H*S)-R*X. Dedicated doubles include
EFD dbl-2009-l, direct 3M4S, Y-only SOP, and two-SOP output construction.
All exceptional lanes are masked, including redundant 0/p zero encodings.
"""
import argparse
import json
from field_model import P
from gen_kernels import ROOT, write
from gen_point8 import PointEmitter

# Prior complete-point measurements identify these leading SOP schedules.
# Retain close OS/Comba alternatives; do not re-enumerate all losing schedules.
SOP_CHOICES={
    (51,1): ["product_kc_separate","product_comba_separate"],
    (52,1): ["product_comba_separate","product_os_interleaved","product_os_separate"],
    (51,2): ["outer_karatsuba_comba_separate","outer_karatsuba_kc_separate"],
    (52,2): ["outer_karatsuba_comba_separate","outer_karatsuba_os_separate"],
}


class JacobianEmitter(PointEmitter):
    def many(self,out,terms,bias=0):
        for c in range(self.components):
            loaded=[]
            for ptr,scale in terms:
                x=self.temp("operand");self.load(x,ptr,c*self.stride);loaded.append((x,scale))
            z=self.temp("linear");self.arr(z,8)
            for j,d in enumerate(self.p.digits(bias*P)):
                rhs=self.constant(d)
                for x,scale in loaded:rhs=f"ADD({rhs},{self.scaled(f'{x}[{j}]',scale)})"
                self.emit(f"    {z}[{j}]={rhs};")
            self.normalize(z,8,signed=any(scale<0 for _,scale in terms))
            for j in range(8):self.emit(f"    STORE({out}+{self.stride*c+self.lanes*j},{z}[{j}]);")

    def shrink(self,out,bound):
        """Reduce a normalized nonnegative integer <bound*p into [0,2p).

        Subtract descending powers of two times p, retaining the original
        normalized digits if a subtraction is negative. One carry chain per
        trial, no secret branch, no IFMA or quotient approximation.
        """
        threshold=2
        while 2*threshold<bound:threshold*=2
        while threshold>=2 and threshold<bound:
            for c in range(self.components):
                a,t=self.temp("orig"),self.temp("trial")
                self.load(a,out,self.stride*c);self.arr(t,8)
                for j,d in enumerate(self.p.digits(threshold*P)):
                    self.emit(f"    {t}[{j}]=SUB({a}[{j}],{self.constant(d)});")
                self.normalize(t,8,signed=True)
                mask=self.temp("take")
                self.emit(f"    __mmask8 {mask}={self.intrinsic_prefix}_cmpge_epi64_mask({t}[7],ZERO);")
                for j in range(8):self.emit(f"    STORE({out}+{self.stride*c+self.lanes*j},{self.intrinsic_prefix}_mask_blend_epi64({mask},{a}[{j}],{t}[{j}]));")
            threshold//=2

    def mod_many(self,out,terms,bias,bound):
        self.many(out,terms,bias);self.shrink(out,bound)

    def zero_mask(self,name,ptr):
        self.emit(f"    __mmask8 {name}=0x{(1<<self.lanes)-1:02x};")
        for c in range(self.components):
            x=self.temp("zero_operand");self.load(x,ptr,self.stride*c)
            a,b=self.temp("zero"),self.temp("pzero")
            self.emit(f"    __mmask8 {a}=0x{(1<<self.lanes)-1:02x},{b}=0x{(1<<self.lanes)-1:02x};")
            for j,d in enumerate(self.p.digits(P)):
                self.emit(f"    {a}&={self.intrinsic_prefix}_cmpeq_epi64_mask({x}[{j}],ZERO);")
                self.emit(f"    {b}&={self.intrinsic_prefix}_cmpeq_epi64_mask({x}[{j}],{self.constant(d)});")
            self.emit(f"    {name}&=({a}|{b});")

    def select(self,out,yes,no,mask):
        for c in range(self.components):
            y,n=self.temp("yes"),self.temp("no")
            self.load(y,yes,c*self.stride);self.load(n,no,c*self.stride)
            for j in range(8):
                self.emit(f"    STORE({out}+{c*self.stride+j*self.lanes},{self.intrinsic_prefix}_mask_blend_epi64({mask},{n}[{j}],{y}[{j}]));")

    def point(self,row,field,sop):
        self.serial=0;self.components=self.point_components(row["group"])
        n=self.stride*self.components
        mul,sqr=field["mul"],field["sqr"]
        self.emit(f"void {row['symbol']}(uint64_t *out,const uint64_t *a,const uint64_t *b)\n{{")
        names="xx yy zz u v h r sx t0 t1 t2 dh dr dsx".split()
        self.emit("    _Alignas(64) uint64_t "+",".join(f"{x}[{n}]" for x in names)+";")
        # A few schedules intentionally need fewer scratch arrays.
        self.emit("    "+" ".join(f"(void){x};" for x in names))
        def m(o,x,y):self.emit(f"    {mul}({o},{x},{y});")
        def s(o,x):self.emit(f"    {sqr}({o},{x},{x});")
        def p(o,a,b,c,d):self.emit(f"    {sop['symbol']}({o},{a},{b},{c},{d});")
        formula=row["formula"]
        if row["operation"]=="add":
            self.zero_mask("ainf",f"(a+{2*n})");self.zero_mask("binf",f"(b+{2*n})")
            s("t0",f"(a+{2*n})");s("t1",f"(b+{2*n})")
            m("u","a","t1");m("h","b","t0")
            m("v",f"(a+{n})",f"(b+{2*n})");m("v","v","t1")
            m("r",f"(b+{n})",f"(a+{2*n})");m("r","r","t0")
            zsum=formula=="unified_zsum_sop2"
            if zsum:
                self.linear("zz",f"(a+{2*n})",f"(b+{2*n})")
                s("zz","zz")
                self.many("zz",[("zz",1),("t0",-1),("t1",-1)],bias=4)
            else:m("zz",f"(a+{2*n})",f"(b+{2*n})")
            self.linear("sx","u","h")
            self.correct("h","h","u",subtract=True)
            self.correct("r","r","v",subtract=True)
            self.zero_mask("heq","h");self.zero_mask("req","r")
            self.emit("    __mmask8 doubling=heq&req;")
            s("dr","a");self.linear("dr","dr",ac=3)
            self.linear("dh",f"(a+{n})",ac=2);self.linear("dsx","a",ac=2)
            self.select("u","a","u","doubling");self.select("v",f"(a+{n})","v","doubling")
            if zsum:
                self.linear("t0",f"(a+{2*n})",ac=2)
                self.select("zz","t0","zz","doubling")
            else:self.select("zz",f"(a+{2*n})","zz","doubling")
            self.select("h","dh","h","doubling");self.select("r","dr","r","doubling")
            self.select("sx","dsx","sx","doubling")
            m("zz","zz","h")
            if zsum:
                self.linear("h","h",ac=2);self.linear("r","r",ac=2)
            s("t0","h");s("xx","r")
            m("t1","t0","sx");self.correct("xx","xx","t1",subtract=True)
            if formula in ("unified_sop2","unified_zsum_sop2"):
                self.linear("t1","h",ac=-1,bias=8 if zsum else 4)
                p("t2","r","u","t1","v")
                self.linear("t1","r",ac=-1,bias=12 if zsum else 6)
                p("yy","t0","t2","t1","xx")
            else:
                m("t1","t0","h");m("t2","t0","u")
                self.linear("t2","t2","xx",bc=-1,bias=2)
                if formula=="unified_sop1":
                    self.linear("t1","t1",ac=-1,bias=2)
                    p("yy","r","t2","t1","v")
                else:
                    m("t2","r","t2");m("t1","t1","v")
                    self.correct("yy","t2","t1",subtract=True)
            # Both original points remain untouched until all selections finish.
            for coord,tmp in enumerate(("xx","yy","zz")):
                self.select(tmp,f"(a+{coord*n})",tmp,"binf")
                self.select(tmp,f"(b+{coord*n})",tmp,"ainf")
        else:
            self.emit("    (void)b;")
            s("t0","a");s("t1",f"(a+{n})")  # A, B
            self.linear("r","t0",ac=3)  # E <6p
            self.linear("t2",f"(a+{n})",ac=2)
            m("zz","t2",f"(a+{2*n})")
            if formula=="double_sop2":
                self.linear("t2","a",ac=-8,bias=16)
                p("xx","r","r","t2","t1")
                m("u","r","a")
                self.many("u",[("u",4),("t1",-8)],bias=16)
                self.linear("t2","r",ac=-1,bias=6)
                p("yy","u","t1","t2","xx")
            else:
                if formula=="double_2m5s":
                    s("v","t1")  # C
                    self.linear("t2","a","t1");s("u","t2")
                    self.mod_many("u",[("u",2),("t0",-2),("v",-2)],bias=8,bound=12)
                else:
                    self.linear("t2","a",ac=4);m("u","t2","t1")
                    if formula=="double_3m4s":s("v","t1")
                s("xx","r")
                self.mod_many("xx",[("xx",1),("u",-2)],bias=4,bound=6)
                self.linear("t2","u","xx",bc=-1,bias=2)
                if formula=="double_sop1":
                    self.linear("t0","t1",ac=-8,bias=16)
                    p("yy","r","t2","t0","t1")
                else:
                    m("yy","r","t2")
                    self.mod_many("yy",[("yy",1),("v",-8)],bias=16,bound=18)
        self.emit(f"    memcpy(out,xx,sizeof(xx));memcpy(out+{n},yy,sizeof(yy));memcpy(out+{2*n},zz,sizeof(zz));")
        self.emit("}\n")


def main():
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument("--check",action="store_true")
    args=parser.parse_args()
    old=json.loads((ROOT/"experiments/point8-implemented.json").read_text())
    rows=[];decl=['/* Generated by scripts/gen_jacobian8.py. */','#include "avxpos4_jacobian8.h"','']
    for radix in (51,52):
        e=JacobianEmitter(radix,512);e.preamble()
        e.lines[0]='/* Generated by scripts/gen_jacobian8.py. Do not edit by hand. */'
        e.emit('#include "avxpos4_jacobian8.h"\n#include <string.h>')
        for group in (1,2):
            field=next(f for f in old["fields"] if (f["radix"],f["components"])==(radix,group))
            for key in ("mul","sqr"):e.emit(f'extern void {field[key]}(uint64_t *,const uint64_t *,const uint64_t *);')
            candidates=[("add","unified_plain",None),("double","double_3m4s",None),("double","double_2m5s",None)]
            for suffix in SOP_CHOICES[radix,group]:
                sop=next(s for s in old["sops"] if s["name"]==f"r{radix}_fp{group}_sop_{suffix}")
                e.emit(f'extern void {sop["symbol"]}(uint64_t *,const uint64_t *,const uint64_t *,const uint64_t *,const uint64_t *);')
                for formula in ("unified_sop1","unified_sop2","unified_zsum_sop2"):
                    candidates.append(("add",formula,sop))
                for formula in ("double_sop1","double_sop2"):
                    candidates.append(("double",formula,sop))
            for operation,formula,sop in candidates:
                suffix=f'_{sop["organization"]}_{sop["inner"]}_{sop["placement"]}' if sop else ''
                name=f"r{radix}_g{group}_jac8_{operation}_{formula}{suffix}"
                row=dict(name=name,symbol="avxpos4_"+name,operation=operation,formula=formula,
                         sop=sop["name"] if sop else "none",radix=radix,group=group,words=192*group)
                e.point(row,field,sop);rows.append(row)
                decl.append(f'extern void {row["symbol"]}(uint64_t *,const uint64_t *,const uint64_t *);')
        write(f"src/generated/jacobian8_r{radix}.c","\n".join(e.lines),args.check)
    decl.append('\nconst avxpos4_jacobian8_kernel avxpos4_jacobian8_kernels[] = {')
    for row in rows:
        strings=",".join(json.dumps(row[k]) for k in ("name","operation","formula","sop"))
        decl.append(f'    {{{strings},{row["radix"]},{row["group"]},{row["words"]},{row["symbol"]}}},')
    decl.append('};\nconst size_t avxpos4_jacobian8_kernel_count=sizeof(avxpos4_jacobian8_kernels)/sizeof(avxpos4_jacobian8_kernels[0]);\n')
    write("src/generated/jacobian8_registry.c","\n".join(decl),args.check)
    write("experiments/jacobian8-implemented.json",json.dumps(dict(kernels=rows),indent=2)+"\n",args.check)
    print(f"{'Verified' if args.check else 'Generated'} {len(rows)} native complete Jacobian point candidates")


if __name__=="__main__":main()
