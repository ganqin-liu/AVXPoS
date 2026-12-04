/* Exponent chain adapted from BLST pairing.c.
 * Copyright Supranational LLC
 * Licensed under Apache-2.0; see third_party/blst/LICENSE.
 * As the submitted R48 final_exp_vec: every multiply is the packed v3 graph,
 * every cyclotomic square (isolated or in a run) the packed v1 graph, and
 * multiply-then-square runs are fused (mul_n_sqr_vector). */
#include "pairing_r52_internal.h"

static void raise_x_half(r52_fp12 *o,const r52_fp12 *a)
{
    static const unsigned counts[]={2,3,9,32,15};r52_fp12 acc;
    r52_fp12_cyclo_sqr_n(&acc,a,1);
    for (unsigned i=0;i<sizeof(counts)/sizeof(counts[0]);++i) {
        r52_fp12_mul_n_sqr_layout(&acc,&acc,a,counts[i]);
    }
    r52_fp12_conj(o,&acc);
}
static void raise_x(r52_fp12 *o,const r52_fp12 *a)
{ raise_x_half(o,a);r52_fp12_cyclo_sqr_n(o,o,1); }

void r52_fp12_final_exp(r52_fp12 *o,const r52_fp12 *a)
{
    r52_fp12 z,y0,y1,y2,y3;
    r52_fp12_conj(&y1,a);r52_fp12_inv(&y2,a);r52_fp12_mul_layout(&z,&y1,&y2);
    r52_fp12_frob(&y2,&z,2);r52_fp12_mul_layout(&z,&z,&y2);
    /* Only after the easy part is z cyclotomic (or zero). */
    r52_fp12_cyclo_sqr_n(&y0,&z,1);raise_x(&y1,&y0);raise_x_half(&y2,&y1);
    r52_fp12_conj(&y3,&z);r52_fp12_mul_layout(&y1,&y1,&y3);
    r52_fp12_conj(&y1,&y1);r52_fp12_mul_layout(&y1,&y1,&y2);
    raise_x(&y2,&y1);raise_x(&y3,&y2);
    r52_fp12_conj(&y1,&y1);r52_fp12_mul_layout(&y3,&y3,&y1);r52_fp12_conj(&y1,&y1);
    r52_fp12_frob(&y1,&y1,3);r52_fp12_frob(&y2,&y2,2);r52_fp12_mul_layout(&y1,&y1,&y2);
    raise_x(&y2,&y3);r52_fp12_mul_layout(&y2,&y2,&y0);r52_fp12_mul_layout(&y2,&y2,&z);
    r52_fp12_mul_layout(&y1,&y1,&y2);r52_fp12_frob(&y2,&y3,1);r52_fp12_mul_layout(o,&y1,&y2);
}
