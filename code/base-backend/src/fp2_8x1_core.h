#ifndef FP2_8X1_CORE_H
#define FP2_8X1_CORE_H

#include "fp12_avx.h"

static inline void fp2_add_8x1w_core(fp_8x1w r0, fp_8x1w r1,
                                     const fp_8x1w a0, const fp_8x1w a1,
                                     const fp_8x1w b0, const fp_8x1w b1)
{
    add_fp_8x1w(r0, a0, b0);
    add_fp_8x1w(r1, a1, b1);
}
static inline void fp2_adlr_8x1w_core(fp_8x1w r0, fp_8x1w r1,
                                      const fp_8x1w a0, const fp_8x1w a1,
                                      const fp_8x1w b0, const fp_8x1w b1)
{
    adlr_fp_8x1w(r0, a0, b0);
    adlr_fp_8x1w(r1, a1, b1);
}
static inline void fp2_sub_8x1w_core(fp_8x1w r0, fp_8x1w r1,
                                     const fp_8x1w a0, const fp_8x1w a1,
                                     const fp_8x1w b0, const fp_8x1w b1)
{
    sub_fp_8x1w(r0, a0, b0);
    sub_fp_8x1w(r1, a1, b1);
}
static inline void fp2_sblr_8x1w_core(fp_8x1w r0, fp_8x1w r1,
                                      const fp_8x1w a0, const fp_8x1w a1,
                                      const fp_8x1w b0, const fp_8x1w b1)
{
    sblr_fp_8x1w(r0, a0, b0);
    sblr_fp_8x1w(r1, a1, b1);
}

static inline void fp2_mul_8x1w_core(fp_8x1w r0, fp_8x1w r1,
                                     const fp_8x1w a0, const fp_8x1w a1,
                                     const fp_8x1w b0, const fp_8x1w b1)
{
    fp_8x1w a0b0, a1b1, t0, t1;

    mul_fp_8x1w(a0b0, a0, b0);
    mul_fp_8x1w(a1b1, a1, b1);

    add_fp_8x1w(t0, a0, a1);
    add_fp_8x1w(t1, b0, b1);
    mul_fp_8x1w(r1, t0, t1);
    sub_fp_8x1w(r1, r1, a0b0);
    sub_fp_8x1w(r1, r1, a1b1);

    sub_fp_8x1w(r0, a0b0, a1b1);
}

static inline void fp2_sqr_8x1w_core(fp_8x1w r0, fp_8x1w r1,
                                     const fp_8x1w a0, const fp_8x1w a1)
{
    fp_8x1w x0, x1, t0, t1;
    int i;

    for (i = 0; i < NWORDS; i++)
    {
        x0[i] = a0[i];
        x1[i] = a1[i];
    }

    add_fp_8x1w(t0, x0, x1);
    sub_fp_8x1w(t1, x0, x1);
    mul_fp_8x1w(r0, t0, t1);

    mul_fp_8x1w(t0, x0, x1);
    add_fp_8x1w(r1, t0, t0);
}

static inline void fp2_mul_by_nonresidue_u_plus_1_8x1w_core(fp_8x1w r0, fp_8x1w r1,
                                                            const fp_8x1w a0, const fp_8x1w a1)
{
    sub_fp_8x1w(r0, a0, a1);
    add_fp_8x1w(r1, a0, a1);
}

#endif
