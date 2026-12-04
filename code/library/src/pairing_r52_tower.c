/* Tower formulas adapted from BLST fp12_tower.c.
 * Copyright Supranational LLC
 * Licensed under Apache-2.0; see third_party/blst/LICENSE.
 * R52 implementation uses the project's existing normalized Fp/Fp2 kernels. */
#include "pairing_r52_field.h"
#include "avxpos4_point2.h"
#include "avxpos4_point4.h"
#include "generated/pairing_r52_data.h"
#include <assert.h>

void r52_fp2_import(r52_fp2 *o,const blst_fp2 *a)
{
    uint64_t words[2][6];
    memcpy(words[0],a->fp[0].l,sizeof(words[0]));
    memcpy(words[1],a->fp[1].l,sizeof(words[1]));
    avxpos4_fp2lane_from_mont384(o->v,(const uint64_t (*)[6])words);
}
void r52_fp2_export(blst_fp2 *o,const r52_fp2 *a)
{
    uint64_t words[2][6];avxpos4_fp2lane_to_mont384(words,a->v);
    memcpy(o->fp[0].l,words[0],sizeof(words[0]));
    memcpy(o->fp[1].l,words[1],sizeof(words[1]));
}
void r52_fp12_import(r52_fp12 *o,const blst_fp12 *a)
{
    /* Twelve independent base-field components: 8+4 transport lanes.
     * The temporary arrays avoid aliasing across distinct BLST subobjects. */
    uint64_t words[8][6],packed[64];
    for (unsigned first=0;first<6;first+=4) {
        unsigned count=first==0?4:2,lanes=2*count;
        for (unsigned j=0;j<count;++j) for (unsigned c=0;c<2;++c)
            memcpy(words[2*j+c],a->fp6[(first+j)/3].fp2[(first+j)%3].fp[c].l,sizeof(words[0]));
        if (count==4) (void)avxpos4_from_mont384(packed,(const uint64_t (*)[6])words,52);
        else avxpos4_fp4_from_mont384(packed,(const uint64_t (*)[6])words);
        for (unsigned j=0;j<count;++j) for (unsigned i=0;i<8;++i) for (unsigned c=0;c<2;++c)
            o->c[(first+j)/3].c[(first+j)%3].v[2*i+c]=packed[lanes*i+2*j+c];
    }
}
void r52_fp12_export(blst_fp12 *o,const r52_fp12 *a)
{
    uint64_t words[8][6],packed[64];
    for (unsigned first=0;first<6;first+=4) {
        unsigned count=first==0?4:2,lanes=2*count;
        for (unsigned j=0;j<count;++j) for (unsigned i=0;i<8;++i) for (unsigned c=0;c<2;++c)
            packed[lanes*i+2*j+c]=a->c[(first+j)/3].c[(first+j)%3].v[2*i+c];
        if (count==4) (void)avxpos4_to_mont384(words,packed,52);
        else avxpos4_fp4_to_mont384(words,packed);
        for (unsigned j=0;j<count;++j) for (unsigned c=0;c<2;++c)
            memcpy(o->fp6[(first+j)/3].fp2[(first+j)%3].fp[c].l,words[2*j+c],sizeof(words[0]));
    }
}
void r52_fp12_one(r52_fp12 *o)
{ memset(o,0,sizeof(*o));f2_one(&o->c[0].c[0]); }
int r52_fp12_is_one(const r52_fp12 *a)
{
    unsigned yes=p1c_equal(a->c[0].c[0].v,p1c_one);
    for (unsigned j=1;j<6;++j) yes&=p1c_zero(a->c[j/3].c[j%3].v);
    return (int)yes;
}

static void fp_inverse(uint64_t out[16],const uint64_t a[16])
{
    /* Two independent Fp lanes; the caller duplicates the norm. inv(0)=0.
     * The exponent and table indices are fixed and public. */
    uint64_t powers[16][16],acc[16];
    memcpy(powers[0],p1f_one,sizeof(powers[0]));
    memcpy(powers[1],a,sizeof(powers[1]));
    for (unsigned i=2;i<16;++i) P1_FP_MUL(powers[i],powers[i-1],a);
    memcpy(acc,p1f_one,sizeof(acc));
    for (unsigned i=0;i<sizeof(r52_inverse_digits);++i) {
        for (unsigned j=0;j<4;++j) P1_FP_SQR(acc,acc);
        P1_FP_MUL(acc,acc,powers[r52_inverse_digits[i]]);
    }
    memcpy(out,acc,sizeof(acc));
}
/* As the submitted R48 inverse_fp6 -> blst_fp2_inverse: BLST's constant-time
 * reciprocal (ct_inverse_mod_384) on the canonical R384 value; inv(0)=0. */
