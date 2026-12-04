#!/usr/bin/env python3
"""Two-point Jacobian operation pairing over Fp and packed Fp2.

The shared a=0 Jacobian identities also apply to the G2 twist. G1 uses a
YMM for two operation groups of two Fp; G2 uses a ZMM for two operation
groups of two Fp2. Lone operations use the corresponding narrow kernel.
"""
from gen_kernels import write
from gen_jacobian8 import JacobianEmitter


class Fused2Emitter(JacobianEmitter):
    def __init__(self, group, label):
        super().__init__(52, 256 if group == 1 else 512)
        self.group = group
        self.label = label
        self.half = self.lanes // 2

    def half_duplicate(self, value, half):
        immediate = '44' if half == 0 else 'ee'
        if self.bits == 256:
            return f'_mm256_permutex_epi64({value},0x{immediate})'
        return f'_mm512_shuffle_i64x2({value},{value},0x{immediate})'

    def pair(self, out, a, ah, b, bh):
        for j in range(8):
            x=self.temp('paira');y=self.temp('pairb')
            self.emit(f'    V {x}=LOAD({a}+{self.lanes*j}),{y}=LOAD({b}+{self.lanes*j});')
            if ah == 1:self.emit(f'    {x}={self.half_duplicate(x,1)};')
            if bh == 0:self.emit(f'    {y}={self.half_duplicate(y,0)};')
            mask=((1<<self.half)-1)<<self.half
            self.emit(f'    STORE({out}+{self.lanes*j},{self.intrinsic_prefix}_mask_blend_epi64(0x{mask:02x},{x},{y}));')

    def dup(self, out, a, half):
        for j in range(8):
            x=self.temp('half')
            self.emit(f'    V {x}=LOAD({a}+{self.lanes*j});')
            self.emit(f'    STORE({out}+{self.lanes*j},{self.half_duplicate(x,half)});')

    def single(self, out, a, b, square=False):
        aa=self.temp('narrow_a');bb=self.temp('narrow_b');rr=self.temp('narrow_result')
        count=8*self.half;bits=self.bits//2
        narrow='_mm' if bits == 128 else '_mm256'
        self.emit(f'    uint64_t {aa}[{count}],{bb}[{count}],{rr}[{count}];')
        for j in range(8):
            for dst,src in [(aa,a),(bb,b)]:
                self.emit(f'    {narrow}_storeu_si{bits}((__m{bits}i *)({dst}+{self.half*j}),{narrow}_loadu_si{bits}((const __m{bits}i *)({src}+{self.lanes*j})));')
        tag=f'g{self.group}{"vl" if self.group==1 else "packed"}_{self.label}'
        self.emit(f'    avxpos4_p2_{tag}_{"sqr" if square else "mul"}({rr},{aa},{bb});')
        for j in range(8):
            x=self.temp('single')
            self.emit(f'    __m{bits}i {x}={narrow}_loadu_si{bits}((const __m{bits}i *)({rr}+{self.half*j}));')
            self.emit(f'    STORE({out}+{self.lanes*j},{self.intrinsic_prefix}_broadcast_i64x{self.half}({x}));')

    def zero_mask(self, name, ptr):
        super().zero_mask(name,ptr)
        if self.group == 2:
            self.emit(f'    {name}=({name}&({name}>>1))&0x55;')
            self.emit(f'    {name}|={name}<<1;')

    def start(self, row):
        self.serial=0;self.components=1
        self.emit(f'void {row["symbol"]}(uint64_t *out,const uint64_t *a,const uint64_t *b)\n{{')
        names='u v h r sx zz dr dh dsx t0 t1 t2 t3 t4 t5 x y z x1 y1 c d e f'.split()
        self.emit('    _Alignas(64) uint64_t '+','.join(f'{s}[{self.stride}]' for s in names)+';')
        self.emit('    '+' '.join(f'(void){s};' for s in names))

    def finish(self, addition):
        self.pair('t0','y',0,'x',0)
        if addition:
            self.select('t0','a','t0','binf')
            self.select('z',f'(a+{self.stride})','z','binf')
            self.select('t0','b','t0','ainf')
            self.select('z',f'(b+{self.stride})','z','ainf')
        self.emit(f'    memcpy(out,t0,sizeof(t0));memcpy(out+{self.stride},z,sizeof(z));')
        self.emit('}\n')

    def fused_point(self,row,mul,sqr):
        self.start(row)
        def m(o,a,b):self.emit(f'    {mul}({o},{a},{b});')
        def s(o,a):self.emit(f'    {sqr}({o},{a},{a});')
        if row['operation']=='add':
            self.zero_mask('ainf',f'(a+{self.stride})');self.zero_mask('binf',f'(b+{self.stride})')
            self.dup('x1','a',1);self.dup('y1','a',0)
            self.pair('t0',f'(a+{self.stride})',0,f'(b+{self.stride})',0);s('t0','t0') # Z1² | Z2²
            self.pair('t1','a',1,f'(a+{self.stride})',0)
            self.pair('t2','a',1,f'(b+{self.stride})',0);m('t3','t1','t2') # X1² | Z1Z2
            self.pair('t1','a',0,'b',0)
            self.pair('t2',f'(b+{self.stride})',0,f'(a+{self.stride})',0);m('v','t1','t2')
            self.pair('t2','t0',1,'t0',0);m('v','v','t2') # S1 | S2
            self.pair('t1','a',1,'b',1);m('u','t1','t2') # U1 | U2
            self.dup('h','u',1);self.dup('u','u',0)
            self.linear('sx','u','h')
            self.correct('h','h','u',subtract=True)
            self.dup('r','v',1);self.dup('v','v',0)
            self.correct('r','r','v',subtract=True)
            self.zero_mask('heq','h');self.zero_mask('req','r')
            self.emit('    __mmask8 doubling=heq&req;')
            self.dup('dr','t3',0);self.linear('dr','dr',ac=3)
            self.linear('dh','y1',ac=2);self.linear('dsx','x1',ac=2)
            self.dup('zz','t3',1)
            for out,yes in [('u','x1'),('v','y1'),('h','dh'),('r','dr'),('sx','dsx'),('zz',f'(a+{self.stride})')]:
                self.select(out,yes,out,'doubling')
            self.pair('t0','h',0,'r',0);s('t0','t0') # H² | R²
            self.dup('t1','t0',0);self.pair('t2','sx',0,'h',0)
            m('t2','t1','t2') # H²SX | H³
            self.pair('t4','u',0,'zz',0);self.pair('t5','t0',0,'h',0)
            m('t4','t4','t5') # H²U1 | Z3
            self.dup('z','t4',1)
            self.dup('x','t0',1);self.dup('t1','t2',0)
            self.correct('x','x','t1',subtract=True)
            self.dup('t1','t4',0);self.linear('t1','t1','x',bc=-1,bias=2)
            self.pair('t3','r',0,'t2',1);self.pair('t1','t1',0,'v',0)
            m('t3','t3','t1') # R(H²U1-X3) | H³S1
            self.dup('y','t3',0);self.dup('t1','t3',1)
            self.correct('y','y','t1',subtract=True)
            self.finish(True)
        elif row['operation']=='add_unequal':
            self.zero_mask('ainf',f'(a+{self.stride})');self.zero_mask('binf',f'(b+{self.stride})')
            self.pair('t0',f'(a+{self.stride})',0,f'(b+{self.stride})',0);s('t1','t0') # Z1² | Z2²
            m('t2','t0','t1') # Z1³ | Z2³
            self.pair('t3','b',0,'a',0);m('v','t3','t2') # S2 | S1
            self.pair('t2','t1',1,'t1',0)
            self.pair('t3','a',1,'b',1);m('u','t3','t2') # U1 | U2
            self.dup('h','u',1);self.dup('u','u',0)
            self.linear('h','h','u',bc=-1,bias=2) # H<4p
            self.dup('r','v',0);self.dup('v','v',1)
            self.linear('r','r','v',bc=-1,bias=2)
            self.linear('r','r',ac=2) # R'=2R<8p
            self.linear('t2','h',ac=2);self.pair('t2','t2',0,'r',0)
            s('t2','t2') # I=4H² | F=R'²
            self.dup('t3','t2',0);self.pair('t4','h',0,'u',0)
            m('t4','t3','t4') # J=4H³ | D=4H²U1
            self.dup('d','t4',1);self.dup('f','t2',1);self.dup('c','t4',0)
            self.mod_many('x',[('f',1),('c',-1),('d',-2)],bias=6,bound=8)
            self.linear('zz',f'(a+{self.stride})',f'(b+{self.stride})')
            self.pair('t2','v',0,'zz',0);self.pair('t3','c',0,'zz',0)
            m('t2','t2','t3') # S1J | (Z1+Z2)², both lanes useful
            self.dup('c','t2',0);self.dup('zz','t2',1)
            self.dup('t3','t1',0);self.dup('t5','t1',1)
            self.many('zz',[('zz',1),('t3',-1),('t5',-1)],bias=4)
            self.linear('t3','d','x',bc=-1,bias=2)
            self.pair('t3','zz',0,'t3',0);self.pair('t4','h',0,'r',0)
            m('t3','t3','t4') # Z3=2Z1Z2H | R'(D-X3)
            self.dup('z','t3',0);self.dup('y','t3',1)
            self.mod_many('y',[('y',1),('c',-2)],bias=4,bound=6)
            self.finish(True)
        else:
            self.emit('    (void)b;')
            self.dup('x1','a',1);self.dup('y1','a',0)
            s('t0','a') # B=Y² | A=X²
            self.dup('c','t0',0);self.dup('e','t0',1)
            self.linear('e','e',ac=3) # E=3A<6p
            formula=row['formula']
            if formula=='fused_2m5s':
                self.linear('t1','x1','c')
                self.pair('t1','c',0,'t1',0);s('t1','t1') # C=B² | W=(X+B)²
                self.dup('c','t1',0);self.dup('d','t1',1);self.dup('t2','t0',1)
                self.mod_many('d',[('d',2),('t2',-2),('c',-2)],bias=8,bound=12)
                # F is the one unpaired square in the original 2M5S mapping.
                self.single('f','e','e',square=True)
                self.mod_many('x',[('f',1),('d',-2)],bias=4,bound=6)
                self.linear('t1','d','x',bc=-1,bias=2)
                self.linear('t2',f'(a+{self.stride})',ac=2)
                self.pair('t1','t1',0,'t2',0);self.pair('t2','e',0,'y1',0)
                m('t1','t1','t2') # E(D-X) | Z3
                self.dup('z','t1',1);self.dup('y','t1',0)
                self.mod_many('y',[('y',1),('c',-8)],bias=16,bound=18)
            else:
                self.linear('t1','x1',ac=4);self.linear('t2','y1',ac=2)
                self.pair('t1','t1',0,'t2',0);self.pair('t2','c',0,f'(a+{self.stride})',0)
                m('t1','t1','t2') # D=4XB | Z3
                self.dup('d','t1',0);self.dup('z','t1',1)
                if formula=='fused_3m4s':
                    self.pair('t2','c',0,'e',0);s('t2','t2') # C=B² | F=E²
                    self.dup('c','t2',0);self.dup('f','t2',1)
                else:self.single('f','e','e',square=True)
                self.mod_many('x',[('f',1),('d',-2)],bias=4,bound=6)
                self.linear('t1','d','x',bc=-1,bias=2)
                if formula=='fused_3m4s':
                    self.single('y','e','t1')
                    self.mod_many('y',[('y',1),('c',-8)],bias=16,bound=18)
                else:
                    # Two products for the two-point Y SOP occupy both operation groups of
                    # lanes, followed by an explicit modular sum (two REDCs).
                    self.linear('t2','c',ac=-8,bias=16)
                    self.pair('t2','e',0,'t2',0);self.pair('t1','t1',0,'c',0)
                    m('t1','t2','t1')
                    self.dup('y','t1',0);self.dup('t2','t1',1)
                    self.correct('y','y','t2')
            self.finish(False)


