/* Original R48 coefficient graphs with the AVXPOS4 R52 field implementation.
 * BLST-derived formulas: Copyright Supranational LLC; Apache-2.0.
 * See third_party/blst/LICENSE and reference/r48_pairing_layout.json. */
#include "pairing_r52_layout_field.h"
#include "generated/pairing_r52_layout_graphs.h"

static void d_pack(fp2_4x2x1w o,const r52_fp2 *a,const r52_fp2 *b,
                   const r52_fp2 *c,const r52_fp2 *d)
{
    for(unsigned j=0;j<8;++j) o[j]=_mm512_setr_epi64(a->v[2*j],a->v[2*j+1],
        b->v[2*j],b->v[2*j+1],c->v[2*j],c->v[2*j+1],d->v[2*j],d->v[2*j+1]);
}
/* Two Fp2 in the non-split YMM fp2_2x2x1 layout: [a.re,a.im,b.re,b.im]. */
static void y_pack(fp2_2x2x1w o,const r52_fp2 *a,const r52_fp2 *b)
{
    for(unsigned j=0;j<8;++j) o[j]=_mm256_setr_epi64x((long long)a->v[2*j],(long long)a->v[2*j+1],
        (long long)b->v[2*j],(long long)b->v[2*j+1]);
}
static void d_get(r52_fp2 *o,const fp2_4x2x1w a,unsigned slot)
{ for(unsigned j=0;j<8;++j) for(unsigned h=0;h<2;++h) o->v[2*j+h]=C(a)[8*j+2*slot+h]; }
static void y_get(r52_fp2 *o,const fp2_2x2x1w a,unsigned slot)
{ for(unsigned j=0;j<8;++j) for(unsigned h=0;h<2;++h) o->v[2*j+h]=C(a)[4*j+2*slot+h]; }

void r52_line_double_layout(r52_fp6 *line,r52_g2 *o,const r52_g2 *in)
{
    fp2_4x2x1w xyz,l0,l12,x,y,z;r52_g2 result;r52_fp6 l;
    d_pack(xyz,&in->y,&in->z,&in->x,&in->y);
    line_dbl_vec_v2(l0,l12,x,y,z,xyz);
    d_get(&l.c[0],l0,1);d_get(&l.c[1],l12,2);d_get(&l.c[2],l12,1);
    d_get(&result.x,x,3);d_get(&result.y,y,3);d_get(&result.z,z,0);
    *o=result;*line=l;
}
void r52_line_add_layout(r52_fp6 *line,r52_g2 *o,const r52_g2 *in,const r52_fp2 q[2])
{
    fp2_2x2x1w xy,zy,qx,l0y,l1,x,z;r52_g2 result;r52_fp6 l;
    y_pack(xy,&in->y,&in->x);y_pack(zy,&q[1],&in->z);y_pack(qx,&q[0],&q[0]);
    line_add_vec_v1(l0y,l1,x,z,xy,zy,qx);
    y_get(&l.c[0],l0y,0);y_get(&l.c[1],l1,0);y_get(&l.c[2],z,1);
    y_get(&result.x,x,1);y_get(&result.y,l0y,1);y_get(&result.z,z,1);
    *o=result;*line=l;
}
/* Line evaluation l1*=-2Px, l2*=2Py as one four-lane Fp product on
 * Y(l1,l2) x Y(-2Px,2Py): R48's add-line evaluation graph
 * (line_by_Px2_2x2x2w, Y form), used for every narrow line. Measured
 * isolated kernels on the reference host: fp_4x1 154.0 vs 2x fp_2x1 2x152.9
 * vs fp_8x1 276.4 cycles (icl-gcc13-vl-carry-summary). */
void r52_line_evaluate(r52_fp6 *line,const r52_fp2 px2[2])
{
    fp2_2x2x1w l,px;y_pack(l,&line->c[1],&line->c[2]);y_pack(px,&px2[0],&px2[1]);
    line_by_Px2_2x2x1w(l,l,px);y_get(&line->c[1],l,0);y_get(&line->c[2],l,1);
}

