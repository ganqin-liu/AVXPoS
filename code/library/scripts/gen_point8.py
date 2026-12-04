#!/usr/bin/env python3
"""Native G1/G2 homogeneous point schedules and wide-range SOP candidates.

RCB algorithms 7/9, https://eprint.iacr.org/2015/1060. The AVX-MSM
general addition supplies the final-coordinate SOP mapping. All nonlinear
operations use inverse-radix reduction. Original field kernels are unchanged.
"""
import argparse
import json
from gen_kernels import Emitter, write
from field_model import P

K = 256
PROFILES = {
    (51, 1): ("fp_8x1", "product", "comba", "symmetric_comba_separate"),
    (52, 1): ("fp_8x1", "product", "lk_carry", "symmetric_comba_separate"),
    (51, 2): ("fp2_8x1x1", "longa_fused", "kc", "two_product_accumulator_double_comba_separate"),
    (52, 2): ("fp2_8x1x1", "outer_karatsuba", "comba", "two_product_accumulator_double_comba_separate"),
}


class PointEmitter(Emitter):
    @property
    def stride(self):
        return 8*self.lanes

    def point_components(self, group):
        return group

    def prepare(self, a, b=None, kind="sum"):
        out = self.temp(kind)
        self.arr(out, 8)
        for i, d in enumerate(self.p.digits(K*P)):
            rhs = {"sum": f"ADD({a}[{i}], {b}[{i}])",
                   "difference": f"SUB(ADD({a}[{i}], {self.constant(d)}), {b}[{i}])",
                   "negative": f"SUB({self.constant(d)}, {a}[{i}])",
                   "double": f"ADD({a}[{i}], {a}[{i}])"}[kind]
            self.emit(f"    {out}[{i}] = {rhs};")
        self.normalize(out, 8, kind in ("negative", "difference"))
        return out

    def combine(self, positive, negative, offset=False, paired=False, multiple=K*K):
        assert not paired
        out = self.temp("combine")
        self.arr(out, 16)
        for i, d in enumerate(self.p.digits(multiple*P*P, 16)):
            rhs = self.constant(d) if offset else "ZERO"
            for a in positive:
                rhs = f"ADD({rhs}, {a}[{i}])"
            for a in negative:
                rhs = f"SUB({rhs}, {a}[{i}])"
            self.emit(f"    {out}[{i}] = {rhs};")
        self.normalize(out, 16, signed=True)
        return out

    def sop(self, row):
        self.serial = 0
        self.emit(f"__attribute__((noinline)) void {row['symbol']}(uint64_t *out, const uint64_t *a, const uint64_t *b, const uint64_t *c, const uint64_t *d)\n{{")
        n, inner, placement = row["components"], row["inner"], row["placement"]
        for v in "abcd":
            for j in range(n):
                self.load(f"{v}{j}", v, self.stride*j)
        if n == 1:
            rr = self.product([("a0", "b0"), ("c0", "d0")], inner, placement)
            self.store(rr)
        else:
            if row["organization"] == "longa_fused":
                an, cn = self.prepare("a1", kind="negative"), self.prepare("c1", kind="negative")
                rr = self.product([("a0", "b0"), (an, "b1"), ("c0", "d0"), (cn, "d1")], inner, placement)
                ri = self.product([("a0", "b1"), ("a1", "b0"), ("c0", "d1"), ("c1", "d0")], inner, placement)
            else:
                sa, sb, sc, sd = (self.prepare(f"{v}0", f"{v}1") for v in "abcd")
                u = self.raw([("a0", "b0"), ("c0", "d0")], inner)
                v = self.raw([("a1", "b1"), ("c1", "d1")], inner)
                w = self.raw([(sa, sb), (sc, sd)], inner)
                rr = self.reduce(self.combine([u], [v], offset=True, multiple=2*K*K))
                ri = self.reduce(self.combine([w], [u, v]))
            self.store(rr)
            self.store(ri, self.stride)
        self.emit("}\n")

    def scaled(self, x, n):
        if n == 0:
            return "ZERO"
        if n < 0:
            return f"SUB(ZERO, {self.scaled(x, -n)})"
        terms = [x if i == 0 else f"SHL({x}, {i})" for i in range(n.bit_length()) if (n >> i) & 1]
        result = terms[0]
        for t in terms[1:]:
            result = f"ADD({result}, {t})"
        return result

    def linear(self, out, a, b=None, ac=1, bc=1, bias=0, components=None):
        """Exact integer linear combination; bias is a multiple of p.

        Normalizes signed digit coefficients, without modular correction.
        All generated calls have a proved nonnegative integer result.
        """
        for c in range(self.components if components is None else components):
            x, y, z = self.temp("la"), self.temp("lb"), self.temp("lin")
            self.load(x, a, c*self.stride)
            if b is not None:
                self.load(y, b, c*self.stride)
            self.arr(z, 8)
            for i, d in enumerate(self.p.digits(bias*P)):
                rhs = self.scaled(f"{x}[{i}]", ac)
                if b is not None:
                    rhs = f"ADD({rhs}, {self.scaled(f'{y}[{i}]', bc)})"
                if bias:
                    rhs = f"ADD({rhs}, {self.constant(d)})"
                self.emit(f"    {z}[{i}] = {rhs};")
            self.normalize(z, 8, ac < 0 or (b is not None and bc < 0))
            for i in range(8):
                self.emit(f"    STORE({out}+{c*self.stride+i*self.lanes}, {z}[{i}]);")

    def correct(self, out, a, b, subtract=False):
        # Inputs <2p. Correct a-b or a+b-2p from [-2p,2p) to [0,2p).
        for c in range(self.components):
            x,y,z = (self.temp(t) for t in ("ca", "cb", "corr"))
            self.load(x,a,c*self.stride); self.load(y,b,c*self.stride); self.arr(z,8)
            digits = self.p.digits(2*P)
            for i,d in enumerate(digits):
                rhs = f"SUB({x}[{i}], {y}[{i}])" if subtract else f"SUB(ADD({x}[{i}], {y}[{i}]), {self.constant(d)})"
                self.emit(f"    {z}[{i}] = {rhs};")
            self.normalize(z,8,signed=True)
            s = self.temp("sign")
            self.emit(f"    V {s} = SAR({z}[7], 63);")
            for i,d in enumerate(digits):
                self.emit(f"    {z}[{i}] = ADD({z}[{i}], AND({s}, {self.constant(d)}));")
            self.normalize(z,8)
            for i in range(8):
                self.emit(f"    STORE({out}+{c*self.stride+i*self.lanes}, {z}[{i}]);")

    def b3(self, out, a, bound):
        if self.components == 1:
            self.linear(out,a,ac=12)
        else:
            # out and a are distinct in this schedule.
            self.linear(out,a,f"({a}+{self.stride})",ac=12,bc=-12,bias=12*bound,components=1)
            self.linear(f"({out}+{self.stride})",a,f"({a}+{self.stride})",ac=12,bc=12,components=1)

    def point(self, row, mul, sqr, sop):
        self.serial = 0
        self.components = self.point_components(row["group"])
        n = self.stride*self.components
        self.emit(f"void {row['symbol']}(uint64_t *out, const uint64_t *a, const uint64_t *b)\n{{")
        self.emit(f"    _Alignas(64) uint64_t t0[{n}],t1[{n}],t2[{n}],t3[{n}],t4[{n}],t5[{n}],t6[{n}],xx[{n}],yy[{n}],zz[{n}];")
        def m(o,a,b): self.emit(f"    {mul}({o},{a},{b});")
        def s(o,a): self.emit(f"    {sqr}({o},{a},{a});")
        def sopcall(o,a,b,c,d,subtract=False):
            if sop:
                if subtract:
                    self.linear("t2",c,ac=-1,bias=6)
                    c="t2"
                self.emit(f"    {sop}({o},{a},{b},{c},{d});")
            else:
                m("t5",a,b); m("t6",c,d)
                self.correct(o,"t5","t6",subtract)
        if row["operation"] == "add":
            m("t0","a","b"); m("t1",f"(a+{n})",f"(b+{n})"); m("t2",f"(a+{2*n})",f"(b+{2*n})")
            self.linear("t3","a",f"(a+{n})"); self.linear("t4","b",f"(b+{n})")
            m("t3","t3","t4")
            self.linear("t4","t0","t1"); self.linear("t3","t3","t4",bc=-1,bias=4)
            self.linear("t4",f"(a+{n})",f"(a+{2*n})"); self.linear("t5",f"(b+{n})",f"(b+{2*n})")
            m("t4","t4","t5")
            self.linear("t5","t1","t2"); self.linear("t4","t4","t5",bc=-1,bias=4)
            self.linear("t5","a",f"(a+{2*n})"); self.linear("t6","b",f"(b+{2*n})")
            m("yy","t5","t6")
            self.linear("t5","t0","t2"); self.linear("yy","yy","t5",bc=-1,bias=4)
            self.linear("t0","t0",ac=3)
            self.b3("t5","t2",2)
            self.linear("zz","t1","t5"); self.linear("t1","t1","t5",bc=-1,bias=24*row["group"])
            self.b3("t6","yy",6)
            # Preserve b3(cross XZ) in yy before baseline scratch is reused.
            self.emit(f"    memcpy(yy,t6,sizeof(yy));")
            sopcall("xx","t3","t1","t4","yy",True)
            # Baseline uses t5/t6 only, no live inputs there.
            sopcall("yy","t0","yy","t1","zz")
            sopcall("zz","zz","t4","t0","t3")
        else:
            self.emit("    (void)b; (void)t5; (void)t6;")
            s("t0",f"(a+{n})"); m("t1",f"(a+{n})",f"(a+{2*n})")
            s("t2",f"(a+{2*n})"); m("t3","a",f"(a+{n})")
            self.linear("zz","t0",ac=8)
            self.b3("t4","t2",2)
            self.linear("yy","t0","t4")
            self.linear("t2","t4",ac=3)
            self.linear("t0","t0","t2",bc=-1,bias=72*row["group"])
            sopcall("yy","t0","yy","t4","zz")
            m("zz","t1","zz"); m("xx","t0","t3")
            self.correct("xx","xx","xx")
        self.emit(f"    memcpy(out,xx,sizeof(xx)); memcpy(out+{n},yy,sizeof(yy)); memcpy(out+{2*n},zz,sizeof(zz));")
        self.emit("}\n")


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check",action="store_true")
    args=parser.parse_args()
    sops, points, fields = [], [], []
    decl=['/* Generated by scripts/gen_point8.py. */','#include "avxpos4_point8.h"','']
    for radix in (51,52):
        e=PointEmitter(radix,512); e.preamble()
        e.lines[0]='/* Generated by scripts/gen_point8.py. Do not edit by hand. */'
        e.emit('#include "avxpos4_point8.h"\n#include <string.h>')
        for components in (1,2):
            layout,org,inner,suffix=PROFILES[radix,components]
            mul=f"avxpos4_p8_r{radix}_fp{components}_mul"
            sqr=f"avxpos4_r{radix}_{layout}_sqr_{suffix}"
            e.emit(f"extern void {sqr}(uint64_t *,const uint64_t *,const uint64_t *);")
            e.kernel(dict(symbol=mul,inner=inner,placement="separate",organization=org,
                          operation="mul",paired=False,components=components))
            fields.append(dict(radix=radix,components=components,mul=mul,sqr=sqr,organization=org,inner=inner))
            for f in (mul,sqr): decl.append(f"extern void {f}(uint64_t *,const uint64_t *,const uint64_t *);")
            inners=["os","comba","lk","kc"]+(["lk_carry","kc_carry"] if radix==52 else [])
            orgs=["product"] if components==1 else ["outer_karatsuba","longa_fused"]
            subset=[]
            for organization in orgs:
                for inn in inners:
                    placements=["separate","interleaved"] if inn in ("os","comba") and organization!="outer_karatsuba" else ["separate"]
                    for placement in placements:
                        name=f"r{radix}_fp{components}_sop_{organization}_{inn}_{placement}"
                        row=dict(name=name,symbol="avxpos4_p8_"+name,radix=radix,components=components,
                                 organization=organization,inner=inn,placement=placement)
                        e.sop(row); subset.append(row); sops.append(row)
                        decl.append(f"extern void {row['symbol']}(uint64_t *,const uint64_t *,const uint64_t *,const uint64_t *,const uint64_t *);")
            for sr in [None]+subset:
                sop=sr["symbol"] if sr else None
                label=f"{sr['organization']}_{sr['inner']}_{sr['placement']}" if sr else "baseline"
                for operation in ("add","double"):
                    name=f"r{radix}_g{components}_8_{operation}_{label}"
                    row=dict(name=name,symbol="avxpos4_"+name,radix=radix,group=components,words=192*components,
                             operation=operation,sop=sr["name"] if sr else "none")
                    e.point(row,mul,sqr,sop); points.append(row)
                    decl.append(f"extern void {row['symbol']}(uint64_t *,const uint64_t *,const uint64_t *);")
        write(f"src/generated/point8_r{radix}.c","\n".join(e.lines),args.check)
    decl.append("\nconst avxpos4_point8_field avxpos4_point8_fields[4] = {")
    for f in fields:
        decl.append(f'    {{"{f["organization"]}_{f["inner"]}",{f["radix"]},{f["components"]},{f["mul"]},{f["sqr"]}}},')
    decl.append("};\nconst avxpos4_sop_kernel avxpos4_sop_kernels[] = {")
    for r in sops:
        strs=",".join(json.dumps(r[k]) for k in ("name","organization","inner","placement"))
        decl.append(f'    {{{strs},{r["radix"]},{r["components"]},{r["symbol"]}}},')
    decl.append("};\nconst size_t avxpos4_sop_kernel_count=sizeof(avxpos4_sop_kernels)/sizeof(avxpos4_sop_kernels[0]);")
    decl.append("const avxpos4_point8_kernel avxpos4_point8_kernels[] = {")
    for r in points:
        strs=",".join(json.dumps(r[k]) for k in ("name","operation","sop"))
        decl.append(f'    {{{strs},{r["radix"]},{r["group"]},{r["words"]},{r["symbol"]}}},')
    decl.append("};\nconst size_t avxpos4_point8_kernel_count=sizeof(avxpos4_point8_kernels)/sizeof(avxpos4_point8_kernels[0]);\n")
    write("src/generated/point8_registry.c","\n".join(decl),args.check)
    write("experiments/point8-implemented.json",json.dumps(dict(fields=fields,sops=sops,points=points),indent=2)+"\n",args.check)
    print(f"{'Verified' if args.check else 'Generated'} {len(fields)} wide-range fields, {len(sops)} SOP kernels, {len(points)} point kernels")


if __name__=="__main__":
    main()
