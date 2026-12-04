#!/usr/bin/env python3
"""R52 port of the four-G1, two-products-in-eight-lanes Jacobian mapping.

The original R48 reference remains read-only. Reuse its useful operation
pairing and point state; use normalized R52 helpers and complete H/R masks.
"""
from gen_kernels import write
from gen_jacobian8 import JacobianEmitter


class FusedEmitter(JacobianEmitter):
    def pair(self, out, a, ah, b, bh):
        """[four values from a's half ah | four values from b's half bh]."""
        for j in range(8):
            x=self.temp('paira');y=self.temp('pairb')
            self.emit(f'    V {x}=LOAD({a}+{8*j}),{y}=LOAD({b}+{8*j});')
            if ah==1: self.emit(f'    {x}=_mm512_shuffle_i64x2({x},{x},0xee);')
            if bh==0: self.emit(f'    {y}=_mm512_shuffle_i64x2({y},{y},0x44);')
            self.emit(f'    STORE({out}+{8*j},_mm512_mask_blend_epi64(0xf0,{x},{y}));')

    def dup(self,out,a,half):
        for j in range(8):
            x=self.temp('half')
            self.emit(f'    V {x}=LOAD({a}+{8*j});')
            self.emit(f'    STORE({out}+{8*j},_mm512_shuffle_i64x2({x},{x},0x{("44","ee")[half]}));')

    def single(self,out,a,b,square=False):
        """A genuinely lone four-lane operation uses the VL kernel."""
        aa=self.temp('vl_a');bb=self.temp('vl_b');rr=self.temp('vl_r')
        self.emit(f'    uint64_t {aa}[32],{bb}[32],{rr}[32];')
        for j in range(8):
            self.emit(f'    _mm256_storeu_si256((__m256i *)({aa}+{4*j}),_mm256_loadu_si256((const __m256i *)({a}+{8*j})));')
            self.emit(f'    _mm256_storeu_si256((__m256i *)({bb}+{4*j}),_mm256_loadu_si256((const __m256i *)({b}+{8*j})));')
        self.emit(f'    avxpos4_p4_g1vl_comba_{"sqr" if square else "mul"}({rr},{aa},{bb});')
        for j in range(8):
            x=self.temp('vl_result')
            self.emit(f'    __m256i {x}=_mm256_loadu_si256((const __m256i *)({rr}+{4*j}));')
            self.emit(f'    STORE({out}+{8*j},_mm512_broadcast_i64x4({x}));')

    def start(self,row):
        self.serial=0;self.components=1
        self.emit(f'void {row["symbol"]}(uint64_t *out,const uint64_t *a,const uint64_t *b)\n{{')
        names='u v h r sx zz dr dh dsx t0 t1 t2 t3 t4 t5 x y z x1 y1 c d e f'.split()
        self.emit('    _Alignas(64) uint64_t '+','.join(f'{s}[64]' for s in names)+';')
        self.emit('    '+' '.join(f'(void){s};' for s in names))

    def finish(self,addition):
        self.pair('t0','y',0,'x',0)
        if addition:
            # Consume both input states completely before writing either output.
            self.select('t0','a','t0','binf')
            self.select('z','(a+64)','z','binf')
            self.select('t0','b','t0','ainf')
            self.select('z','(b+64)','z','ainf')
        self.emit('    memcpy(out,t0,sizeof(t0));memcpy(out+64,z,sizeof(z));')
        self.emit('}\n')

    def fused_point(self,row,mul,sqr):
        self.start(row)
        def m(o,a,b):self.emit(f'    {mul}({o},{a},{b});')
        def s(o,a):self.emit(f'    {sqr}({o},{a},{a});')
        if row['operation']=='add':
            self.zero_mask('ainf','(a+64)');self.zero_mask('binf','(b+64)')
            self.dup('x1','a',1);self.dup('y1','a',0)
            self.pair('t0','(a+64)',0,'(b+64)',0);s('t0','t0') # Z1² | Z2²
            self.pair('t1','a',1,'(a+64)',0)
            self.pair('t2','a',1,'(b+64)',0);m('t3','t1','t2') # X1² | Z1Z2
            self.pair('t1','a',0,'b',0)
            self.pair('t2','(b+64)',0,'(a+64)',0);m('v','t1','t2')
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
            for out,yes in [('u','x1'),('v','y1'),('h','dh'),('r','dr'),('sx','dsx'),('zz','(a+64)')]:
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
            self.zero_mask('ainf','(a+64)');self.zero_mask('binf','(b+64)')
            self.pair('t0','(a+64)',0,'(b+64)',0);s('t1','t0') # Z1² | Z2²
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
            self.linear('zz','(a+64)','(b+64)')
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
                self.linear('t2','(a+64)',ac=2)
                self.pair('t1','t1',0,'t2',0);self.pair('t2','e',0,'y1',0)
                m('t1','t1','t2') # E(D-X) | Z3
                self.dup('z','t1',1);self.dup('y','t1',0)
                self.mod_many('y',[('y',1),('c',-8)],bias=16,bound=18)
            else:
                self.linear('t1','x1',ac=4);self.linear('t2','y1',ac=2)
                self.pair('t1','t1',0,'t2',0);self.pair('t2','c',0,'(a+64)',0)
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
                    # Two products for the four-point Y SOP occupy all eight
                    # lanes, followed by an explicit modular sum (two REDCs).
                    self.linear('t2','c',ac=-8,bias=16)
                    self.pair('t2','e',0,'t2',0);self.pair('t1','t1',0,'c',0)
                    m('t1','t2','t1')
                    self.dup('y','t1',0);self.dup('t2','t1',1)
                    self.correct('y','y','t2')
            self.finish(False)


def generate_fused(check):
    rows=[]
    for label,inner,placement in [('comba','comba','separate'),('os','os','interleaved')]:
        e=FusedEmitter(52,512);e.preamble()
        e.lines[0]='/* Generated by scripts/gen_point4_fused.py. */'
        e.emit('#include "avxpos4_point4.h"\n#include <string.h>')
        mul=f'avxpos4_p4_fused_{label}_mul8'
        sqr='avxpos4_r52_fp_8x1_sqr_symmetric_comba_separate'
        e.kernel(dict(symbol=mul,inner=inner,placement=placement,organization='product',
                      operation='mul',paired=False,components=1))
        for name in [sqr,'avxpos4_p4_g1vl_comba_mul','avxpos4_p4_g1vl_comba_sqr']:
            e.emit(f'extern void {name}(uint64_t *,const uint64_t *,const uint64_t *);')
        for operation,formula in [('add','fused_unified'),('add_unequal','fused_unequal_zsum'),
                                   ('double','fused_2m5s'),('double','fused_3m4s'),('double','fused_sop1')]:
            name=f'r52_g1_4_fused_{label}_{formula}'
            row=dict(name=name,symbol='avxpos4_'+name,group=1,layout=2,words=128,
                     coordinates='jacobian',operation=operation,formula=formula,schedule='fused_'+label)
            e.fused_point(row,mul,sqr);rows.append(row)
        write(f'src/generated/point4_fused_{label}.c','\n'.join(e.lines),check)
    return rows