/* Original mixed resident accumulator: D(a02,a01,a10,a11); the original
 * split S(a00,a12) pair is held as Y(a00,a12). */
static void acc_pack(fp2_4x2x1w d,fp2_2x2x1w s,const r52_fp12 *a)
{
    d_pack(d,&a->c[0].c[2],&a->c[0].c[1],&a->c[1].c[0],&a->c[1].c[1]);
    y_pack(s,&a->c[0].c[0],&a->c[1].c[2]);
}
static void acc_get(r52_fp12 *o,const fp2_4x2x1w d,const fp2_2x2x1w s)
{
    d_get(&o->c[0].c[2],d,0);d_get(&o->c[0].c[1],d,1);
    d_get(&o->c[1].c[0],d,2);d_get(&o->c[1].c[1],d,3);
    y_get(&o->c[0].c[0],s,0);y_get(&o->c[1].c[2],s,1);
}
static void dense_get(r52_fp12 *o,const fp2_4x2x1w a,const fp2_4x2x1w b)
{ for(unsigned j=0;j<3;++j) { d_get(&o->c[0].c[j],a,j);d_get(&o->c[1].c[j],b,j); } }
static void line_pack(fp2_4x2x1w xy,fp2_4x2x1w z,const r52_fp6 *line)
{
    d_pack(xy,&line->c[0],&line->c[1],&line->c[0],&line->c[1]);
    d_pack(z,&line->c[2],&line->c[2],&line->c[2],&line->c[2]);
}
/* Narrow (single-instance) operands are gathered directly from the Fp12, as
 * the submitted R48 sqr_fp12_vector / mul_by_xy00z0_fp12_vector (fp12_tower.c)
 * do; the two-way resident adapters are not used on this path.
 * Square: a0=D(a00,a01,a02,(a12.re,a12.re)), a1=D(a10,a11,a12,(a12.im,a12.im)). */
