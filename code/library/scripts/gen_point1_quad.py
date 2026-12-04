#!/usr/bin/env python3
"""Four FIELD operations of one point, following the old single-point map.

The public state stays [Y,X],[Z,Z]. Four independent Fp operations use YMM;
four Fp2 operations use ZMM. Dependency tails narrow back to two or one
operations. Every quad below has four useful outputs, never padded points.
"""
from gen_kernels import write
from gen_point1 import Fused1Emitter


class QuadEmitter(Fused1Emitter):
    def qpack(self, out, entries):
        assert len(entries)==4
        for j in range(8):
            vs=[]
            for slot,(src,h) in enumerate(entries):
                v=self.temp('qsource');vs.append(v)
                self.emit(f'    V {v}=LOAD({src}+{self.lanes*j});')
                if h!=slot%2: # low source needs low half; high needs high
                    self.emit(f'    {v}={self.half_duplicate(v,h)};')
            lo,hi=self.temp('qlo'),self.temp('qhi')
            mask=((1<<self.half)-1)<<self.half
            self.emit(f'    V {lo}={self.intrinsic_prefix}_mask_blend_epi64({mask},{vs[0]},{vs[1]});')
            self.emit(f'    V {hi}={self.intrinsic_prefix}_mask_blend_epi64({mask},{vs[2]},{vs[3]});')
            if self.group==1:
                rhs=f'_mm256_inserti128_si256(_mm256_castsi128_si256({lo}),{hi},1)'
                self.emit(f'    _mm256_storeu_si256((__m256i *)({out}+{4*j}),{rhs});')
            else:
                rhs=f'_mm512_inserti64x4(_mm512_castsi256_si512({lo}),{hi},1)'
                self.emit(f'    _mm512_storeu_si512((void *)({out}+{8*j}),{rhs});')

    def qpair(self, out, src, a, b):
        for j in range(8):
            q=self.temp('quad')
            if self.group==1:
                imm=a|(b<<2)|(a<<4)|(b<<6)
                self.emit(f'    __m256i {q}=_mm256_loadu_si256((const __m256i *)({src}+{4*j}));')
                rhs=f'_mm256_castsi256_si128(_mm256_permutex_epi64({q},0x{imm:02x}))'
            else:
                slots=[2*a,2*a+1,2*b,2*b+1]*2
                indices=','.join(str(v) for v in reversed(slots))
                self.emit(f'    __m512i {q}=_mm512_loadu_si512((const void *)({src}+{8*j}));')
                rhs=f'_mm512_castsi512_si256(_mm512_permutexvar_epi64(_mm512_set_epi64({indices}),{q}))'
            self.emit(f'    STORE({out}+{self.lanes*j},{rhs});')

    def qdup(self, out, src, slot):
        self.qpair(out,src,slot,slot)

    def quad_point(self, row, mul, sqr):
        self.start(row)
        self.emit('    _Alignas(64) uint64_t '+','.join(f'{s}[{2*self.stride}]' for s in ('qa','qb','qc','qd'))+';')
        self.emit('    (void)qa;(void)qb;(void)qc;(void)qd;')
        z1,z2=f'(a+{self.stride})',f'(b+{self.stride})'
        wide=f'avxpos4_p4_g{self.group}{"vl" if self.group==1 else "packed"}_{self.label}'
        def qm(o,aa,bb):
            self.qpack('qa',aa);self.qpack('qb',bb)
            self.emit(f'    {wide}_mul({o},qa,qb);')
        def qs(o,aa):
            self.qpack('qa',aa);self.emit(f'    {wide}_sqr({o},qa,qa);')
        def m(o,aa,bb):self.emit(f'    {mul}({o},{aa},{bb});')
        def s(o,aa):self.emit(f'    {sqr}({o},{aa},{aa});')
        op=row['operation']
        if op=='add':
            self.zero_mask('ainf',z1);self.zero_mask('binf',z2)
            # A=[Z1²,Z2²,X1²,Z1Z2]. All four products feed the result.
            qm('qc',[(z1,0),(z2,0),('a',1),(z1,0)],
                    [(z1,0),(z2,0),('a',1),(z2,0)])
            self.qpair('t0','qc',0,1);self.qpair('t1','qc',2,3)
            # B=[Y2Z1,Y1Z2,U1,U2].
            qm('qd',[('b',0),('a',0),('a',1),('b',1)],
                    [(z1,0),(z2,0),('t0',1),('t0',0)])
            self.qpair('v','qd',0,1);self.qdup('u','qd',2);self.qdup('h','qd',3)
            self.linear('sx','u','h');self.correct('h','h','u',subtract=True)
            self.zero_mask('heq','h')
            self.dup('x1','a',1);self.dup('y1','a',0)
            self.linear('dh','y1',ac=2);self.dup('zz','t1',1)
            self.select('h','dh','h','heq');self.select('zz',z1,'zz','heq')
            # Speculate the doubling H when U1==U2. Full equality becomes
            # known after this useful quartet; inverse points are masked below.
            qm('qd',[('v',0),('v',1),('h',0),('zz',0)],
                    [('t0',0),('t0',1),('h',0),('h',0)])
            self.qdup('r','qd',0);self.qdup('v','qd',1)
            self.correct('r','r','v',subtract=True);self.zero_mask('req','r')
            self.emit('    __mmask8 inverse=heq&~req;')
            self.dup('dr','t1',0);self.linear('dr','dr',ac=3)
            self.linear('dsx','x1',ac=2)
            for out,yes in [('r','dr'),('v','y1'),('u','x1'),('sx','dsx')]:self.select(out,yes,out,'heq')
            self.qdup('t2','qd',2);self.qdup('z','qd',3)
            # D=[H³,H²U,R²,H²Sx].
            qm('qd',[('h',0),('u',0),('r',0),('sx',0)],
                    [('t2',0),('t2',0),('r',0),('t2',0)])
            self.qdup('c','qd',0);self.qdup('d','qd',1)
            self.qdup('x','qd',2);self.qdup('t2','qd',3)
            self.correct('x','x','t2',subtract=True)
            self.linear('t2','d','x',bc=-1,bias=2)
            self.pair('t3','r',0,'c',0);self.pair('t2','t2',0,'v',0)
            m('t3','t3','t2');self.dup('y','t3',0);self.dup('t2','t3',1)
            self.correct('y','y','t2',subtract=True)
            # Z=0 suffices for Jacobian infinity. Input-infinity selections
            # in finish must take precedence over this finite-inverse mask.
            self.emit('    memset(t2,0,sizeof(t2));')
            self.select('z','t2','z','inverse');self.finish(True)
        elif op=='add_unequal':
            self.zero_mask('ainf',z1);self.zero_mask('binf',z2)
            # A=[Z1²,Z2²,Y1Z2,Y2Z1].
            qm('qc',[(z1,0),(z2,0),('a',0),('b',0)],
                    [(z1,0),(z2,0),(z2,0),(z1,0)])
            self.qpair('t0','qc',0,1);self.qpair('t1','qc',2,3)
            # B=[U2,U1,S1,S2].
            qm('qd',[('b',1),('a',1),('t1',0),('t1',1)],
                    [('t0',0),('t0',1),('t0',1),('t0',0)])
            self.qdup('h','qd',0);self.qdup('u','qd',1)
            self.qdup('v','qd',2);self.qdup('r','qd',3)
            self.linear('sx','h','u')
            self.correct('h','h','u',subtract=True);self.correct('r','r','v',subtract=True)
            # C=[H²,S1H,Z1Z2,R²].
            qm('qc',[('h',0),('v',0),(z1,0),('r',0)],
                    [('h',0),('h',0),(z2,0),('r',0)])
            self.qdup('t0','qc',0);self.qdup('t1','qc',1)
            self.qdup('zz','qc',2);self.qdup('f','qc',3)
            # D=[U1H²,S1H³,Z1Z2H,SxH²].
            qm('qd',[('u',0),('t1',0),('zz',0),('sx',0)],
                    [('t0',0),('t0',0),('h',0),('t0',0)])
            self.qdup('d','qd',0);self.qdup('c','qd',1)
            self.qdup('z','qd',2);self.qdup('t0','qd',3)
            self.correct('x','f','t0',subtract=True)
            self.linear('t0','d','x',bc=-1,bias=2)
            self.single('y','r','t0');self.correct('y','y','c',subtract=True)
            self.finish(True)
        else:
            self.emit('    (void)b;')
            self.dup('x1','a',1);self.dup('y1','a',0)
            if row['formula']=='quad_double_zsum':
                self.linear('t0','y1',z1)
                # [X²,Y²,Z²,(Y+Z)²] as in the old double_v3.
                qs('qc',[('x1',0),('y1',0),(z1,0),('t0',0)])
                self.qdup('e','qc',0);self.qdup('c','qc',1)
                self.qdup('t0','qc',2);self.qdup('z','qc',3)
                self.mod_many('z',[('z',1),('c',-1),('t0',-1)],bias=4,bound=6)
                self.linear('e','e',ac=3);self.linear('c','c',ac=2)
                self.linear('t0','x1',ac=2)
                self.pair('t0','e',0,'t0',0);self.pair('t1','e',0,'c',0)
                m('t0','t0','t1');self.dup('f','t0',0);self.dup('d','t0',1)
                self.mod_many('x',[('f',1),('d',-2)],bias=4,bound=6)
                self.linear('t0','d','x',bc=-1,bias=2)
                self.pair('t0','t0',0,'c',0);self.pair('t1','e',0,'c',0)
                m('t0','t0','t1');self.dup('y','t0',0);self.dup('c','t0',1)
                self.mod_many('y',[('y',1),('c',-2)],bias=4,bound=6)
            else:
                s('t0','a');self.dup('c','t0',0);self.dup('e','t0',1)
                self.linear('e','e',ac=3);self.linear('t0','x1',ac=4)
                self.linear('t1','y1',ac=2)
                # [E²,4XY²,Y^4,2YZ], four useful products.
                qm('qc',[('e',0),('t0',0),('c',0),('t1',0)],
                        [('e',0),('c',0),('c',0),(z1,0)])
                self.qdup('f','qc',0);self.qdup('d','qc',1)
                self.qdup('c','qc',2);self.qdup('z','qc',3)
                self.mod_many('x',[('f',1),('d',-2)],bias=4,bound=6)
                self.linear('t0','d','x',bc=-1,bias=2)
                self.single('y','e','t0')
                self.mod_many('y',[('y',1),('c',-8)],bias=16,bound=18)
            self.finish(False)