void r52_fp2_inv(r52_fp2 *o,const r52_fp2 *a)
{
    blst_fp2 t;r52_fp2_export(&t,a);blst_fp2_inverse(&t,&t);r52_fp2_import(o,&t);
}
/* Fixed-window Fermat a^(p-2) on two Fp lanes: differential control only. */
void r52_fp2_inv_control(r52_fp2 *o,const r52_fp2 *a)
{
    uint64_t squares[16],swap[16],norm[16],inv[16];r52_fp2 conjugate;
    P1_FP_SQR(squares,a->v);
    for (unsigned i=0;i<8;++i) {
        swap[2*i]=squares[2*i+1];swap[2*i+1]=squares[2*i];
    }
    p1f_add(norm,squares,swap);fp_inverse(inv,norm);
    f2_conj(&conjugate,a);
    P1_FP_MUL(o->v,conjugate.v,inv);
}
static void f6_add(r52_fp6 *o,const r52_fp6 *a,const r52_fp6 *b)
{ for (unsigned i=0;i<3;++i) f2_add(&o->c[i],&a->c[i],&b->c[i]); }
static void f6_sub(r52_fp6 *o,const r52_fp6 *a,const r52_fp6 *b)
{ for (unsigned i=0;i<3;++i) f2_sub(&o->c[i],&a->c[i],&b->c[i]); }
static void f6_v(r52_fp6 *o,const r52_fp6 *a)
{
    r52_fp6 t;f2_xi(&t.c[0],&a->c[2]);t.c[1]=a->c[0];t.c[2]=a->c[1];*o=t;
}
void r52_fp6_mul(r52_fp6 *o,const r52_fp6 *a,const r52_fp6 *b)
{
    r52_fp2 t[3],aa,bb,s;r52_fp6 out;
    for (unsigned i=0;i<3;++i) f2_mul(&t[i],&a->c[i],&b->c[i]);
    f2_add(&aa,&a->c[1],&a->c[2]);f2_add(&bb,&b->c[1],&b->c[2]);
    f2_mul(&s,&aa,&bb);f2_sub(&s,&s,&t[1]);f2_sub(&s,&s,&t[2]);
    f2_xi(&s,&s);f2_add(&out.c[0],&s,&t[0]);
    f2_add(&aa,&a->c[0],&a->c[1]);f2_add(&bb,&b->c[0],&b->c[1]);
    f2_mul(&s,&aa,&bb);f2_sub(&s,&s,&t[0]);f2_sub(&s,&s,&t[1]);
    f2_xi(&aa,&t[2]);f2_add(&out.c[1],&s,&aa);
    f2_add(&aa,&a->c[0],&a->c[2]);f2_add(&bb,&b->c[0],&b->c[2]);
    f2_mul(&s,&aa,&bb);f2_sub(&s,&s,&t[0]);f2_sub(&s,&s,&t[2]);
    f2_add(&out.c[2],&s,&t[1]);*o=out;
}
void r52_fp6_sqr(r52_fp6 *o,const r52_fp6 *a)
{
    r52_fp2 s0,s2,m01,m12,t;r52_fp6 out;
    f2_sqr(&s0,&a->c[0]);f2_sqr(&s2,&a->c[2]);
    f2_mul(&m01,&a->c[0],&a->c[1]);f2_double(&m01,&m01);
    f2_mul(&m12,&a->c[1],&a->c[2]);f2_double(&m12,&m12);
    f2_add(&t,&a->c[0],&a->c[1]);f2_add(&t,&t,&a->c[2]);f2_sqr(&t,&t);
    f2_sub(&t,&t,&s0);f2_sub(&t,&t,&s2);f2_sub(&t,&t,&m01);
    f2_sub(&out.c[2],&t,&m12);
    f2_xi(&t,&m12);f2_add(&out.c[0],&s0,&t);
    f2_xi(&t,&s2);f2_add(&out.c[1],&m01,&t);*o=out;
}
void r52_fp6_inv(r52_fp6 *o,const r52_fp6 *a)
{
    r52_fp6 c,out;r52_fp2 t0,t1;
    f2_sqr(&c.c[0],&a->c[0]);f2_mul(&t0,&a->c[1],&a->c[2]);
    f2_xi(&t0,&t0);f2_sub(&c.c[0],&c.c[0],&t0);
    f2_sqr(&c.c[1],&a->c[2]);f2_xi(&c.c[1],&c.c[1]);
    f2_mul(&t0,&a->c[0],&a->c[1]);f2_sub(&c.c[1],&c.c[1],&t0);
    f2_sqr(&c.c[2],&a->c[1]);f2_mul(&t0,&a->c[0],&a->c[2]);
    f2_sub(&c.c[2],&c.c[2],&t0);
    f2_mul(&t0,&c.c[1],&a->c[2]);f2_mul(&t1,&c.c[2],&a->c[1]);
    f2_add(&t0,&t0,&t1);f2_xi(&t0,&t0);
    f2_mul(&t1,&c.c[0],&a->c[0]);f2_add(&t0,&t0,&t1);
    r52_fp2_inv(&t1,&t0);
    for (unsigned i=0;i<3;++i) f2_mul(&out.c[i],&c.c[i],&t1);
    *o=out;
}
void r52_fp12_mul(r52_fp12 *o,const r52_fp12 *a,const r52_fp12 *b)
{
    r52_fp6 t0,t1,aa,bb,v;r52_fp12 out;
    r52_fp6_mul(&t0,&a->c[0],&b->c[0]);r52_fp6_mul(&t1,&a->c[1],&b->c[1]);
    f6_add(&aa,&a->c[0],&a->c[1]);f6_add(&bb,&b->c[0],&b->c[1]);
    r52_fp6_mul(&out.c[1],&aa,&bb);f6_sub(&out.c[1],&out.c[1],&t0);
    f6_sub(&out.c[1],&out.c[1],&t1);f6_v(&v,&t1);
    f6_add(&out.c[0],&t0,&v);*o=out;
}
void r52_fp12_sqr(r52_fp12 *o,const r52_fp12 *a)
{
    r52_fp6 aa,bb,t0,t1,v;r52_fp12 out;
    f6_add(&aa,&a->c[0],&a->c[1]);f6_v(&bb,&a->c[1]);
    f6_add(&bb,&bb,&a->c[0]);r52_fp6_mul(&t0,&aa,&bb);
    r52_fp6_mul(&t1,&a->c[0],&a->c[1]);
    f6_add(&out.c[1],&t1,&t1);f6_sub(&t0,&t0,&t1);
    f6_v(&v,&t1);f6_sub(&out.c[0],&t0,&v);*o=out;
}
static void f6_xy0(r52_fp6 *o,const r52_fp6 *a,const r52_fp2 *x,const r52_fp2 *y)
{
    r52_fp2 t0,t1,aa,bb;r52_fp6 out;
    f2_mul(&t0,&a->c[0],x);f2_mul(&t1,&a->c[1],y);
    f2_mul(&aa,&a->c[2],y);f2_xi(&aa,&aa);f2_add(&out.c[0],&aa,&t0);
    f2_add(&aa,&a->c[0],&a->c[1]);f2_add(&bb,x,y);
    f2_mul(&out.c[1],&aa,&bb);f2_sub(&out.c[1],&out.c[1],&t0);
    f2_sub(&out.c[1],&out.c[1],&t1);
    f2_mul(&aa,&a->c[2],x);f2_add(&out.c[2],&aa,&t1);*o=out;
}
static void f6_0y0(r52_fp6 *o,const r52_fp6 *a,const r52_fp2 *y)
{
    r52_fp6 out;f2_mul(&out.c[0],&a->c[2],y);f2_xi(&out.c[0],&out.c[0]);
    f2_mul(&out.c[1],&a->c[0],y);f2_mul(&out.c[2],&a->c[1],y);*o=out;
}
void r52_fp12_sparse(r52_fp12 *o,const r52_fp12 *a,const r52_fp6 *line)
{
    /* line=(x,y,z) means Fp12 coefficients [x,y,0 | 0,z,0]. */
    r52_fp6 t0,t1,aa,v;r52_fp2 yz;r52_fp12 out;
    f6_xy0(&t0,&a->c[0],&line->c[0],&line->c[1]);
    f6_0y0(&t1,&a->c[1],&line->c[2]);
    f6_add(&aa,&a->c[0],&a->c[1]);f2_add(&yz,&line->c[1],&line->c[2]);
    f6_xy0(&out.c[1],&aa,&line->c[0],&yz);
    f6_sub(&out.c[1],&out.c[1],&t0);f6_sub(&out.c[1],&out.c[1],&t1);
    f6_v(&v,&t1);f6_add(&out.c[0],&t0,&v);*o=out;
}
void r52_fp12_conj(r52_fp12 *o,const r52_fp12 *a)
{
    r52_fp12 out;out.c[0]=a->c[0];
    for (unsigned j=0;j<3;++j) f2_neg(&out.c[1].c[j],&a->c[1].c[j]);
    *o=out;
}
void r52_fp12_inv(r52_fp12 *o,const r52_fp12 *a)
{
    r52_fp6 t0,t1,v;r52_fp12 out;
    r52_fp6_sqr(&t0,&a->c[0]);r52_fp6_sqr(&t1,&a->c[1]);f6_v(&v,&t1);
    f6_sub(&t0,&t0,&v);r52_fp6_inv(&t1,&t0);
    r52_fp6_mul(&out.c[0],&a->c[0],&t1);r52_fp6_mul(&out.c[1],&a->c[1],&t1);
    for (unsigned j=0;j<3;++j) f2_neg(&out.c[1].c[j],&out.c[1].c[j]);
    *o=out;
}
/* Submitted R48 frobenius_map_fp6/fp12 graph: conjugate when n is odd;
 * Fp6 c1 times an Fp2 constant, c2 times a real constant (one two-lane Fp
 * product for R48's two mul_fp), c0 untouched; then the Fp12 w-part times
 * an Fp2 constant. Five Fp2 and two two-lane Fp products in total. */