static void sqr_pack(fp2_4x2x1w a0,fp2_4x2x1w a1,const r52_fp12 *a)
{
    const uint64_t *x00=a->c[0].c[0].v,*x01=a->c[0].c[1].v,*x02=a->c[0].c[2].v;
    const uint64_t *x10=a->c[1].c[0].v,*x11=a->c[1].c[1].v,*x12=a->c[1].c[2].v;
    for(unsigned j=0;j<8;++j) {
        a0[j]=_mm512_setr_epi64(x00[2*j],x00[2*j+1],x01[2*j],x01[2*j+1],
                                x02[2*j],x02[2*j+1],x12[2*j],x12[2*j]);
        a1[j]=_mm512_setr_epi64(x10[2*j],x10[2*j+1],x11[2*j],x11[2*j+1],
                                x12[2*j],x12[2*j+1],x12[2*j+1],x12[2*j+1]);
    }
}
void r52_fp12_sqr_layout(r52_fp12 *o,const r52_fp12 *a)
{
    fp2_4x2x1w a0,a1,r0,r1;
    sqr_pack(a0,a1,a);sqr_fp12_vec_v1(r0,r1,a0,a1);dense_get(o,r0,r1);
}
/* Sparse multiply: a01=D(a00,a01,a10,a11), a2=D(a02,a02,a12,a12). */
void r52_fp12_sparse_layout(r52_fp12 *o,const r52_fp12 *a,const r52_fp6 *line)
{
    fp2_4x2x1w d,a01,a2,b01,b4;fp2_2x2x1w s;
    d_pack(a01,&a->c[0].c[0],&a->c[0].c[1],&a->c[1].c[0],&a->c[1].c[1]);
    d_pack(a2,&a->c[0].c[2],&a->c[0].c[2],&a->c[1].c[2],&a->c[1].c[2]);
    line_pack(b01,b4,line);
    mul_by_xy00z0_fp12_vec_v1(d,s,a01,a2,b01,b4);acc_get(o,d,s);
}
static void mul_split(fp2_2x2x1w r001,fp2_2x2x1w r101,fp2_2x2x1w r2,
                       const r52_fp12 *a,const r52_fp12 *b)
{
    fp2_4x2x1w ab[3];
    for(unsigned j=0;j<3;++j) d_pack(ab[j],&a->c[0].c[j],&b->c[0].c[j],&a->c[1].c[j],&b->c[1].c[j]);
    mul_fp12_vec_v3(r001,r101,r2,ab[0],ab[1],ab[2]);
}
void r52_fp12_mul_layout(r52_fp12 *o,const r52_fp12 *a,const r52_fp12 *b)
{
    fp2_2x2x1w r001,r101,r2;mul_split(r001,r101,r2,a,b);
    y_get(&o->c[0].c[0],r001,0);y_get(&o->c[0].c[1],r001,1);
    y_get(&o->c[1].c[0],r101,0);y_get(&o->c[1].c[1],r101,1);
    y_get(&o->c[0].c[2],r2,0);y_get(&o->c[1].c[2],r2,1);
}
static void cyclo_pack(fp4_1x2x2x1w a,fp4_2x2x2x1w bc,const r52_fp12 *in)
{
    y_pack(a,&in->c[0].c[0],&in->c[1].c[1]);
    d_pack(bc,&in->c[1].c[0],&in->c[0].c[2],&in->c[0].c[1],&in->c[1].c[2]);
}
static void cyclo_get(r52_fp12 *o,const fp4_1x2x2x1w a,const fp4_2x2x2x1w bc)
{
    y_get(&o->c[0].c[0],a,0);y_get(&o->c[1].c[1],a,1);
    d_get(&o->c[1].c[0],bc,0);d_get(&o->c[0].c[2],bc,1);
    d_get(&o->c[0].c[1],bc,2);d_get(&o->c[1].c[2],bc,3);
}
void r52_fp12_cyclo_sqr_n(r52_fp12 *o,const r52_fp12 *in,unsigned count)
{
    if(!count) { *o=*in;return; }
    fp4_1x2x2x1w a;fp4_2x2x2x1w bc;cyclo_pack(a,bc,in);
    for(unsigned j=0;j<count;++j) cyclotomic_sqr_fp12_vec_v1(a,bc,a,bc);
    cyclo_get(o,a,bc);
}
void r52_fp12_mul_n_sqr_layout(r52_fp12 *o,const r52_fp12 *in,const r52_fp12 *b,unsigned count)
{
    fp2_2x2x1w r001,r101,r2,a;fp2_4x2x1w bc;
    /* R48 mul_n_sqr_vector(ret,a,n) packs D(a0j,ret0j,a1j,ret1j): the base
     * b in slots 0/2, the running accumulator in in slots 1/3. */
    mul_split(r001,r101,r2,b,in);
    /* Same assembly as mul_n_sqr_vector, already in R416, from Y outputs:
     * a=Y[c0.c0|c1.c1], bc=D[c1.c0|c0.c2|c0.c1|c1.c2]. */
    for(unsigned j=0;j<8;++j) {
        a[j]=_mm256_mask_blend_epi64(0xc,r001[j],r101[j]);
        for(unsigned c=0;c<2;++c) {
            U(bc)[8*j+c]=C(r101)[4*j+c];U(bc)[8*j+2+c]=C(r2)[4*j+c];
            U(bc)[8*j+4+c]=C(r001)[4*j+2+c];U(bc)[8*j+6+c]=C(r2)[4*j+2+c];
        }
    }
    for(unsigned j=0;j<count;++j) cyclotomic_sqr_fp12_vec_v1(a,bc,a,bc);
    cyclo_get(o,a,bc);
}

