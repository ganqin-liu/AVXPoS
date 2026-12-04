#!/usr/bin/env python3
"""Generate unrolled BLS12-381 IFMA kernels; no special-prime reductions.

OS adds each high IFMA half at its radix weight. Comba accumulates each
column's low/high halves separately and aligns the high sum once (R51).
LK/KC use three 4x4 products, or a 5x5 middle product for R52. The R52
carry-specialized variants replace that 5x5 by 4x4 and binary-carry terms.
Half-sums are prepared from normalized digits; R51's middle operands may use 52 bits.
All signed combinations are normalized before unsigned inverse-base REDC.
The generated source, implementation registry and constants are reproducible.
"""
import argparse
import json
from itertools import product
from pathlib import Path

from field_model import P, Parameters
from gen_split import split_emitter
from gen_four_product import four_product_emitter

ROOT = Path(__file__).resolve().parents[1]


class Emitter:
    def __init__(self, radix, bits):
        self.p = Parameters(radix)
        self.w = radix
        self.bits = bits
        self.lanes = bits // 64
        self.lines = []
        self.serial = 0

    @property
    def intrinsic_prefix(self):
        return '_mm' if self.bits == 128 else f'_mm{self.bits}'

    def emit(self, line=""):
        self.lines.append(line)

    def temp(self, tag):
        self.serial += 1
        return f"{tag}{self.serial}"

    def arr(self, name, count):
        self.emit(f"    V {name}[{count}];")

    def constant(self, x):
        return f"SET(UINT64_C(0x{x:x}))"

    def normalize(self, a, n, signed=False):
        shift = "SAR" if signed else "SHR"
        for i in range(n - 1):
            self.emit(f"    {a}[{i+1}] = ADD({a}[{i+1}], {shift}({a}[{i}], {self.w}));")
            self.emit(f"    {a}[{i}] = AND({a}[{i}], MASK);")
        # The integer range proves the top digit fits; do not mask away overflow.

    def prepare(self, a, b=None, kind="sum"):
        out = self.temp(kind)
        self.arr(out, 8)
        kp = self.p.digits(16 * P)
        for i in range(8):
            if kind == "sum":
                rhs = f"ADD({a}[{i}], {b}[{i}])"
            elif kind == "difference":
                rhs = f"SUB(ADD({a}[{i}], {self.constant(kp[i])}), {b}[{i}])"
            elif kind == "negative":
                rhs = f"SUB({self.constant(kp[i])}, {a}[{i}])"
            elif kind == "double":
                rhs = f"ADD({a}[{i}], {a}[{i}])"
            else:
                raise ValueError(kind)
            self.emit(f"    {out}[{i}] = {rhs};")
        self.normalize(out, 8, kind in ("difference", "negative"))
        return out

    def scale(self, value, scale):
        if scale == "all":
            return f"ADD({value}, {value})"
        if scale == "odd":
            return f"DOUBLE_ODD({value})"
        return value

    def accumulate(self, z, k, terms, i, j):
        for a, b in terms:
            self.emit(f"    {z}[{k}] = LO({z}[{k}], {a}[{i}], {b}[{j}]);")
            if self.w == 52:
                self.emit(f"    {z}[{k+1}] = HI({z}[{k+1}], {a}[{i}], {b}[{j}]);")
            else:
                self.emit(f"    {z}[{k+1}] = ADD({z}[{k+1}], SHL(HI(ZERO, {a}[{i}], {b}[{j}]), 1));")

    def column(self, terms, n, k, symmetric=False, scale=None):
        lo, hi = self.temp("lo"), self.temp("hi")
        self.emit(f"    V {lo} = ZERO, {hi} = ZERO;")
        for i in range(max(0, k - n + 1), min(n - 1, k) + 1):
            j = k - i
            if symmetric and i >= j:
                continue
            for a, b in terms:
                self.emit(f"    {lo} = LO({lo}, {a}[{i}], {b}[{j}]);")
                self.emit(f"    {hi} = HI({hi}, {a}[{i}], {b}[{j}]);")
        if symmetric:
            self.emit(f"    {lo} = ADD({lo}, {lo}); {hi} = ADD({hi}, {hi});")
            if k % 2 == 0 and k // 2 < n:
                a, _ = terms[0]
                i = k // 2
                self.emit(f"    {lo} = LO({lo}, {a}[{i}], {a}[{i}]);")
                self.emit(f"    {hi} = HI({hi}, {a}[{i}], {a}[{i}]);")
        if scale:
            self.emit(f"    {lo} = {self.scale(lo, scale)};")
            self.emit(f"    {hi} = {self.scale(hi, scale)};")
        return lo, hi if self.w == 52 else f"SHL({hi}, 1)"

    def raw(self, terms, inner, n=8, symmetric=False, scale=None):
        if inner in ("lk", "kc", "lk_carry", "kc_carry"):
            assert n == 8 and not symmetric
            half_inner = "os" if inner.startswith("lk") else "comba"
            carry_special = inner.endswith("_carry")
            assert not carry_special or self.w == 52
            lows, highs, sums = [], [], []
            for a, b in terms:
                pair = []
                for operand in (a, b):
                    # This is why prepared operands must have normalized digits.
                    s = self.temp("half_sum")
                    self.arr(s, 4 if self.w == 51 else 5)
                    for i in range(4):
                        self.emit(f"    {s}[{i}] = ADD({operand}[{i}], {operand}[{i+4}]);")
                    if self.w == 52:
                        self.emit(f"    {s}[4] = ZERO;")
                        self.normalize(s, 5)
                    pair.append(s)
                lows.append((a, b))
                highs.append((f"({a}+4)", f"({b}+4)"))
                sums.append(tuple(pair))
            l = self.raw(lows, half_inner, 4)
            h = self.raw(highs, half_inner, 4)
            msize = 8 if self.w == 51 else 10
            m = self.carry_middle(sums, half_inner) if carry_special else self.raw(sums, half_inner, msize // 2)
            out = self.temp("kara")
            self.arr(out, 16)
            for k in range(16):
                rhs = "ZERO"
                for name, index, size, op in ((l, k, 8, "ADD"), (h, k-8, 8, "ADD"),
                                             (m, k-4, msize, "ADD"), (l, k-4, 8, "SUB"),
                                             (h, k-4, 8, "SUB")):
                    if 0 <= index < size:
                        rhs = f"{op}({rhs}, {name}[{index}])"
                self.emit(f"    {out}[{k}] = {rhs};")
            self.normalize(out, 16, signed=True)
            if scale:
                for k in range(16):
                    self.emit(f"    {out}[{k}] = {self.scale(f'{out}[{k}]', scale)};")
            return out
        out = self.temp("wide")
        self.arr(out, 2*n)
        if inner == "os":
            assert not symmetric
            for i in range(2*n):
                self.emit(f"    {out}[{i}] = ZERO;")
            for i in range(n):
                for j in range(n):
                    self.accumulate(out, i+j, terms, i, j)
            if scale:
                for k in range(2*n):
                    self.emit(f"    {out}[{k}] = {self.scale(f'{out}[{k}]', scale)};")
        else:
            assert inner == "comba"
            previous_hi = "ZERO"
            for k in range(2*n-1):
                lo, hi = self.column(terms, n, k, symmetric, scale)
                self.emit(f"    {out}[{k}] = ADD({lo}, {previous_hi});")
                previous_hi = hi
            self.emit(f"    {out}[{2*n-1}] = {previous_hi};")
        return out

    def carry_middle(self, terms, inner):
        """Multiply normalized R52 half-sums without IFMA on their carry bits.

        Each operand is S + c*beta^4 with four normalized digits in S and
        c in {0,1}. Keep the full ten-digit result interface, including both
        carry cross terms and the beta^8 term. No carry is discarded.
        """
        assert self.w == 52 and inner in ("os", "comba")
        low = self.raw(terms, inner, n=4)
        out = self.temp("carry_middle")
        self.arr(out, 10)
        for j in range(10):
            self.emit(f"    {out}[{j}] = {low}[{j}];" if j < 8 else f"    {out}[{j}] = ZERO;")
        for a, b in terms:
            ma, mb = self.temp("carry_mask"), self.temp("carry_mask")
            self.emit(f"    V {ma} = SUB(ZERO, {a}[4]);")
            self.emit(f"    V {mb} = SUB(ZERO, {b}[4]);")
            for j in range(4):
                self.emit(f"    {out}[{j+4}] = ADD({out}[{j+4}], AND({ma}, {b}[{j}]));")
                self.emit(f"    {out}[{j+4}] = ADD({out}[{j+4}], AND({mb}, {a}[{j}]));")
            self.emit(f"    {out}[8] = ADD({out}[8], AND({a}[4], {b}[4]));")
        return out

    def reduce_step(self, z, i):
        u = self.temp("u")
        if i < 7:
            rhs = f"AND({z}[{i}], MASK)" if self.w == 51 else f"{z}[{i}]"
            self.emit(f"    V {u} = {rhs};")
            self.emit(f"    {z}[{i+1}] = ADD({z}[{i+1}], SHR({z}[{i}], {self.w}));")
            constants, start = self.p.digits(self.p.rho), i+1
        else:
            rhs = f"LO(ZERO, {z}[7], {self.constant(self.p.mu)})"
            if self.w == 51:
                rhs = f"AND({rhs}, MASK)"
            self.emit(f"    V {u} = {rhs};")
            constants, start = self.p.digits(P), 7
        for j, c in enumerate(constants):
            self.emit(f"    {z}[{start+j}] = LO({z}[{start+j}], {u}, {self.constant(c)});")
            if self.w == 52:
                self.emit(f"    {z}[{start+j+1}] = HI({z}[{start+j+1}], {u}, {self.constant(c)});")
            else:
                self.emit(f"    {z}[{start+j+1}] = ADD({z}[{start+j+1}], SHL(HI(ZERO, {u}, {self.constant(c)}), 1));")
        if i == 7:
            self.emit(f"    {z}[8] = ADD({z}[8], SHR({z}[7], {self.w}));")

    def reduce(self, z):
        for i in range(8):
            self.reduce_step(z, i)
        self.normalize(f"({z}+8)", 8)
        return f"({z}+8)"

    def product(self, terms, inner, placement="separate", symmetric=False, scale=None):
        if placement == "separate":
            return self.reduce(self.raw(terms, inner, symmetric=symmetric, scale=scale))
        assert inner in ("os", "comba")
        z = self.temp("interleaved")
        self.arr(z, 16)
        for i in range(16):
            self.emit(f"    {z}[{i}] = ZERO;")
        if inner == "os":
            assert not symmetric and scale is None
            for i in range(8):
                for j in range(8):
                    self.accumulate(z, i+j, terms, i, j)
                self.reduce_step(z, i)
        else:
            for k in range(15):
                lo, hi = self.column(terms, 8, k, symmetric, scale)
                self.emit(f"    {z}[{k}] = ADD({z}[{k}], {lo});")
                self.emit(f"    {z}[{k+1}] = ADD({z}[{k+1}], {hi});")
                if k < 8:
                    self.reduce_step(z, k)
        self.normalize(f"({z}+8)", 8)
        return f"({z}+8)"

    def combine(self, positive, negative, offset=False, paired=False):
        out = self.temp("combine")
        self.arr(out, 16)
        digits = self.p.digits(256 * P * P, 16)
        for i in range(16):
            rhs = "ZERO"
            for a in positive:
                rhs = f"ADD({rhs}, {a}[{i}])"
            for a in negative:
                if paired:
                    rhs = f"BLEND(SUB({rhs}, {a}[{i}]), ADD({rhs}, {a}[{i}]))"
                else:
                    rhs = f"SUB({rhs}, {a}[{i}])"
            if offset:
                c = self.constant(digits[i])
                rhs = f"ADD({rhs}, BLEND({c}, ZERO))" if paired else f"ADD({rhs}, {c})"
            self.emit(f"    {out}[{i}] = {rhs};")
        self.normalize(out, 16, signed=True)
        return out

    def load(self, name, ptr, offset=0):
        self.arr(name, 8)
        for i in range(8):
            self.emit(f"    {name}[{i}] = LOAD({ptr} + {offset+i*self.lanes});")

    def store(self, name, offset=0):
        for i in range(8):
            self.emit(f"    STORE(out + {offset+i*self.lanes}, {name}[{i}]);")

    def blend(self, even, odd):
        out = self.temp("blend")
        self.arr(out, 8)
        for i in range(8):
            self.emit(f"    {out}[{i}] = BLEND({even}[{i}], {odd}[{i}]);")
        return out

    def permute(self, a, imm):
        out = self.temp("permute")
        self.arr(out, 8)
        for i in range(8):
            self.emit(f"    {out}[{i}] = PERM({a}[{i}], 0x{imm:x});")
        return out

    def kernel(self, row):
        self.serial = 0
        inner, placement, organization = row["inner"], row["placement"], row["organization"]
        sqr = row["operation"] == "sqr"
        paired = row["paired"]
        self.emit(f"void {row['symbol']}(uint64_t *out, const uint64_t *a, const uint64_t *b)")
        self.emit("{")
        self.load("a0", "a")
        if sqr:
            self.emit("    (void)b;")
        else:
            self.load("b0", "b")
        if row["components"] == 1:
            result = self.product([("a0", "a0" if sqr else "b0")], inner, placement,
                                  symmetric=organization == "symmetric")
            self.store(result)
        elif paired:
            ar, ai = self.permute("a0", 0xa0), self.permute("a0", 0xf5)
            if sqr:
                s = self.prepare(ar, ai)
                d = self.prepare(ar, ai, "difference")
                if organization == "two_product_input_double":
                    aa = self.prepare(ar, kind="double")
                    scale = None
                else:
                    aa, scale = ar, "odd"
                x, y = self.blend(s, aa), self.blend(d, ai)
                # OS interleaving requires scaling each term before reduction.
                if placement == "interleaved" and inner == "os" and scale:
                    result = self.product_scaled_os([(x, y)], scale)
                else:
                    result = self.product([(x, y)], inner, placement, scale=scale)
            else:
                bs = self.permute("b0", 0xb1)
                if organization == "longa_fused":
                    an = self.prepare(ai, kind="negative")
                    adj = self.blend(an, ai)
                    result = self.product([(ar, "b0"), (adj, bs)], inner, placement)
                else:
                    p0, p1 = self.raw([(ar, "b0")], inner), self.raw([(ai, bs)], inner)
                    result = self.reduce(self.combine([p0], [p1], offset=True, paired=True))
            self.store(result)
        else:
            self.load("a1", "a", 8*self.lanes)
            if sqr:
                s, d = self.prepare("a0", "a1"), self.prepare("a0", "a1", "difference")
                rr = self.product([(s, d)], inner, placement)
                if organization == "two_product_input_double":
                    double = self.prepare("a0", kind="double")
                    ri = self.product([(double, "a1")], inner, placement)
                elif placement == "interleaved" and inner == "os":
                    ri = self.product_scaled_os([("a0", "a1")], "all")
                else:
                    ri = self.product([("a0", "a1")], inner, placement, scale="all")
            else:
                self.load("b1", "b", 8*self.lanes)
                if organization == "longa_fused":
                    an = self.prepare("a1", kind="negative")
                    rr = self.product([("a0", "b0"), (an, "b1")], inner, placement)
                    ri = self.product([("a0", "b1"), ("a1", "b0")], inner, placement)
                else:
                    sa, sb = self.prepare("a0", "a1"), self.prepare("b0", "b1")
                    p0 = self.raw([("a0", "b0")], inner)
                    p1 = self.raw([("a1", "b1")], inner)
                    p2 = self.raw([(sa, sb)], inner)
                    rr = self.reduce(self.combine([p0], [p1], offset=True))
                    ri = self.reduce(self.combine([p2], [p0, p1]))
            self.store(rr)
            self.store(ri, 8*self.lanes)
        self.emit("}\n")

    def product_scaled_os(self, terms, scale):
        z = self.temp("scaled_os")
        self.arr(z, 16)
        for i in range(16):
            self.emit(f"    {z}[{i}] = ZERO;")
        for i in range(8):
            for j in range(8):
                for a, b in terms:
                    lo, hi = self.temp("lo"), self.temp("hi")
                    self.emit(f"    V {lo} = LO(ZERO, {a}[{i}], {b}[{j}]);")
                    self.emit(f"    V {hi} = HI(ZERO, {a}[{i}], {b}[{j}]);")
                    self.emit(f"    {z}[{i+j}] = ADD({z}[{i+j}], {self.scale(lo, scale)});")
                    h = self.scale(hi, scale)
                    if self.w == 51:
                        h = f"SHL({h}, 1)"
                    self.emit(f"    {z}[{i+j+1}] = ADD({z}[{i+j+1}], {h});")
            self.reduce_step(z, i)
        self.normalize(f"({z}+8)", 8)
        return f"({z}+8)"

    def preamble(self):
        pfx = {512: "_mm512", 256: "_mm256", 128: "_mm"}[self.bits]
        odd = {512: "0xaa", 256: "0x0a", 128: "0x02"}[self.bits]
        vt = f"__m{self.bits}i"
        # XMM selects its two qwords using pairs of 32-bit shuffle indices.
        perm = (f"{pfx}_permutex_epi64((a),(n))" if self.bits != 128 else
                "_mm_shuffle_epi32((a), (0x44 | (((n)&1)*0x0a) | ((((n)>>2)&1)*0xa0)))")
        self.emit("/* Generated by scripts/gen_kernels.py. Do not edit by hand. */")
        self.emit('#include "avxpos4.h"\n#include <immintrin.h>')
        self.emit(f"typedef {vt} V;")
        for key, value in {
            "ZERO": f"{pfx}_setzero_si{self.bits}()",
            "SET(x)": f"{pfx}_set1_epi64((long long)(x))" if self.bits == 512 else f"{pfx}_set1_epi64x((long long)(x))",
            "MASK": f"SET(UINT64_C(0x{self.p.beta-1:x}))",
            "ADD(a,b)": f"{pfx}_add_epi64((a),(b))",
            "SUB(a,b)": f"{pfx}_sub_epi64((a),(b))",
            "AND(a,b)": f"{pfx}_and_si{self.bits}((a),(b))",
            "SHL(a,n)": f"{pfx}_slli_epi64((a),(n))",
            "SHR(a,n)": f"{pfx}_srli_epi64((a),(n))",
            "SAR(a,n)": f"{pfx}_srai_epi64((a),(n))",
            "LO(t,a,b)": f"{pfx}_madd52lo_epu64((t),(a),(b))",
            "HI(t,a,b)": f"{pfx}_madd52hi_epu64((t),(a),(b))",
            "BLEND(a,b)": f"{pfx}_mask_blend_epi64({odd},(a),(b))",
            "DOUBLE_ODD(a)": f"{pfx}_mask_add_epi64((a),{odd},(a),(a))",
            "PERM(a,n)": perm,
            "LOAD(p)": f"{pfx}_loadu_si{self.bits}((const void *)(p))" if self.bits == 512 else f"{pfx}_loadu_si{self.bits}((const {vt} *)(p))",
            "STORE(p,a)": f"{pfx}_storeu_si{self.bits}((void *)(p),(a))" if self.bits == 512 else f"{pfx}_storeu_si{self.bits}(({vt} *)(p),(a))",
        }.items():
            self.emit(f"#define {key} {value}")
        self.emit()


def registry():
    rows = []
    # paired-component order, limb split, physical lanes per component.
    layouts = {
        "fp_8x1": (False,0,1), "fp_4x1": (False,0,1), "fp_2x1": (False,0,1),
        "fp_4x2": (False,1,2), "fp_2x2": (False,1,2),
        "fp2_8x1x1": (False,0,1), "fp2_4x2x1": (True,0,1),
        "fp2_2x2x1": (True,0,1), "fp2_2x2x2": (True,1,2),
        "fp2_2x4x1": (True,0,2), "fp2_1x4x2": (True,1,4),
    }
    spec = json.loads((ROOT / "experiments/matrix.json").read_text())
    assert spec["reducers"] == ["inverse_radix"]
    for group in spec["groups"]:
        axes = (group.get("radices", spec["radices"]), group["layouts"], group["organizations"],
                group["inner_schedules"], group["placements"], group["implementation_kinds"])
        for radix,layout,org,inner,placement,kind in product(*axes):
            if layout not in layouts: continue
            paired, split, stride = layouts[layout]
            info=spec["layouts"][layout]
            bits,instances=info["vector_bits"],info["instances"]
            components=1 if info["field"]=="fp" else 2
            operation=group["operation"]
            symbol=f"avxpos4_r{radix}_{layout}_{operation}_{org}_{inner}_{placement}"
            if kind=="adapter": symbol+="_adapter"
            rows.append(dict(symbol=symbol,name=symbol.removeprefix("avxpos4_"),
                             radix=radix,layout=layout,operation=operation,
                             organization=org,inner=inner,placement=placement,
                             reducer="inverse_radix",implementation_kind=kind,
                             vector_bits=bits,instances=instances,components=components,
                             paired=paired,limb_split=split,component_stride=stride,
                             words=8*instances*components*stride//(1+split),
                             input_multiple=16,output_multiple=2,state="implemented"))
    assert len({r["symbol"] for r in rows})==len(rows)
    return rows


def write(path, data, check):
    path = ROOT / path
    if check:
        if not path.exists() or path.read_text() != data:
            raise SystemExit(f"Stale generated file: {path}")
    else:
        path.parent.mkdir(parents=True, exist_ok=True)
        if not path.exists() or path.read_text() != data:
            path.write_text(data)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--check", action="store_true")
    args = parser.parse_args()
    rows = registry()
    SplitEmitter = split_emitter(Emitter)
    FourEmitter = four_product_emitter(Emitter, False)
    FourSplitEmitter = four_product_emitter(SplitEmitter, True)
    for radix, layout in sorted({(r["radix"], r["layout"]) for r in rows}):
        subset = [r for r in rows if (r["radix"], r["layout"]) == (radix, layout)]
        cls = SplitEmitter if subset[0]["limb_split"] else Emitter
        if layout=="fp2_2x4x1": cls=FourEmitter
        elif layout=="fp2_1x4x2": cls=FourSplitEmitter
        e = cls(radix, subset[0]["vector_bits"])
        e.preamble()
        for row in subset:
            e.kernel(row)
        write(f"src/generated/r{radix}_{layout}.c", "\n".join(e.lines), args.check)
    declarations = ['/* Generated by scripts/gen_kernels.py. */', '#include "avxpos4.h"', '']
    for r in rows:
        declarations.append(f"extern void {r['symbol']}(uint64_t *, const uint64_t *, const uint64_t *);")
    declarations.append("\nconst avxpos4_kernel avxpos4_kernels[] = {")
    for r in rows:
        strs = ", ".join(json.dumps(r[k]) for k in ("name", "layout", "operation", "organization", "inner", "placement", "implementation_kind"))
        ints = ", ".join(str(int(r[k])) for k in ("radix", "vector_bits", "instances", "components", "words", "paired", "limb_split", "component_stride"))
        declarations.append(f"    {{{strs}, {ints}, {r['symbol']}}},")
    declarations += ["};", "const size_t avxpos4_kernel_count = sizeof(avxpos4_kernels) / sizeof(avxpos4_kernels[0]);", ""]
    write("src/generated/registry.c", "\n".join(declarations), args.check)
    write("experiments/implemented.json", json.dumps(dict(schema_version=1, kernels=rows), indent=2)+"\n", args.check)
    constants = {}
    for w in (51, 52):
        p = Parameters(w)
        constants[f"r{w}"] = {k: [hex(x) for x in p.digits(v)] for k, v in {
            "p": P, "p16": 16*P, "rho": p.rho, "r": p.R % P,
            "r2": p.R*p.R % P, "from_mont384": p.R*p.R*pow(1 << 384, -1, P) % P,
            "to_mont384": (1 << 384) % P}.items()}
        constants[f"r{w}"]["mu"] = hex(p.mu)
    write("experiments/constants.json", json.dumps(constants, indent=2)+"\n", args.check)
    native=sum(r["implementation_kind"]=="native" for r in rows)
    print(f"{'Verified' if args.check else 'Generated'} {len(rows)} inverse-radix kernels: {native} native, {len(rows)-native} adapters.")


if __name__ == "__main__":
    main()