def generate_quad(check, rows, fields):
    for group in (1,2):
        for label in ('comba','os'):
            e=QuadEmitter(group,label);e.preamble()
            e.lines[0]='/* Generated by scripts/gen_point1_quad.py. */'
            e.emit('#include "avxpos4_point1.h"\n#include <string.h>')
            fieldtag=f'g{group}{"vl" if group==1 else "packed"}_{label}'
            mul,sqr=(f'avxpos4_p2_{fieldtag}_{op}' for op in ('mul','sqr'))
            wide=[f'avxpos4_p4_{fieldtag}_{op}' for op in ('mul','sqr','sop')]
            names=[mul,sqr,*wide[:2]]
            if group==2:names += [f'avxpos4_p1_g2single_{label}_{op}' for op in ('mul','sqr')]
            for name in names:e.emit(f'extern void {name}(uint64_t *,const uint64_t *,const uint64_t *);')
            tag=f'g{group}quad_{label}'
            fields.append(dict(name=tag,group=group,layout=2,words=32*group,mul=wide[0],sqr=wide[1],sop=wide[2]))
            for op,formula in [('add','quad_unified'),('add_unequal','quad_unequal'),
                               ('double','quad_double_zsum'),('double','quad_double_direct')]:
                name=f'r52_g{group}_1_{tag}_{formula}'
                row=dict(name=name,symbol='avxpos4_'+name,group=group,layout=2,words=32*group,
                         coordinates='jacobian',operation=op,formula=formula,schedule=tag)
                e.quad_point(row,mul,sqr);rows.append(row)
            write(f'src/generated/point1_{tag}.c','\n'.join(e.lines),check)