void r52_fp12_pair2_sqr(r52_fp12 out[2],const r52_fp12 in[2])
{
    fp2_4x2x1w d[2],r0[2],r1[2];fp2_2x2x1w s[2];
    for(unsigned k=0;k<2;++k) acc_pack(d[k],s[k],&in[k]);
    sqr_sparse_fp12_2x_to_dense_local(r0,r1,d,s);
    for(unsigned k=0;k<2;++k) dense_get(&out[k],r0[k],r1[k]);
}
void r52_fp12_pair2_sparse(r52_fp12 out[2],const r52_fp12 in[2],const r52_fp6 line[2])
{
    fp2_4x2x1w d[2],a01[2],a2[2],b01[2],b4[2];fp2_2x2x1w s[2];
    for(unsigned k=0;k<2;++k) {
        acc_pack(d[k],s[k],&in[k]);sparse_acc_to_mul_inputs_local(a01[k],a2[k],d[k],s[k]);
        line_pack(b01[k],b4[k],&line[k]);
    }
    mul_by_xy00z0_fp12_2x(d,s,a01,a2,b01,b4);
    for(unsigned k=0;k<2;++k) acc_get(&out[k],d[k],s[k]);
}

typedef struct {
    point2_2x_packed_local t,q,p;
    unsigned active;
} layout_pair_state;
static void pair_state_init(layout_pair_state *s,const blst_p2_affine *q,
                              const blst_p1_affine *p,unsigned n)
{
    r52_fp2 x[2],y[2],px[2],py[2];r52_fp12 one;r52_fp12_one(&one);
    for(unsigned k=0;k<2;++k) {
        unsigned at=k<n?k:0;blst_fp2 xy={{p[at].x,p[at].y}};r52_fp2 v;
        r52_fp2_import(&x[k],&q[at].x);r52_fp2_import(&y[k],&q[at].y);r52_fp2_import(&v,&xy);
        for(unsigned j=0;j<8;++j) for(unsigned c=0;c<2;++c) {
            px[k].v[2*j+c]=v.v[2*j];py[k].v[2*j+c]=v.v[2*j+1];
        }
    }
    d_pack(s->q.x,&x[0],&x[1],&x[0],&x[1]);d_pack(s->q.y,&y[0],&y[1],&y[0],&y[1]);
    d_pack(s->q.z,&one.c[0].c[0],&one.c[0].c[0],&one.c[0].c[0],&one.c[0].c[0]);
    s->t=s->q;
    d_pack(s->p.x,&px[0],&px[1],&px[0],&px[1]);d_pack(s->p.y,&py[0],&py[1],&py[0],&py[1]);
    f8_add(U(s->p.x),C(s->p.x),C(s->p.x));f8_neg(U(s->p.x),C(s->p.x));
    f8_add(U(s->p.y),C(s->p.y),C(s->p.y));memset(s->p.z,0,sizeof(s->p.z));
    s->active=n;
}
static void pair_line(linefp6_2x_packed_local *l,layout_pair_state *s,int add)
{
    if(add) line_add_2x_packed_local(l,&s->t,&s->q);
    else line_dbl_2x_packed_local(l,&s->t);
    /* Old line_by_Px2_pair_packed_local order: [L1^0,L2^0,L1^1,L2^1].
     * Only digit permutations are needed; there is no R384 round trip. */
    fp2_4x2x1w lines,coords,prod;
    const __m512i join=_mm512_setr_epi64(0,1,8,9,2,3,10,11);
    const __m512i l1=_mm512_setr_epi64(0,1,4,5,0,1,4,5);
    const __m512i l2=_mm512_setr_epi64(2,3,6,7,2,3,6,7);
    for(unsigned j=0;j<8;++j) {
        lines[j]=_mm512_permutex2var_epi64(l->l1[j],join,l->l2[j]);
        coords[j]=_mm512_permutex2var_epi64(s->p.x[j],join,s->p.y[j]);
    }
    mul_fpx2_8x1w(prod,lines,coords);
    for(unsigned j=0;j<8;++j) {
        l->l1[j]=_mm512_permutexvar_epi64(l1,prod[j]);l->l2[j]=_mm512_permutexvar_epi64(l2,prod[j]);
    }
    if(s->active==1) {
        r52_fp12 one;fp2_4x2x1w ones;r52_fp12_one(&one);
        d_pack(ones,&one.c[0].c[0],&one.c[0].c[0],&one.c[0].c[0],&one.c[0].c[0]);
        for(unsigned j=0;j<8;++j) {
            l->l0[j]=_mm512_mask_blend_epi64(0xcc,l->l0[j],ones[j]);
            l->l1[j]=_mm512_maskz_mov_epi64(0x33,l->l1[j]);l->l2[j]=_mm512_maskz_mov_epi64(0x33,l->l2[j]);
        }
    }
}
static int miller_2_layout(r52_fp12 out[2],const blst_p2_affine *q,const blst_p1_affine *p,size_t n,int conj)
{
    if(!out || n>16 || (n && (!q || !p))) return -1;
    if(!n) { r52_fp12_one(&out[0]);r52_fp12_one(&out[1]);return 0; }
    layout_pair_state st[8];unsigned groups=(unsigned)((n+1)/2);
    fp2_4x2x1w mr0[2],sr0[2],sr1[2];fp2_2x2x1w mr1[2];linefp6_2x_packed_local line;
    for(unsigned g=0;g<groups;++g) {
        unsigned active=n-2*g>=2?2:1;pair_state_init(&st[g],q+2*g,p+2*g,active);
        pair_line(&line,&st[g],0);
        if(!g) line_sparse_to_sparse_acc_2x_local(mr0,mr1,&line);
        else sparse_mul_by_line_fp12_2x_local(mr0,mr1,&line);
    }
    static const unsigned counts[]={2,3,9,32,16};
    for(unsigned k=0;k<5;++k) {
        for(unsigned g=0;g<groups;++g) {
            pair_line(&line,&st[g],1);sparse_mul_by_line_fp12_2x_local(mr0,mr1,&line);
        }
        for(unsigned j=0;j<counts[k];++j) {
            sqr_sparse_fp12_2x_to_dense_local(sr0,sr1,mr0,mr1);
            for(unsigned g=0;g<groups;++g) {
                pair_line(&line,&st[g],0);
                if(!g) dense_mul_by_line_fp12_2x_local(mr0,mr1,sr0,sr1,&line);
                else sparse_mul_by_line_fp12_2x_local(mr0,mr1,&line);
            }
        }
    }
    for(unsigned k=0;k<2;++k) { acc_get(&out[k],mr0[k],mr1[k]);if(conj) r52_fp12_conj(&out[k],&out[k]); }
    return 0;
}
int r52_miller_2_layout_lanes(r52_fp12 out[2],const blst_p2_affine *q,const blst_p1_affine *p,size_t n)
{ return miller_2_layout(out,q,p,n,1); }
/* R48 miller_loop_2x_unmerged: two independent lane states, no final
 * conjugation (the caller combines conj(lane0)*lane1 or equivalent). */
