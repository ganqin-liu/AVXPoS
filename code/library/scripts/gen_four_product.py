"""Four parallel Fp products followed by Fp2 recombination modulo 2p.

The sparse operand storage has two meaningful component slots per instance;
all arithmetic lanes carry a real product. Useful instance counts remain two
(2x4x1) or one (1x4x2). Ignored input slots need not be zero; output slots are.
"""
from field_model import P


def four_product_emitter(base, split):
    class FourProductEmitter(base):
        def preamble(self):
            super().preamble()
            self.emit(f"#define FOUR_IMAG 0x{'f0' if split else 'cc'}")
            self.emit(f"#define FOUR_KEEP 0x{'33' if split else '55'}")
            self.emit("#define FOUR_BLEND(a,b) _mm512_mask_blend_epi64(FOUR_IMAG,(a),(b))")
            self.emit("#define FOUR_ZERO(a) _mm512_maskz_mov_epi64(FOUR_KEEP,(a))\n")

        def full_permute(self, value, indices):
            result=self.temp("cross_permute")
            self.arr(result,4)
            vector="_mm512_set_epi64("+",".join(str(i) for i in reversed(indices))+")"
            for j in range(4):
                self.emit(f"    {result}[{j}]=_mm512_permutexvar_epi64({vector},{value}[{j}]);")
            return result

        def kernel(self,row):
            self.serial=0
            sqr=row["operation"]=="sqr"
            self.emit(f"void {row['symbol']}(uint64_t *out,const uint64_t *a,const uint64_t *b)\n{{")
            if split: self.load_split("a0","a")
            else: self.load("a0","a")
            if sqr:
                self.emit("    (void)b;")
                other="a0"
            else:
                if split: self.load_split("b0","b")
                else: self.load("b0","b")
                other="b0"
            if split:
                ap=self.permute_split("a0",0x44)
                bp=self.full_permute(other,[0,1,4,5,0,1,4,5])
                products=self.product_split([(ap,bp)],row["inner"])
                x=self.full_permute(products,[0,1,0,1,2,3,2,3])
                y=self.full_permute(products,[6,7,6,7,4,5,4,5])
            else:
                ap=self.permute("a0",0xa0)
                bp=self.permute(other,0x88)
                products=self.product([(ap,bp)],row["inner"])
                x=self.permute(products,0x50)
                y=self.permute(products,0xaf)
            result=self.temp("mix")
            n=4 if split else 8
            digits=self.p.digits(2*P)
            constants=[self.pair(digits[j],digits[j+4]) for j in range(4)] if split else [self.constant(d) for d in digits]
            self.arr(result,n)
            for j,c in enumerate(constants):
                self.emit(f"    {result}[{j}]=FOUR_BLEND(SUB({x}[{j}],{y}[{j}]),SUB(ADD({x}[{j}],{y}[{j}]),{c}));")
            if split:
                self.normalize_split(result,8,signed=True)
                top=f"PERM({result}[3],0xf5)"
            else:
                self.normalize(result,8,signed=True)
                top=f"{result}[7]"
            sign=self.temp("negative_mask")
            self.emit(f"    V {sign}=SAR({top},63);")
            for j,c in enumerate(constants):
                self.emit(f"    {result}[{j}]=ADD({result}[{j}],AND({sign},{c}));")
            if split: self.normalize_split(result,8)
            else: self.normalize(result,8)
            for j in range(n):
                self.emit(f"    STORE(out+{j*8},FOUR_ZERO({result}[{j}]));")
            self.emit("}\n")

    return FourProductEmitter