def generate_fused(check, rows, fields):
    for group in (1,2):
        for label in ('comba','os'):
            e=Fused2Emitter(group,label);e.preamble()
            e.lines[0]='/* Generated by scripts/gen_point2_fused.py. */'
            e.emit('#include "avxpos4_point2.h"\n#include <string.h>')
            fieldtag=f'g{group}{"vl" if group==1 else "packed"}_{label}'
            mul=f'avxpos4_p4_{fieldtag}_mul';sqr=f'avxpos4_p4_{fieldtag}_sqr';sop=f'avxpos4_p4_{fieldtag}_sop'
            for name in [mul,sqr,f'avxpos4_p2_{fieldtag}_mul',f'avxpos4_p2_{fieldtag}_sqr']:
                e.emit(f'extern void {name}(uint64_t *,const uint64_t *,const uint64_t *);')
            tag=f'g{group}fused_{label}'
            fields.append(dict(name=tag,group=group,layout=2,words=32*group,mul=mul,sqr=sqr,sop=sop))
            for operation,formula in [('add','fused_unified'),('add_unequal','fused_unequal_zsum'),
                                      ('double','fused_2m5s'),('double','fused_3m4s'),('double','fused_sop1')]:
                name=f'r52_g{group}_2_{tag}_{formula}'
                row=dict(name=name,symbol='avxpos4_'+name,group=group,layout=2,words=64*group,
                         coordinates='jacobian',operation=operation,formula=formula,schedule=tag)
                e.fused_point(row,mul,sqr);rows.append(row)
            write(f'src/generated/point2_{tag}.c','\n'.join(e.lines),check)
