"""Native two-limb-stream arithmetic, sharing only scalar-lane emit helpers.

Four vector words hold an eight-digit value: vector j has digit j in even
lanes and digit j+4 in odd lanes. A wide value has two such vector blocks.
The reducer remains in this representation throughout; it does not unpack
into a narrower independent-instance kernel.
"""
from field_model import P


def split_emitter(base):
    class SplitEmitter(base):
        def preamble(self):
            super().preamble()
            pfx = "_mm512" if self.bits == 512 else "_mm256"
            even = 0x55 if self.bits == 512 else 0x5
            odd = 0xaa if self.bits == 512 else 0xa
            self.emit(f"#define EVEN 0x{even:x}\n#define ODD 0x{odd:x}")
            self.emit(f"#define MADD(a,m,b) {pfx}_mask_add_epi64((a),(m),(a),(b))")
            self.emit(f"#define MAND(a,m,b) {pfx}_mask_and_epi64((a),(m),(a),(b))")
            self.emit(f"#define PAIR_BLEND(a,b) {pfx}_mask_blend_epi64(ODD,(a),(b))")
            self.emit(f"#define LO_EVEN(t,a,b) {pfx}_mask_madd52lo_epu64((t),EVEN,(a),(b))")
            self.emit(f"#define HI_EVEN(t,a,b) {pfx}_mask_madd52hi_epu64((t),EVEN,(a),(b))")
            self.emit("#define SWAP(a) PERM((a),0xb1)")
            self.emit("#undef BLEND\n#undef DOUBLE_ODD")
            self.emit(f"#define BLEND(a,b) {pfx}_mask_blend_epi64(0xcc,(a),(b))")
            self.emit(f"#define DOUBLE_ODD(a) {pfx}_mask_add_epi64((a),0xcc,(a),(a))")
            args = ",".join(["(long long)(hi)", "(long long)(lo)"] * (self.lanes // 2))
            instr = "set_epi64" if self.bits == 512 else "set_epi64x"
            self.emit(f"#define PAIR(lo,hi) {pfx}_{instr}({args})\n")

        def pair(self, lo, hi):
            return f"PAIR(UINT64_C(0x{lo:x}),UINT64_C(0x{hi:x}))"

        @staticmethod
        def pos(digit):
            return 4 * (digit // 8) + digit % 4

        @staticmethod
        def parity(digit):
            return (digit // 4) % 2

        def digit_mask(self, digit):
            return "ODD" if self.parity(digit) else "EVEN"

        def carry(self, z, digit, signed=False, trim=False):
            src, dst = self.pos(digit), self.pos(digit+1)
            value = f"{'SAR' if signed else 'SHR'}({z}[{src}],{self.w})"
            if self.parity(digit) != self.parity(digit+1):
                value = f"SWAP({value})"
            self.emit(f"    {z}[{dst}] = MADD({z}[{dst}],{self.digit_mask(digit+1)},{value});")
            if trim:
                self.emit(f"    {z}[{src}] = MAND({z}[{src}],{self.digit_mask(digit)},MASK);")

        def normalize_split(self, z, digits, signed=False, start=0):
            for digit in range(start, start+digits-1):
                self.carry(z, digit, signed, trim=True)

        def add_digit(self, z, digit, value):
            # value is already duplicated across both lanes of each limb pair.
            index = self.pos(digit)
            self.emit(f"    {z}[{index}] = MADD({z}[{index}],{self.digit_mask(digit)},{value});")

        def add_pair(self, z, digit, value):
            # value's even/odd lanes contribute at digit and digit+4.
            if self.parity(digit) == 0:
                index = self.pos(digit)
                self.emit(f"    {z}[{index}] = ADD({z}[{index}],{value});")
            else:
                t = self.temp("shift_pair")
                self.emit(f"    V {t} = SWAP({value});")
                self.add_digit(z, digit, t)
                self.add_digit(z, digit+4, t)

        def add_gap8(self, z, digit, value):
            # A half-product's low/high streams are separated by eight digits.
            if self.parity(digit) == 0:
                self.add_digit(z, digit, value)
                self.add_digit(z, digit+8, f"SWAP({value})")
            else:
                self.add_digit(z, digit, f"SWAP({value})")
                self.add_digit(z, digit+8, value)

        def madd_pair(self, z, digit, a, b, scale=None):
            if self.parity(digit) == 0 and scale is None:
                index = self.pos(digit)
                self.emit(f"    {z}[{index}] = LO({z}[{index}],{a},{b});")
            else:
                t = self.temp("low_pair")
                self.emit(f"    V {t} = LO(ZERO,{a},{b});")
                self.add_pair(z, digit, self.scale(t, scale))
            if self.parity(digit+1) == 0 and self.w == 52 and scale is None:
                index = self.pos(digit+1)
                self.emit(f"    {z}[{index}] = HI({z}[{index}],{a},{b});")
            else:
                t = self.temp("high_pair")
                self.emit(f"    V {t} = HI(ZERO,{a},{b});")
                h = self.scale(t, scale)
                if self.w == 51:
                    h = f"SHL({h},1)"
                self.add_pair(z, digit+1, h)

        def reduce_step_split(self, z, digit):
            u = self.temp("fold")
            imm = 0xf5 if self.parity(digit) else 0xa0
            rhs = f"PERM({z}[{self.pos(digit)}],0x{imm:x})"
            if digit == 7:
                rhs = f"LO(ZERO,{rhs},{self.constant(self.p.mu)})"
            if self.w == 51:
                rhs = f"AND({rhs},MASK)"
            self.emit(f"    V {u} = {rhs};")
            if digit < 7:
                self.carry(z, digit)
                start, constants = digit+1, self.p.digits(self.p.rho)
            else:
                start, constants = 7, self.p.digits(P)
            for j in range(4):
                self.madd_pair(z, start+j, u, self.pair(constants[j],constants[j+4]))
            if digit == 7:
                self.carry(z, 7)

        def reduce_split(self, z):
            for i in range(8):
                self.reduce_step_split(z, i)
            self.normalize_split(z, 8, start=8)
            return f"({z}+4)"

        def load_split(self, name, ptr):
            self.arr(name, 4)
            for i in range(4):
                self.emit(f"    {name}[{i}] = LOAD({ptr}+{i*self.lanes});")

        def store_split(self, value):
            for i in range(4):
                self.emit(f"    STORE(out+{i*self.lanes},{value}[{i}]);")

        def permute_split(self, value, imm):
            result = self.temp("permute")
            self.arr(result, 4)
            for i in range(4):
                self.emit(f"    {result}[{i}] = PERM({value}[{i}],0x{imm:x});")
            return result

        def blend_split(self, even, odd):
            result = self.temp("blend")
            self.arr(result, 4)
            for i in range(4):
                self.emit(f"    {result}[{i}] = BLEND({even}[{i}],{odd}[{i}]);")
            return result

        def prepare_split(self, a, b=None, kind="sum"):
            out = self.temp(kind)
            self.arr(out, 4)
            digits = self.p.digits(16*P)
            for i in range(4):
                c = self.pair(digits[i],digits[i+4])
                if kind == "sum": rhs = f"ADD({a}[{i}],{b}[{i}])"
                elif kind == "difference": rhs = f"SUB(ADD({a}[{i}],{c}),{b}[{i}])"
                elif kind == "negative": rhs = f"SUB({c},{a}[{i}])"
                elif kind == "double": rhs = f"ADD({a}[{i}],{a}[{i}])"
                else: raise ValueError(kind)
                self.emit(f"    {out}[{i}] = {rhs};")
            self.normalize_split(out, 8, signed=kind in ("difference","negative"))
            return out

        def empty_wide(self):
            out = self.temp("packed_wide")
            self.arr(out, 8)
            for i in range(8): self.emit(f"    {out}[{i}] = ZERO;")
            return out

        def square_cross_column(self, a, k):
            lo, hi = self.temp("cross_lo"), self.temp("cross_hi")
            self.emit(f"    V {lo}=ZERO, {hi}=ZERO;")
            for i in range(max(0,k-3), min(3,k)+1):
                j = k-i
                if i > j: continue
                suffix = "_EVEN" if i == j else ""
                self.emit(f"    {lo}=LO{suffix}({lo},{a}[{i}],SWAP({a}[{j}]));")
                self.emit(f"    {hi}=HI{suffix}({hi},{a}[{i}],SWAP({a}[{j}]));")
            # Both halves contribute distinct off-diagonal terms; diagonal is
            # counted only in even lanes. The entire cross product weighs two.
            self.emit(f"    {lo}=ADD({lo},SWAP({lo})); {lo}=ADD({lo},{lo});")
            self.emit(f"    {hi}=ADD({hi},SWAP({hi})); {hi}=ADD({hi},{hi});")
            return lo, hi if self.w == 52 else f"SHL({hi},1)"

        def raw_split(self, terms, inner, symmetric=False, scale=None):
            z = self.empty_wide()
            half_inner = "os" if inner in ("lk","lk_carry") else "comba" if inner in ("kc","kc_carry") else inner
            diagonal = base.raw(self, terms, half_inner, n=4, symmetric=symmetric)
            for j in range(8):
                self.add_gap8(z, j, f"{diagonal}[{j}]")
            if inner in ("lk","kc","lk_carry","kc_carry"):
                carry_special=inner.endswith("_carry")
                assert not carry_special or self.w==52
                middle_terms = []
                for a,b in terms:
                    sums=[]
                    for operand in (a,b):
                        s=self.temp("half_sum")
                        self.arr(s,4 if self.w==51 else 5)
                        for j in range(4): self.emit(f"    {s}[{j}]=ADD({operand}[{j}],SWAP({operand}[{j}]));")
                        if self.w==52:
                            self.emit(f"    {s}[4]=ZERO;")
                            base.normalize(self,s,5)
                        sums.append(s)
                    middle_terms.append(tuple(sums))
                n = 4 if self.w==51 else 5
                middle = self.carry_middle(middle_terms,half_inner) if carry_special else base.raw(self,middle_terms,half_inner,n=n)
                for j in range(2*n):
                    rhs=f"{middle}[{j}]"
                    if j<8:
                        rhs=f"SUB({rhs},ADD({diagonal}[{j}],SWAP({diagonal}[{j}])))"
                    self.add_digit(z,j+4,rhs)
                self.normalize_split(z,16,signed=True)
            elif symmetric:
                previous="ZERO"
                for j in range(7):
                    lo,hi=self.square_cross_column(terms[0][0],j)
                    self.add_digit(z,j+4,f"ADD({lo},{previous})")
                    previous=hi
                self.add_digit(z,11,previous)
            else:
                crossed=[]
                for a,b in terms:
                    bs=self.permute_split(b,0xb1)
                    crossed.append((a,bs))
                cross=base.raw(self,crossed,half_inner,n=4)
                for j in range(8):
                    self.add_digit(z,j+4,f"ADD({cross}[{j}],SWAP({cross}[{j}]))")
            if scale:
                for j in range(8): self.emit(f"    {z}[{j}]={self.scale(f'{z}[{j}]',scale)};")
            return z

        def product_split(self, terms, inner, placement="separate", symmetric=False, scale=None):
            if placement=="separate":
                return self.reduce_split(self.raw_split(terms,inner,symmetric,scale))
            assert inner in ("os","comba")
            z=self.empty_wide()
            if inner=="os":
                assert not symmetric
                for i in range(8):
                    for a,b in terms:
                        av=self.temp("row_digit")
                        self.emit(f"    V {av}=PERM({a}[{i%4}],0x{'a0' if i<4 else 'f5'});")
                        for j in range(4): self.madd_pair(z,i+j,av,f"{b}[{j}]",scale)
                    self.reduce_step_split(z,i)
            else:
                crossed=[]
                if not symmetric:
                    for a,b in terms: crossed.append((a,self.permute_split(b,0xb1)))
                for k in range(11):
                    if k<=6:
                        lo,hi=self.column(terms,4,k,symmetric,scale)
                        self.add_gap8(z,k,lo)
                        self.add_gap8(z,k+1,hi)
                    if k>=4:
                        if symmetric:
                            lo,hi=self.square_cross_column(terms[0][0],k-4)
                        else:
                            lo,hi=self.column(crossed,4,k-4,scale=scale)
                            lo=f"ADD({lo},SWAP({lo}))"
                            hi=f"ADD({hi},SWAP({hi}))"
                        self.add_digit(z,k,lo)
                        self.add_digit(z,k+1,hi)
                    if k<8: self.reduce_step_split(z,k)
            self.normalize_split(z,8,start=8)
            return f"({z}+4)"

        def kernel(self,row):
            if row["implementation_kind"]=="adapter":
                self.adapter(row)
                return
            self.serial=0
            inner,placement,org=row["inner"],row["placement"],row["organization"]
            sqr=row["operation"]=="sqr"
            self.emit(f"void {row['symbol']}(uint64_t *out,const uint64_t *a,const uint64_t *b)\n{{")
            self.load_split("a0","a")
            if sqr: self.emit("    (void)b;")
            else: self.load_split("b0","b")
            if row["components"]==1:
                result=self.product_split([("a0","a0" if sqr else "b0")],inner,placement,symmetric=org=="symmetric")
            else:
                ar,ai=self.permute_split("a0",0x44),self.permute_split("a0",0xee)
                if sqr:
                    s=self.prepare_split(ar,ai)
                    d=self.prepare_split(ar,ai,"difference")
                    if org=="two_product_input_double":
                        aa,scale=self.prepare_split(ar,kind="double"),None
                    else: aa,scale=ar,"odd"
                    x,y=self.blend_split(s,aa),self.blend_split(d,ai)
                    result=self.product_split([(x,y)],inner,placement,scale=scale)
                else:
                    bs=self.permute_split("b0",0x4e)
                    an=self.prepare_split(ai,kind="negative")
                    adj=self.blend_split(an,ai)
                    result=self.product_split([(ar,"b0"),(adj,bs)],inner,placement)
            self.store_split(result)
            self.emit("}\n")

        def adapter(self,row):
            target=(f"avxpos4_r{self.w}_fp2_2x2x1_{row['operation']}_"
                    f"{row['organization']}_{row['inner']}_{row['placement']}")
            self.emit(f"extern void {target}(uint64_t *,const uint64_t *,const uint64_t *);")
            self.emit(f"void {row['symbol']}(uint64_t *out,const uint64_t *a,const uint64_t *b)\n{{")
            sqr=row["operation"]=="sqr"
            self.emit("    uint64_t x[32], r[32];")
            if sqr: self.emit("    (void)b;")
            else: self.emit("    uint64_t y[32];")
            for limb in range(8):
                for instance in range(2):
                    for comp in range(2):
                        src=(limb%4)*8+4*instance+2*comp+limb//4
                        dst=4*limb+2*instance+comp
                        self.emit(f"    x[{dst}]=a[{src}];")
                        if not sqr: self.emit(f"    y[{dst}]=b[{src}];")
            self.emit(f"    {target}(r,x,{'NULL' if sqr else 'y'});")
            for limb in range(8):
                for instance in range(2):
                    for comp in range(2):
                        dst=(limb%4)*8+4*instance+2*comp+limb//4
                        src=4*limb+2*instance+comp
                        self.emit(f"    out[{dst}]=r[{src}];")
            self.emit("}\n")

    return SplitEmitter