static void f6_frob(r52_fp6 *o,const r52_fp6 *a,unsigned n)
{
    r52_fp6 out;
    for (unsigned j=0;j<3;++j) { if (n&1) f2_conj(&out.c[j],&a->c[j]); else out.c[j]=a->c[j]; }
    f2_mul(&out.c[1],&out.c[1],&r52_frob_v[n-1]);
    P1_FP_MUL(out.c[2].v,out.c[2].v,r52_frob_v2[n-1].v);
    *o=out;
}
void r52_fp12_frob(r52_fp12 *o,const r52_fp12 *a,unsigned n)
{
    assert(n>=1 && n<=3);
    r52_fp12 out;
    f6_frob(&out.c[0],&a->c[0],n);f6_frob(&out.c[1],&a->c[1],n);
    for (unsigned j=0;j<3;++j) f2_mul(&out.c[1].c[j],&out.c[1].c[j],&r52_frob_w[n-1]);
    *o=out;
}
static void f4_sqr(r52_fp2 out[2],const r52_fp2 *a,const r52_fp2 *b)
{
    r52_fp2 aa,bb,sum;
    f2_sqr(&aa,a);f2_sqr(&bb,b);f2_add(&sum,a,b);
    f2_xi(&out[0],&bb);f2_add(&out[0],&out[0],&aa);
    f2_sqr(&out[1],&sum);f2_sub(&out[1],&out[1],&aa);f2_sub(&out[1],&out[1],&bb);
}
void r52_fp12_cyclo_sqr(r52_fp12 *o,const r52_fp12 *a)
{
    r52_fp2 t[3][2];r52_fp12 out;
    f4_sqr(t[0],&a->c[0].c[0],&a->c[1].c[1]);
    f4_sqr(t[1],&a->c[1].c[0],&a->c[0].c[2]);
    f4_sqr(t[2],&a->c[0].c[1],&a->c[1].c[2]);
    for (unsigned j=0;j<3;++j) {
        f2_sub(&out.c[0].c[j],&t[j][0],&a->c[0].c[j]);
        f2_double(&out.c[0].c[j],&out.c[0].c[j]);
        f2_add(&out.c[0].c[j],&out.c[0].c[j],&t[j][0]);
    }
    f2_xi(&t[2][1],&t[2][1]);
    for (unsigned j=0;j<3;++j) {
        const r52_fp2 *v=&t[(j+2)%3][1];
        f2_add(&out.c[1].c[j],v,&a->c[1].c[j]);
        f2_double(&out.c[1].c[j],&out.c[1].c[j]);
        f2_add(&out.c[1].c[j],&out.c[1].c[j],v);
    }
    *o=out;
}
