/* Line formulas and BLS12-381 loop adapted from BLST pairing.c.
 * Copyright Supranational LLC
 * Licensed under Apache-2.0; see third_party/blst/LICENSE. */
#include "pairing_r52_field.h"

void r52_line_double(r52_fp6 *line,r52_g2 *o,const r52_g2 *q)
{
    r52_fp2 zz,a,b,c,d,e,f;r52_g2 t;r52_fp6 l;
    f2_sqr(&a,&q->x);f2_sqr(&b,&q->y);f2_sqr(&zz,&q->z);f2_sqr(&c,&b);
    f2_add(&d,&q->x,&b);f2_sqr(&d,&d);f2_sub(&d,&d,&a);
    f2_sub(&d,&d,&c);f2_double(&d,&d);f2_triple(&e,&a);f2_sqr(&f,&e);
    f2_add(&l.c[0],&e,&q->x);
    f2_sub(&t.x,&f,&d);f2_sub(&t.x,&t.x,&d);
    f2_add(&t.z,&q->y,&q->z);f2_sqr(&t.z,&t.z);
    f2_sub(&t.z,&t.z,&b);f2_sub(&t.z,&t.z,&zz);
    f2_octuple(&c,&c);f2_sub(&t.y,&d,&t.x);f2_mul(&t.y,&t.y,&e);f2_sub(&t.y,&t.y,&c);
    f2_sqr(&l.c[0],&l.c[0]);f2_sub(&l.c[0],&l.c[0],&a);f2_sub(&l.c[0],&l.c[0],&f);
    f2_double(&b,&b);f2_double(&b,&b);f2_sub(&l.c[0],&l.c[0],&b);
    f2_mul(&l.c[1],&e,&zz);f2_mul(&l.c[2],&t.z,&zz);*line=l;*o=t;
}
void r52_line_add(r52_fp6 *line,r52_g2 *o,const r52_g2 *r,const r52_fp2 q[2])
{
    r52_fp2 zz,u,s,h,hh,i,j,v;r52_g2 t;r52_fp6 l;
    f2_sqr(&zz,&r->z);f2_mul(&u,&q[0],&zz);
    f2_mul(&s,&q[1],&r->z);f2_mul(&s,&s,&zz);f2_sub(&h,&u,&r->x);
    f2_sqr(&hh,&h);f2_double(&i,&hh);f2_double(&i,&i);f2_mul(&j,&h,&i);
    f2_sub(&l.c[1],&s,&r->y);f2_double(&l.c[1],&l.c[1]);f2_mul(&v,&r->x,&i);
    f2_sqr(&t.x,&l.c[1]);f2_sub(&t.x,&t.x,&j);f2_sub(&t.x,&t.x,&v);f2_sub(&t.x,&t.x,&v);
    f2_mul(&j,&j,&r->y);f2_sub(&t.y,&v,&t.x);f2_mul(&t.y,&t.y,&l.c[1]);
    f2_sub(&t.y,&t.y,&j);f2_sub(&t.y,&t.y,&j);
    f2_add(&t.z,&r->z,&h);f2_sqr(&t.z,&t.z);f2_sub(&t.z,&t.z,&zz);f2_sub(&t.z,&t.z,&hh);
    f2_mul(&i,&l.c[1],&q[0]);f2_mul(&j,&q[1],&t.z);
    f2_sub(&i,&i,&j);f2_double(&l.c[0],&i);l.c[2]=t.z;*line=l;*o=t;
}
/* Shared term preparation for the narrow and fused n=1 loops: T=(Qx,Qy,1),
 * Px2=((-2Px,-2Px),(2Py,2Py)). X/Y are imported once and their scaled R416
 * digits duplicated into both lanes (the two-lane form used below). */
void r52_miller_prepare(r52_g2 *t,r52_fp2 aq[2],r52_fp2 px2[2],
                        const blst_p2_affine *q,const blst_p1_affine *p)
{
    r52_fp2_import(&aq[0],&q->x);r52_fp2_import(&aq[1],&q->y);
    t->x=aq[0];t->y=aq[1];f2_one(&t->z);
    blst_fp2 xy={{p->x,p->y}};r52_fp2 imported;r52_fp2_import(&imported,&xy);
    for (unsigned i=0;i<8;++i) for (unsigned c=0;c<2;++c) {
        px2[0].v[2*i+c]=imported.v[2*i];
        px2[1].v[2*i+c]=imported.v[2*i+1];
    }
    f2_double(&px2[0],&px2[0]);f2_neg(&px2[0],&px2[0]);
    f2_double(&px2[1],&px2[1]);
}
/* Submitted R48 miller_loop_n_vec (n<=3): start_dbl_n_vec/add_n_dbl_n_vec with
 * the packed single-line graphs and the directly gathered packed Fp12
 * square/sparse multiply; one shared accumulator. Line evaluation uses one
 * four-lane product (r52_line_evaluate) instead of R48's four scalar mul_fp. */
int r52_miller_narrow(r52_fp12 *out,const blst_p2_affine *q,
                      const blst_p1_affine *p,size_t n)
{
    if (!out || n>3 || (n && (!q || !p))) return -1;
    r52_g2 t[3];r52_fp2 aq[3][2],px2[3][2];r52_fp12 acc;r52_fp6 line;
    r52_fp12_one(&acc);
    for (size_t k=0;k<n;++k) {
        r52_miller_prepare(&t[k],aq[k],px2[k],&q[k],&p[k]);
        r52_line_double_layout(&line,&t[k],&t[k]);r52_line_evaluate(&line,px2[k]);
        if (k==0) {
            memset(&acc,0,sizeof(acc));acc.c[0].c[0]=line.c[0];
            acc.c[0].c[1]=line.c[1];acc.c[1].c[1]=line.c[2];
        } else r52_fp12_sparse_layout(&acc,&acc,&line);
    }
    /* Shared accumulator for 1..3 terms; 63 point doublings, five additions,
     * 62 general Fp12 squares. No cyclotomic assumption during Miller. */
    static const unsigned counts[]={2,3,9,32,16};
    if (n) for (unsigned i=0;i<sizeof(counts)/sizeof(counts[0]);++i) {
        for (size_t k=0;k<n;++k) {
            r52_line_add_layout(&line,&t[k],&t[k],aq[k]);r52_line_evaluate(&line,px2[k]);
            r52_fp12_sparse_layout(&acc,&acc,&line);
        }
        for (unsigned j=0;j<counts[i];++j) {
            r52_fp12_sqr_layout(&acc,&acc);
            for (size_t k=0;k<n;++k) {
                r52_line_double_layout(&line,&t[k],&t[k]);r52_line_evaluate(&line,px2[k]);
                r52_fp12_sparse_layout(&acc,&acc,&line);
            }
        }
    }
    r52_fp12_conj(out,&acc); /* x=-0xd201000000010000 */
    return 0;
}