int r52_miller_2_unmerged(r52_fp12 out[2],const blst_p2_affine q[2],const blst_p1_affine p[2])
{ return miller_2_layout(out,q,p,2,0); }

/* Submitted R48 add_n_dbl_n_vector (src/fp12_avx.c:5635): one addition step
 * and k doubling steps with the accumulator (r0 D + r1 two-Fp2), T and Px2
 * kept in vector form throughout the segment; packed once on entry and
 * unpacked once on exit. Two-Fp2 values use Y (2x2x1) instead of the
 * original split S; each original split->D permutation pair (even/odd index
 * vectors for digits j and j+4) becomes one index vector on Y lanes. */
static void add_n_dbl_n_fused(r52_fp12 *acc,r52_g2 *T,const r52_fp2 q[2],
                              const r52_fp2 px2[2],unsigned k)
{
    /* Step 1: line add on Y(Y1,X1), Y(Y2,Z1), Y(X2,X2). */
    fp2_2x2x1w X1Y1,Z1Y2,X2,l0Y3,l1,X3,Z3,l12,Px2y;
    const __m256i hh=_mm256_setr_epi64x(2,3,2,3);          /* S hh=VSET(7,6,5,4,7,6,5,4) */
    y_pack(X1Y1,&T->y,&T->x);y_pack(Z1Y2,&q[1],&T->z);y_pack(X2,&q[0],&q[0]);
    line_add_vec_v1(l0Y3,l1,X3,Z3,X1Y1,Z1Y2,X2);
    perm_var_y(X3,X3,hh);perm_var_y(Z3,Z3,hh);
    /* Step 2: l12 = Y(l1,l2) times Y(-2Px,2Py). */
    blend_0x03_y(l12,Z3,l1);
    y_pack(Px2y,&px2[0],&px2[1]);
    line_by_Px2_2x2x1w(l12,l12,Px2y);
    /* Step 3: sparse multiply; a01/a2 gathered from the accumulator. */
    fp2_4x2x1w a01,a2,b01,b4,r0;fp2_2x2x1w r1;
    const __m512i y_m0m1=_mm512_setr_epi64(2,3,2,3,2,3,2,3); /* S m0/m1 */
    const __m256i y_m2=_mm256_setr_epi64x(2,3,0,1);          /* S m2 */
    const __m512i y_m3m4=_mm512_setr_epi64(0,1,2,3,0,1,2,3); /* S m3/m4 */
    d_pack(a01,&acc->c[0].c[0],&acc->c[0].c[1],&acc->c[1].c[0],&acc->c[1].c[1]);
    d_pack(a2,&acc->c[0].c[2],&acc->c[0].c[2],&acc->c[1].c[2],&acc->c[1].c[2]);
    for(unsigned i=0;i<8;++i) b4[i]=_mm512_permutexvar_epi64(y_m0m1,y_widen(l12[i]));
    perm_var_y(l12,l12,y_m2);blend_0x03_y(l12,l12,l0Y3);
    for(unsigned i=0;i<8;++i) b01[i]=_mm512_permutexvar_epi64(y_m3m4,y_widen(l12[i]));
    mul_by_xy00z0_fp12_vec_v1(r0,r1,a01,a2,b01,b4);

    fp2_4x2x1w a0,a1,_r0,_r1,X1Y1Z1,_l0,_l12,_X3,_Y3,_Z3;
    const __m512i m2=VSET(3,2,1,0,7,6,5,4);
    const __m512i m10=VSET(5,4,5,4,5,4,5,4);
    const __m512i m13=VSET(3,2,3,2,3,2,3,2);
    const __m512i m14=VSET(5,4,5,4,5,4,5,4);
    const __m512i m15=VSET(0,0,7,6,1,0,0,0);
    const __m512i m16=VSET(7,6,7,6,7,6,7,6);
    const __m512i y_m11m12=_mm512_setr_epi64(0,1,0,1,2,3,2,3); /* S m11/m12 */
    int first_iteration=1;
    /* Evaluation operand Y(2Py,-2Px) for the D slots 1/2 that hold (l2,l1). */
    fp2_2x2x1w pyx;y_pack(pyx,&px2[1],&px2[0]);
    const __m512i take=_mm512_setr_epi64(2,3,4,5,2,3,4,5);
    const __m512i put=_mm512_setr_epi64(0,0,0,1,2,3,0,0);
    while(k--) {
        /* Step 4: square; same lane routing as the two-way sqr adapter. */
        sparse_acc_to_sqr_inputs_local(a0,a1,r0,r1);
        sqr_fp12_vec_v1(_r0,_r1,a0,a1);
        /* Step 5: line doubling input D(Y1,Z1,X1,Y1). */
        if(first_iteration) {
            fp2_2x2x1w t0;
            blend_0x03_y(t0,X3,Z3);                                /* Y(Z1,X1) */
            for(unsigned i=0;i<8;++i) X1Y1Z1[i]=_mm512_permutexvar_epi64(y_m11m12,y_widen(t0[i]));
            for(unsigned i=0;i<8;++i) _Y3[i]=_mm512_permutexvar_epi64(y_m0m1,y_widen(l0Y3[i]));
            blend_0xC3(X1Y1Z1,X1Y1Z1,_Y3);
            first_iteration=0;
        } else {
            blend_0x0F(X1Y1Z1,_X3,_Z3);
            perm_var(X1Y1Z1,X1Y1Z1,m15);
            perm_var(_Y3,_Y3,m16);
            blend_0xC3(X1Y1Z1,X1Y1Z1,_Y3);
        }
        line_dbl_vec_v2(_l0,_l12,_X3,_Y3,_Z3,X1Y1Z1);
        /* Step 6: line evaluation (slot 1: l2*2Py, slot 2: l1*-2Px). R48 ran an
         * eight-lane product with two useful slots; here the two slots form
         * one Y vector and use the four-lane product, then return to D. */
        {
            fp2_2x2x1w ly;
            for(unsigned i=0;i<8;++i) ly[i]=_mm512_castsi512_si256(_mm512_permutexvar_epi64(take,_l12[i]));
            mul_fpx2_4x1w(ly,ly,pyx);
            for(unsigned i=0;i<8;++i)
                _l12[i]=_mm512_mask_permutexvar_epi64(_l12[i],0x3c,put,_mm512_zextsi256_si512(ly[i]));
        }
        /* Step 7: sparse multiply operands from the dense square output. */
        perm_var(b01,_l12,m14);
        perm_var(b4,_l0,m13);
        blend_0x33(b01,b01,b4);
        perm_var(b4,_l12,m13);
        perm_var(a01,_r1,m2);
        blend_0x0F(a01,a01,_r0);
        perm_var(_r0,_r0,m10);
        perm_var(_r1,_r1,m10);
        blend_0x0F(a2,_r1,_r0);
        mul_by_xy00z0_fp12_vec_v1(r0,r1,a01,a2,b01,b4);
    }
    acc_get(acc,r0,r1);
    d_get(&T->x,_X3,3);d_get(&T->y,_Y3,3);d_get(&T->z,_Z3,0);
}
int r52_miller_1_fused(r52_fp12 *out,const blst_p2_affine *q,const blst_p1_affine *p)
{
    if(!out || !q || !p) return -1;
    /* R48 miller_loop_vec n==1: an infinite Q or P pairs to one. */
    if(blst_p2_affine_is_inf(q) || blst_p1_affine_is_inf(p)) { r52_fp12_one(out);return 0; }
    r52_g2 t;r52_fp2 aq[2],px2[2];r52_fp12 acc;r52_fp6 line;
    r52_miller_prepare(&t,aq,px2,q,p);
    /* start_dbl_n_vec: packed line doubling, scalar evaluation, acc=line. */
    r52_line_double_layout(&line,&t,&t);r52_line_evaluate(&line,px2);
    memset(&acc,0,sizeof(acc));acc.c[0].c[0]=line.c[0];
    acc.c[0].c[1]=line.c[1];acc.c[1].c[1]=line.c[2];
    static const unsigned counts[]={2,3,9,32,16};
    for(unsigned i=0;i<5;++i) add_n_dbl_n_fused(&acc,&t,aq,px2,counts[i]);
    r52_fp12_conj(out,&acc); /* x=-0xd201000000010000 */
    return 0;
}
