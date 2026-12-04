#include "fp12_avx.h"
#include "batch_avx.h"
#include "fp2_8x1_core.h"
#include "../src_blst/sha256.h"

#include <string.h>

typedef struct
{
    fp2_8x1x1w c[3];
} fp6_8x1w;

typedef struct
{
    fp6_8x1w c0;
    fp6_8x1w c1;
} fp12_8x1w;

typedef struct
{
    fp2x2_8x1x1w c[3];
} fp6x2_8x1w_lazy;

typedef struct
{
    fp2_8x1x1w X;
    fp2_8x1x1w Y;
    fp2_8x1x1w Z;
} point_e2_jac_8x1w;

typedef struct
{
    fp2_8x1x1w X;
    fp2_8x1x1w Y;
} point_e2_affine_8x1w;

typedef struct
{
    fp_8x1w X;
    fp_8x1w Y;
} point_e1_affine_8x1w;

static const vec384x Aprime_E21 = {
    {0},
    {TO_LIMB_T(0xe53a000003135242), TO_LIMB_T(0x01080c0fdef80285),
     TO_LIMB_T(0xe7889edbe340f6bd), TO_LIMB_T(0x0b51375126310601),
     TO_LIMB_T(0x02d6985717c744ab), TO_LIMB_T(0x1220b4e979ea5467)}};

static const vec384 Aprime_E11 = {
    TO_LIMB_T(0x2f65aa0e9af5aa51), TO_LIMB_T(0x86464c2d1e8416c3),
    TO_LIMB_T(0xb85ce591b7bd31e2), TO_LIMB_T(0x27e11c91b5f24e7c),
    TO_LIMB_T(0x28376eda6bfc1835), TO_LIMB_T(0x155455c3e5071d85)};

static void set_const_fp_from_vec384_8x1w(fp_8x1w r, const vec384 c)
{
    uint64_t active[NWORDS];
    int i;

    conv_u64_mont48_to_active_mpi(active, c);
    for (i = 0; i < NWORDS; i++)
        r[i] = _mm512_set1_epi64((long long)active[i]);
}

static void fp_copy_8x1w(fp_8x1w r, const fp_8x1w a)
{
    int i;
    for (i = 0; i < NWORDS; i++)
        r[i] = a[i];
}

static void fp_zero_8x1w(fp_8x1w r)
{
    int i;
    for (i = 0; i < NWORDS; i++)
        r[i] = _mm512_setzero_si512();
}

static void fp_neg_8x1w(fp_8x1w r, const fp_8x1w a)
{
    fp_8x1w z;
    fp_zero_8x1w(z);
    sub_fp_8x1w(r, z, a);
}

/*
 * Double-width helpers for lazy-reduction path.
 * Range is kept bounded with a single conditional correction on upper half.
 */
static void add_fpx2_8x1w_local(fpx2_8x1w r, const fpx2_8x1w a, const fpx2_8x1w b)
{
    const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
    const __m512i a4 = a[4], a5 = a[5], a6 = a[6], a7 = a[7];
    const __m512i a8 = a[8], a9 = a[9], a10 = a[10], a11 = a[11];
    const __m512i a12 = a[12], a13 = a[13], a14 = a[14], a15 = a[15];
    const __m512i b0 = b[0], b1 = b[1], b2 = b[2], b3 = b[3];
    const __m512i b4 = b[4], b5 = b[5], b6 = b[6], b7 = b[7];
    const __m512i b8 = b[8], b9 = b[9], b10 = b[10], b11 = b[11];
    const __m512i b12 = b[12], b13 = b[13], b14 = b[14], b15 = b[15];
    const __m512i p0 = VSET1(P48[0]), p1 = VSET1(P48[1]), p2 = VSET1(P48[2]);
    const __m512i p3 = VSET1(P48[3]), p4 = VSET1(P48[4]), p5 = VSET1(P48[5]);
    const __m512i p6 = VSET1(P48[6]), p7 = VSET1(P48[7]);
    const __m512i bmask = VSET1(BMASK);
    __m512i r0, r1, r2, r3, r4, r5, r6, r7;
    __m512i r8, r9, r10, r11, r12, r13, r14, r15, smask, t0;

    r0 = VADD(a0, b0);
    r1 = VADD(a1, b1);
    r2 = VADD(a2, b2);
    r3 = VADD(a3, b3);
    r4 = VADD(a4, b4);
    r5 = VADD(a5, b5);
    r6 = VADD(a6, b6);
    r7 = VADD(a7, b7);
    r8 = VADD(a8, b8);
    r9 = VADD(a9, b9);
    r10 = VADD(a10, b10);
    r11 = VADD(a11, b11);
    r12 = VADD(a12, b12);
    r13 = VADD(a13, b13);
    r14 = VADD(a14, b14);
    r15 = VADD(a15, b15);

    r8 = VSUB(r8, p0);
    r9 = VSUB(r9, p1);
    r10 = VSUB(r10, p2);
    r11 = VSUB(r11, p3);
    r12 = VSUB(r12, p4);
    r13 = VSUB(r13, p5);
    r14 = VSUB(r14, p6);
    r15 = VSUB(r15, p7);

    r1 = VADD(r1, VSRA(r0, BRADIX));
    r0 = VAND(r0, bmask);
    r2 = VADD(r2, VSRA(r1, BRADIX));
    r1 = VAND(r1, bmask);
    r3 = VADD(r3, VSRA(r2, BRADIX));
    r2 = VAND(r2, bmask);
    r4 = VADD(r4, VSRA(r3, BRADIX));
    r3 = VAND(r3, bmask);
    r5 = VADD(r5, VSRA(r4, BRADIX));
    r4 = VAND(r4, bmask);
    r6 = VADD(r6, VSRA(r5, BRADIX));
    r5 = VAND(r5, bmask);
    r7 = VADD(r7, VSRA(r6, BRADIX));
    r6 = VAND(r6, bmask);
    r8 = VADD(r8, VSRA(r7, BRADIX));
    r7 = VAND(r7, bmask);
    t0 = VADD(r9, VSRA(r8, BRADIX));
    t0 = VADD(r10, VSRA(t0, BRADIX));
    t0 = VADD(r11, VSRA(t0, BRADIX));
    t0 = VADD(r12, VSRA(t0, BRADIX));
    t0 = VADD(r13, VSRA(t0, BRADIX));
    t0 = VADD(r14, VSRA(t0, BRADIX));
    t0 = VADD(r15, VSRA(t0, BRADIX));

    smask = VSRA(t0, 63);
    r8 = VADD(r8, VAND(p0, smask));
    r9 = VADD(r9, VAND(p1, smask));
    r10 = VADD(r10, VAND(p2, smask));
    r11 = VADD(r11, VAND(p3, smask));
    r12 = VADD(r12, VAND(p4, smask));
    r13 = VADD(r13, VAND(p5, smask));
    r14 = VADD(r14, VAND(p6, smask));
    r15 = VADD(r15, VAND(p7, smask));

    r9 = VADD(r9, VSRA(r8, BRADIX));
    r8 = VAND(r8, bmask);
    r10 = VADD(r10, VSRA(r9, BRADIX));
    r9 = VAND(r9, bmask);
    r11 = VADD(r11, VSRA(r10, BRADIX));
    r10 = VAND(r10, bmask);
    r12 = VADD(r12, VSRA(r11, BRADIX));
    r11 = VAND(r11, bmask);
    r13 = VADD(r13, VSRA(r12, BRADIX));
    r12 = VAND(r12, bmask);
    r14 = VADD(r14, VSRA(r13, BRADIX));
    r13 = VAND(r13, bmask);
    r15 = VADD(r15, VSRA(r14, BRADIX));
    r14 = VAND(r14, bmask);
    r15 = VAND(r15, bmask);

    r[0] = r0;
    r[1] = r1;
    r[2] = r2;
    r[3] = r3;
    r[4] = r4;
    r[5] = r5;
    r[6] = r6;
    r[7] = r7;
    r[8] = r8;
    r[9] = r9;
    r[10] = r10;
    r[11] = r11;
    r[12] = r12;
    r[13] = r13;
    r[14] = r14;
    r[15] = r15;
}

static void sub_fpx2_8x1w_local(fpx2_8x1w r, const fpx2_8x1w a, const fpx2_8x1w b)
{
    const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
    const __m512i a4 = a[4], a5 = a[5], a6 = a[6], a7 = a[7];
    const __m512i a8 = a[8], a9 = a[9], a10 = a[10], a11 = a[11];
    const __m512i a12 = a[12], a13 = a[13], a14 = a[14], a15 = a[15];
    const __m512i b0 = b[0], b1 = b[1], b2 = b[2], b3 = b[3];
    const __m512i b4 = b[4], b5 = b[5], b6 = b[6], b7 = b[7];
    const __m512i b8 = b[8], b9 = b[9], b10 = b[10], b11 = b[11];
    const __m512i b12 = b[12], b13 = b[13], b14 = b[14], b15 = b[15];
    const __m512i p0 = VSET1(P48[0]), p1 = VSET1(P48[1]), p2 = VSET1(P48[2]);
    const __m512i p3 = VSET1(P48[3]), p4 = VSET1(P48[4]), p5 = VSET1(P48[5]);
    const __m512i p6 = VSET1(P48[6]), p7 = VSET1(P48[7]);
    const __m512i bmask = VSET1(BMASK);
    __m512i r0, r1, r2, r3, r4, r5, r6, r7;
    __m512i r8, r9, r10, r11, r12, r13, r14, r15, smask, t0;

    r0 = VSUB(a0, b0);
    r1 = VSUB(a1, b1);
    r2 = VSUB(a2, b2);
    r3 = VSUB(a3, b3);
    r4 = VSUB(a4, b4);
    r5 = VSUB(a5, b5);
    r6 = VSUB(a6, b6);
    r7 = VSUB(a7, b7);
    r8 = VSUB(a8, b8);
    r9 = VSUB(a9, b9);
    r10 = VSUB(a10, b10);
    r11 = VSUB(a11, b11);
    r12 = VSUB(a12, b12);
    r13 = VSUB(a13, b13);
    r14 = VSUB(a14, b14);
    r15 = VSUB(a15, b15);

    r1 = VADD(r1, VSRA(r0, BRADIX));
    r0 = VAND(r0, bmask);
    r2 = VADD(r2, VSRA(r1, BRADIX));
    r1 = VAND(r1, bmask);
    r3 = VADD(r3, VSRA(r2, BRADIX));
    r2 = VAND(r2, bmask);
    r4 = VADD(r4, VSRA(r3, BRADIX));
    r3 = VAND(r3, bmask);
    r5 = VADD(r5, VSRA(r4, BRADIX));
    r4 = VAND(r4, bmask);
    r6 = VADD(r6, VSRA(r5, BRADIX));
    r5 = VAND(r5, bmask);
    r7 = VADD(r7, VSRA(r6, BRADIX));
    r6 = VAND(r6, bmask);
    r8 = VADD(r8, VSRA(r7, BRADIX));
    r7 = VAND(r7, bmask);
    t0 = VADD(r9, VSRA(r8, BRADIX));
    t0 = VADD(r10, VSRA(t0, BRADIX));
    t0 = VADD(r11, VSRA(t0, BRADIX));
    t0 = VADD(r12, VSRA(t0, BRADIX));
    t0 = VADD(r13, VSRA(t0, BRADIX));
    t0 = VADD(r14, VSRA(t0, BRADIX));
    t0 = VADD(r15, VSRA(t0, BRADIX));

    smask = VSRA(t0, 63);
    r8 = VADD(r8, VAND(p0, smask));
    r9 = VADD(r9, VAND(p1, smask));
    r10 = VADD(r10, VAND(p2, smask));
    r11 = VADD(r11, VAND(p3, smask));
    r12 = VADD(r12, VAND(p4, smask));
    r13 = VADD(r13, VAND(p5, smask));
    r14 = VADD(r14, VAND(p6, smask));
    r15 = VADD(r15, VAND(p7, smask));

    r9 = VADD(r9, VSRA(r8, BRADIX));
    r8 = VAND(r8, bmask);
    r10 = VADD(r10, VSRA(r9, BRADIX));
    r9 = VAND(r9, bmask);
    r11 = VADD(r11, VSRA(r10, BRADIX));
    r10 = VAND(r10, bmask);
    r12 = VADD(r12, VSRA(r11, BRADIX));
    r11 = VAND(r11, bmask);
    r13 = VADD(r13, VSRA(r12, BRADIX));
    r12 = VAND(r12, bmask);
    r14 = VADD(r14, VSRA(r13, BRADIX));
    r13 = VAND(r13, bmask);
    r15 = VADD(r15, VSRA(r14, BRADIX));
    r14 = VAND(r14, bmask);
    r15 = VAND(r15, bmask);

    r[0] = r0;
    r[1] = r1;
    r[2] = r2;
    r[3] = r3;
    r[4] = r4;
    r[5] = r5;
    r[6] = r6;
    r[7] = r7;
    r[8] = r8;
    r[9] = r9;
    r[10] = r10;
    r[11] = r11;
    r[12] = r12;
    r[13] = r13;
    r[14] = r14;
    r[15] = r15;
}

static void fp2_mul_x2_lazy(fp2x2_8x1x1w *r, const fp2_8x1x1w *a, const fp2_8x1x1w *b);
static void fp2_sqr_x2_lazy(fp2x2_8x1x1w *r, const fp2_8x1x1w *a);
static void redc_fp2x2_lazy(fp2_8x1x1w *r, const fp2x2_8x1x1w *a);

void fp2_add_8x1(fp2_8x1x1w *r, const fp2_8x1x1w *a, const fp2_8x1x1w *b)
{
    fp2_add_8x1w_core((*r)[0], (*r)[1], (*a)[0], (*a)[1], (*b)[0], (*b)[1]);
}

void fp2_adlr_8x1(fp2_8x1x1w *r, const fp2_8x1x1w *a, const fp2_8x1x1w *b)
{
    fp2_adlr_8x1w_core((*r)[0], (*r)[1], (*a)[0], (*a)[1], (*b)[0], (*b)[1]);
}

static void fp2_sub_8x1(fp2_8x1x1w *r, const fp2_8x1x1w *a, const fp2_8x1x1w *b)
{
    fp2_sub_8x1w_core((*r)[0], (*r)[1], (*a)[0], (*a)[1], (*b)[0], (*b)[1]);
}

static void fp2_sblr_8x1(fp2_8x1x1w *r, const fp2_8x1x1w *a, const fp2_8x1x1w *b)
{
    fp2_sblr_8x1w_core((*r)[0], (*r)[1], (*a)[0], (*a)[1], (*b)[0], (*b)[1]);
}

static void fp2_mul_mont_8x1(fp2_8x1x1w *r, const fp2_8x1x1w *a, const fp2_8x1x1w *b)
{
    fp2x2_8x1x1w rx;
    fp2_mul_x2_lazy(&rx, a, b);
    redc_fp2x2_lazy(r, &rx);
}

static void fp2_mul_by_nonresidue_u_plus_1_8x1(fp2_8x1x1w *r, const fp2_8x1x1w *a)
{
    fp2_mul_by_nonresidue_u_plus_1_8x1w_core((*r)[0], (*r)[1], (*a)[0], (*a)[1]);
}

static void fp2x2_add_lazy(fp2x2_8x1x1w *r, const fp2x2_8x1x1w *a, const fp2x2_8x1x1w *b)
{
    add_fpx2_8x1w_local((*r)[0], (*a)[0], (*b)[0]);
    add_fpx2_8x1w_local((*r)[1], (*a)[1], (*b)[1]);
}

static void fp2x2_sub_lazy(fp2x2_8x1x1w *r, const fp2x2_8x1x1w *a, const fp2x2_8x1x1w *b)
{
    sub_fpx2_8x1w_local((*r)[0], (*a)[0], (*b)[0]);
    sub_fpx2_8x1w_local((*r)[1], (*a)[1], (*b)[1]);
}

static void fp2_mul_x2_lazy(fp2x2_8x1x1w *r, const fp2_8x1x1w *a, const fp2_8x1x1w *b)
{
    fp_8x1w t0, t1;
    fpx2_8x1w a0b0, a1b1, cross;

    mul_fpx2_8x1w(a0b0, (*a)[0], (*b)[0]);
    mul_fpx2_8x1w(a1b1, (*a)[1], (*b)[1]);

    adlr_fp_8x1w(t0, (*a)[0], (*a)[1]);
    adlr_fp_8x1w(t1, (*b)[0], (*b)[1]);
    mul_fpx2_8x1w(cross, t0, t1);

    sub_fpx2_8x1w_local(cross, cross, a0b0);
    sub_fpx2_8x1w_local((*r)[1], cross, a1b1);
    sub_fpx2_8x1w_local((*r)[0], a0b0, a1b1);
}

static void fp2_sqr_x2_lazy(fp2x2_8x1x1w *r, const fp2_8x1x1w *a)
{
    fp_8x1w t0, t1;
    fpx2_8x1w ab;

    adlr_fp_8x1w(t0, (*a)[0], (*a)[1]);
    sblr_fp_8x1w(t1, (*a)[0], (*a)[1]);
    mul_fpx2_8x1w((*r)[0], t0, t1);

    mul_fpx2_8x1w(ab, (*a)[0], (*a)[1]);
    add_fpx2_8x1w_local((*r)[1], ab, ab);
}

static void fp2x2_mul_by_nonresidue_u_plus_1_lazy(fp2x2_8x1x1w *r, const fp2x2_8x1x1w *a)
{
    sub_fpx2_8x1w_local((*r)[0], (*a)[0], (*a)[1]);
    add_fpx2_8x1w_local((*r)[1], (*a)[0], (*a)[1]);
}

static void redc_fp2x2_lazy(fp2_8x1x1w *r, const fp2x2_8x1x1w *a)
{
    redc_fpx2_8x1w((*r)[0], (*a)[0]);
    redc_fpx2_8x1w((*r)[1], (*a)[1]);
}

static void fp6x2_sub_lazy(fp6x2_8x1w_lazy *r, const fp6x2_8x1w_lazy *a, const fp6x2_8x1w_lazy *b)
{
    int i;
    for (i = 0; i < 3; i++)
        fp2x2_sub_lazy(&r->c[i], &a->c[i], &b->c[i]);
}

static void fp6_mul_x2_lazy(fp6x2_8x1w_lazy *r, const fp6_8x1w *a, const fp6_8x1w *b)
{
    fp2x2_8x1x1w t0, t1, t2, ta, tb;
    fp2_8x1x1w aa, bb;

    fp2_mul_x2_lazy(&t0, &a->c[0], &b->c[0]);
    fp2_mul_x2_lazy(&t1, &a->c[1], &b->c[1]);
    fp2_mul_x2_lazy(&t2, &a->c[2], &b->c[2]);

    fp2_add_8x1(&aa, &a->c[1], &a->c[2]);
    fp2_add_8x1(&bb, &b->c[1], &b->c[2]);
    fp2_mul_x2_lazy(&r->c[0], &aa, &bb);
    fp2x2_sub_lazy(&r->c[0], &r->c[0], &t1);
    fp2x2_sub_lazy(&r->c[0], &r->c[0], &t2);
    fp2x2_mul_by_nonresidue_u_plus_1_lazy(&ta, &r->c[0]);
    fp2x2_add_lazy(&r->c[0], &ta, &t0);

    fp2_add_8x1(&aa, &a->c[0], &a->c[1]);
    fp2_add_8x1(&bb, &b->c[0], &b->c[1]);
    fp2_mul_x2_lazy(&r->c[1], &aa, &bb);
    fp2x2_sub_lazy(&r->c[1], &r->c[1], &t0);
    fp2x2_sub_lazy(&r->c[1], &r->c[1], &t1);
    fp2x2_mul_by_nonresidue_u_plus_1_lazy(&tb, &t2);
    fp2x2_add_lazy(&r->c[1], &r->c[1], &tb);

    fp2_add_8x1(&aa, &a->c[0], &a->c[2]);
    fp2_add_8x1(&bb, &b->c[0], &b->c[2]);
    fp2_mul_x2_lazy(&r->c[2], &aa, &bb);
    fp2x2_sub_lazy(&r->c[2], &r->c[2], &t0);
    fp2x2_sub_lazy(&r->c[2], &r->c[2], &t2);
    fp2x2_add_lazy(&r->c[2], &r->c[2], &t1);
}

static void redc_fp6x2_lazy(fp6_8x1w *r, const fp6x2_8x1w_lazy *a)
{
    int i;
    for (i = 0; i < 3; i++)
        redc_fp2x2_lazy(&r->c[i], &a->c[i]);
}

static void fp6_mul_by_v_8x1(fp6_8x1w *r, const fp6_8x1w *a)
{
    fp6_8x1w t;

    fp2_mul_by_nonresidue_u_plus_1_8x1(&t.c[0], &a->c[2]);
    fp_copy_8x1w(t.c[1][0], a->c[0][0]);
    fp_copy_8x1w(t.c[1][1], a->c[0][1]);
    fp_copy_8x1w(t.c[2][0], a->c[1][0]);
    fp_copy_8x1w(t.c[2][1], a->c[1][1]);
    *r = t;
}

static void fp6_add_8x1(fp6_8x1w *r, const fp6_8x1w *a, const fp6_8x1w *b)
{
    int i;
    for (i = 0; i < 3; i++)
        fp2_add_8x1(&r->c[i], &a->c[i], &b->c[i]);
}

static void fp6_sub_8x1(fp6_8x1w *r, const fp6_8x1w *a, const fp6_8x1w *b)
{
    int i;
    for (i = 0; i < 3; i++)
        fp2_sub_8x1(&r->c[i], &a->c[i], &b->c[i]);
}

static void fp2_sqr_mont_8x1(fp2_8x1x1w *r, const fp2_8x1x1w *a);

static void fp6_mul_mont_8x1(fp6_8x1w *r, const fp6_8x1w *a, const fp6_8x1w *b)
{
    fp6x2_8x1w_lazy rx;

    fp6_mul_x2_lazy(&rx, a, b);
    redc_fp6x2_lazy(r, &rx);
}

static void fp6_sqr_mont_8x1(fp6_8x1w *r, const fp6_8x1w *a)
{
    fp2x2_8x1x1w s0, m01, m12, s2, rx;
    fp2_8x1x1w t;

    fp2_sqr_x2_lazy(&s0, &a->c[0]);

    fp2_mul_x2_lazy(&m01, &a->c[0], &a->c[1]);
    fp2x2_add_lazy(&m01, &m01, &m01);

    fp2_mul_x2_lazy(&m12, &a->c[1], &a->c[2]);
    fp2x2_add_lazy(&m12, &m12, &m12);

    fp2_sqr_x2_lazy(&s2, &a->c[2]);

    fp2_add_8x1(&t, &a->c[2], &a->c[1]);
    fp2_add_8x1(&t, &t, &a->c[0]);
    fp2_sqr_x2_lazy(&rx, &t);
    fp2x2_sub_lazy(&rx, &rx, &s0);
    fp2x2_sub_lazy(&rx, &rx, &s2);
    fp2x2_sub_lazy(&rx, &rx, &m01);
    fp2x2_sub_lazy(&rx, &rx, &m12);
    redc_fp2x2_lazy(&r->c[2], &rx);

    fp2x2_mul_by_nonresidue_u_plus_1_lazy(&rx, &m12);
    fp2x2_add_lazy(&rx, &rx, &s0);
    redc_fp2x2_lazy(&r->c[0], &rx);

    fp2x2_mul_by_nonresidue_u_plus_1_lazy(&rx, &s2);
    fp2x2_add_lazy(&rx, &rx, &m01);
    redc_fp2x2_lazy(&r->c[1], &rx);
}

static void fp12_mul_mont_8x1(fp12_8x1w *r, const fp12_8x1w *a, const fp12_8x1w *b)
{
    fp12_8x1w aa, bb;
    fp6x2_8x1w_lazy t0, t1, rx;
    fp6_8x1w t2, t3;

    aa = *a;
    bb = *b;

    fp6_mul_x2_lazy(&t0, &aa.c0, &bb.c0);
    fp6_mul_x2_lazy(&t1, &aa.c1, &bb.c1);

    /* r.c1 = (a0+a1)*(b0+b1) - a0*b0 - a1*b1 */
    fp6_add_8x1(&t2, &aa.c0, &aa.c1);
    fp6_add_8x1(&t3, &bb.c0, &bb.c1);
    fp6_mul_x2_lazy(&rx, &t3, &t2);
    fp6x2_sub_lazy(&rx, &rx, &t0);
    fp6x2_sub_lazy(&rx, &rx, &t1);
    redc_fp6x2_lazy(&r->c1, &rx);

    /* r.c0 = a0*b0 + v*(a1*b1) */
    fp2x2_mul_by_nonresidue_u_plus_1_lazy(&rx.c[0], &t1.c[2]);
    fp2x2_add_lazy(&rx.c[0], &rx.c[0], &t0.c[0]);
    fp2x2_add_lazy(&rx.c[1], &t0.c[1], &t1.c[0]);
    fp2x2_add_lazy(&rx.c[2], &t0.c[2], &t1.c[1]);
    redc_fp6x2_lazy(&r->c0, &rx);
}

static void fp2_copy_8x1(fp2_8x1x1w *r, const fp2_8x1x1w *a)
{
    fp_copy_8x1w((*r)[0], (*a)[0]);
    fp_copy_8x1w((*r)[1], (*a)[1]);
}

static void fp2_zero_8x1(fp2_8x1x1w *r)
{
    fp_zero_8x1w((*r)[0]);
    fp_zero_8x1w((*r)[1]);
}

static void fp2_neg_8x1(fp2_8x1x1w *r, const fp2_8x1x1w *a)
{
    fp_neg_8x1w((*r)[0], (*a)[0]);
    fp_neg_8x1w((*r)[1], (*a)[1]);
}

static void fp2_sqr_mont_8x1(fp2_8x1x1w *r, const fp2_8x1x1w *a)
{
    fp2x2_8x1x1w rx;
    fp2_sqr_x2_lazy(&rx, a);
    redc_fp2x2_lazy(r, &rx);
}

void fp2_mul_8x1(fp2_8x1x1w r, const fp2_8x1x1w a, const fp2_8x1x1w b)
{
    // fp2_8x1x1w av, bv, rv;
    // int i;

    // for (i = 0; i < NWORDS; i++)
    // {
    //     av[0][i] = a[0][i];
    //     av[1][i] = a[1][i];
    //     bv[0][i] = b[0][i];
    //     bv[1][i] = b[1][i];
    // }

    fp2_mul_mont_8x1(r, a, b);

    // for (i = 0; i < NWORDS; i++)
    // {
    //     r[0][i] = rv[0][i];
    //     r[1][i] = rv[1][i];
    // }
}

void fp2_sqr_8x1(fp2_8x1x1w r, const fp2_8x1x1w a)
{
    // fp2_8x1x1w av, rv;
    // int i;

    // for (i = 0; i < NWORDS; i++)
    // {
    //     av[0][i] = a[0][i];
    //     av[1][i] = a[1][i];
    // }

    fp2_sqr_mont_8x1(r, a);

    // for (i = 0; i < NWORDS; i++)
    // {
    //     r[0][i] = rv[0][i];
    //     r[1][i] = rv[1][i];
    // }
}

static void fp2_mul_by_3_8x1(fp2_8x1x1w *r, const fp2_8x1x1w *a)
{
    fp2_8x1x1w t;
    fp2_add_8x1(&t, a, a);
    fp2_add_8x1(r, &t, a);
}

static void fp2_mul_by_8_8x1(fp2_8x1x1w *r, const fp2_8x1x1w *a)
{
    fp2_8x1x1w t;
    fp2_add_8x1(&t, a, a);
    fp2_add_8x1(&t, &t, &t);
    fp2_add_8x1(r, &t, &t);
}

static void fp2_lshift2_8x1(fp2_8x1x1w *r, const fp2_8x1x1w *a)
{
    fp2_8x1x1w t;
    fp2_add_8x1(&t, a, a);
    fp2_add_8x1(r, &t, &t);
}

static void fp2_mul_fp_8x1(fp2_8x1x1w *r, const fp2_8x1x1w *a, const fp_8x1w b)
{
    mul_fp_8x1w((*r)[0], (*a)[0], b);
    mul_fp_8x1w((*r)[1], (*a)[1], b);
}

static void fp12_zero_8x1(fp12_8x1w *r)
{
    int i;

    for (i = 0; i < 3; i++)
    {
        fp2_zero_8x1(&r->c0.c[i]);
        fp2_zero_8x1(&r->c1.c[i]);
    }
}

static void fp12_set_one_alllanes_8x1(fp12_8x1w *r)
{
    static const uint64_t one48[NWORDS] = {ONE_MONT_P_R48};
    int i;

    fp12_zero_8x1(r);
    for (i = 0; i < NWORDS; i++)
    {
        r->c0.c[0][0][i] = _mm512_set1_epi64((long long)one48[i]);
        r->c0.c[0][1][i] = _mm512_setzero_si512();
    }
}

static void fp12_sqr_mont_8x1(fp12_8x1w *r, const fp12_8x1w *a)
{
    fp6_8x1w t0, t1, t2;

    fp6_add_8x1(&t0, &a->c0, &a->c1);
    fp6_mul_by_v_8x1(&t1, &a->c1);
    fp6_add_8x1(&t1, &a->c0, &t1);

    fp6_mul_mont_8x1(&t0, &t0, &t1);
    fp6_mul_mont_8x1(&t1, &a->c0, &a->c1);

    fp6_add_8x1(&r->c1, &t1, &t1);

    fp6_sub_8x1(&t2, &t0, &t1);
    fp6_mul_by_v_8x1(&t1, &t1);
    fp6_sub_8x1(&r->c0, &t2, &t1);
}

static void fp12_conjugate_8x1(fp12_8x1w *a)
{
    int i;

    for (i = 0; i < 3; i++)
        fp2_neg_8x1(&a->c1.c[i], &a->c1.c[i]);
}

/* Sparse helpers for Miller line multiplication (blst mul_by_xy00z0 path). */
static void fp6_mul_by_0y0_x2_lazy(fp6x2_8x1w_lazy *r, const fp6_8x1w *a,
                                   const fp2_8x1x1w *b)
{
    fp2_mul_x2_lazy(&r->c[1], &a->c[2], b); /* borrow c1 */
    fp2x2_mul_by_nonresidue_u_plus_1_lazy(&r->c[0], &r->c[1]);
    fp2_mul_x2_lazy(&r->c[1], &a->c[0], b);
    fp2_mul_x2_lazy(&r->c[2], &a->c[1], b);
}

static void fp6_mul_by_xy0_x2_lazy(fp6x2_8x1w_lazy *r, const fp6_8x1w *a,
                                   const fp2_8x1x1w *b0, const fp2_8x1x1w *b1)
{
    fp2x2_8x1x1w t0, t1;
    fp2_8x1x1w aa, bb;

    fp2_mul_x2_lazy(&t0, &a->c[0], b0);
    fp2_mul_x2_lazy(&t1, &a->c[1], b1);

    /* r0 = (a2*b1)*(u+1) + a0*b0 */
    fp2_mul_x2_lazy(&r->c[1], &a->c[2], b1); /* borrow c1 */
    fp2x2_mul_by_nonresidue_u_plus_1_lazy(&r->c[0], &r->c[1]);
    fp2x2_add_lazy(&r->c[0], &r->c[0], &t0);

    /* r1 = (a0+a1)*(b0+b1) - a0*b0 - a1*b1 */
    fp2_add_8x1(&aa, &a->c[0], &a->c[1]);
    fp2_add_8x1(&bb, b0, b1);
    fp2_mul_x2_lazy(&r->c[1], &aa, &bb);
    fp2x2_sub_lazy(&r->c[1], &r->c[1], &t0);
    fp2x2_sub_lazy(&r->c[1], &r->c[1], &t1);

    /* r2 = a2*b0 + a1*b1 */
    fp2_mul_x2_lazy(&r->c[2], &a->c[2], b0);
    fp2x2_add_lazy(&r->c[2], &r->c[2], &t1);
}

static void fp12_mul_by_line_8x1(fp12_8x1w *r, const fp12_8x1w *a,
                                 const fp2_8x1x1w *l0, const fp2_8x1x1w *l1,
                                 const fp2_8x1x1w *l2)
{
    fp12_8x1w aa;
    fp6_8x1w t2;
    fp6x2_8x1w_lazy t0, t1, rx;
    fp2_8x1x1w b0, b1;

    aa = *a; /* in-place safe: r can alias a */

    fp6_mul_by_xy0_x2_lazy(&t0, &aa.c0, l0, l1);
    fp6_mul_by_0y0_x2_lazy(&t1, &aa.c1, l2);

    /* r.c1 = (a0+a1)*(b0+b1) - a0*b0 - a1*b1 */
    fp2_copy_8x1(&b0, l0);
    fp2_add_8x1(&b1, l1, l2);
    fp6_add_8x1(&t2, &aa.c0, &aa.c1);
    fp6_mul_by_xy0_x2_lazy(&rx, &t2, &b0, &b1);
    fp6x2_sub_lazy(&rx, &rx, &t0);
    fp6x2_sub_lazy(&rx, &rx, &t1);
    redc_fp6x2_lazy(&r->c1, &rx);

    /* r.c0 = a0*b0 + v*(a1*b1) */
    fp2x2_mul_by_nonresidue_u_plus_1_lazy(&rx.c[0], &t1.c[2]);
    fp2x2_add_lazy(&rx.c[0], &rx.c[0], &t0.c[0]);
    fp2x2_add_lazy(&rx.c[1], &t0.c[1], &t1.c[0]);
    fp2x2_add_lazy(&rx.c[2], &t0.c[2], &t1.c[1]);
    redc_fp6x2_lazy(&r->c0, &rx);
}

static void load_fp_lane(fp_8x1w out, const blst_fp *in, int lane)
{
    uint64_t active[NWORDS];

    conv_u64_mont48_to_active_mpi(active, in->l);
    set_channel_8x1w(out, active, lane);
}

static void store_fp_lane(blst_fp *out, const fp_8x1w in, int lane)
{
    uint64_t active[NWORDS];

    get_channel_8x1w(active, in, lane);
    conv_active_to_u64_mont48_mpi(out->l, active);
}

static void load_fp2_lane(fp2_8x1x1w *out, const blst_fp2 *in, int lane)
{
    load_fp_lane((*out)[0], &in->fp[0], lane);
    load_fp_lane((*out)[1], &in->fp[1], lane);
}

static void store_fp2_lane(blst_fp2 *out, const fp2_8x1x1w *in, int lane)
{
    store_fp_lane(&out->fp[0], (*in)[0], lane);
    store_fp_lane(&out->fp[1], (*in)[1], lane);
}

static void load_fp6_lane(fp6_8x1w *out, const blst_fp6 *in, int lane)
{
    int i;
    for (i = 0; i < 3; i++)
        load_fp2_lane(&out->c[i], &in->fp2[i], lane);
}

static void store_fp6_lane(blst_fp6 *out, const fp6_8x1w *in, int lane)
{
    int i;
    for (i = 0; i < 3; i++)
        store_fp2_lane(&out->fp2[i], &in->c[i], lane);
}

static void load_fp12_lane(fp12_8x1w *out, const blst_fp12 *in, int lane)
{
    load_fp6_lane(&out->c0, &in->fp6[0], lane);
    load_fp6_lane(&out->c1, &in->fp6[1], lane);
}

static void store_fp12_lane(blst_fp12 *out, const fp12_8x1w *in, int lane)
{
    store_fp6_lane(&out->fp6[0], &in->c0, lane);
    store_fp6_lane(&out->fp6[1], &in->c1, lane);
}

static void store_fp12_terms_8x1_local(vec384fp12 out[8], const fp12_8x1w *in)
{
    uint64_t lanes[8][2][3][2][NWORDS];
    uint64_t tmp[8];
    int half, c, limb, lane;

    for (half = 0; half < 2; half++)
    {
        const fp6_8x1w *src = (half == 0) ? &in->c0 : &in->c1;
        for (c = 0; c < 3; c++)
        {
            for (limb = 0; limb < NWORDS; limb++)
            {
                _mm512_storeu_si512((void *)tmp, src->c[c][0][limb]);
                for (lane = 0; lane < 8; lane++)
                    lanes[lane][half][c][0][limb] = tmp[lane];
                _mm512_storeu_si512((void *)tmp, src->c[c][1][limb]);
                for (lane = 0; lane < 8; lane++)
                    lanes[lane][half][c][1][limb] = tmp[lane];
            }
        }
    }

    for (lane = 0; lane < 8; lane++)
    {
        for (half = 0; half < 2; half++)
        {
            for (c = 0; c < 3; c++)
            {
                conv_active_to_u64_mont48_mpi(out[lane][half][c][0],
                                              lanes[lane][half][c][0]);
                conv_active_to_u64_mont48_mpi(out[lane][half][c][1],
                                              lanes[lane][half][c][1]);
            }
        }
    }
}

static void load_fp12_terms_8x1_local(fp12_8x1w *out, const vec384fp12 in[8])
{
    __m512i tre[SWORDS], tim[SWORDS];
    int half, c, i;

    for (half = 0; half < 2; half++)
    {
        fp6_8x1w *dst6 = (half == 0) ? &out->c0 : &out->c1;
        for (c = 0; c < 3; c++)
        {
            for (i = 0; i < SWORDS; i++)
            {
                tre[i] = VSET(in[7][half][c][0][i], in[6][half][c][0][i],
                              in[5][half][c][0][i], in[4][half][c][0][i],
                              in[3][half][c][0][i], in[2][half][c][0][i],
                              in[1][half][c][0][i], in[0][half][c][0][i]);
                tim[i] = VSET(in[7][half][c][1][i], in[6][half][c][1][i],
                              in[5][half][c][1][i], in[4][half][c][1][i],
                              in[3][half][c][1][i], in[2][half][c][1][i],
                              in[1][half][c][1][i], in[0][half][c][1][i]);
            }
            conv_64to48_fp_8x1w(dst6->c[c][0], tre);
            conv_64to48_fp_8x1w(dst6->c[c][1], tim);
        }
    }
}

static void load_fp2_lane_from_vec384x(fp2_8x1x1w *out, const vec384x in, int lane);
static void line_dbl_8x1(fp2_8x1x1w *l0, fp2_8x1x1w *l1, fp2_8x1x1w *l2,
                         point_e2_jac_8x1w *T, const point_e2_jac_8x1w *Q);
static void line_add_8x1(fp2_8x1x1w *l0, fp2_8x1x1w *l1, fp2_8x1x1w *l2,
                         point_e2_jac_8x1w *T, const point_e2_jac_8x1w *R,
                         const point_e2_affine_8x1w *Q);

void fp12_mul_8x1(blst_fp12 *ret, const blst_fp12 *a, const blst_fp12 *b)
{
    fp12_8x1w av, bv, rv;

    fp12_zero_8x1(&av);
    fp12_zero_8x1(&bv);
    load_fp12_lane(&av, a, 0);
    load_fp12_lane(&bv, b, 0);
    fp12_mul_mont_8x1(&rv, &av, &bv);
    store_fp12_lane(ret, &rv, 0);
}

void fp12_sqr_8x1(blst_fp12 *ret, const blst_fp12 *a)
{
    fp12_8x1w av, rv;

    fp12_zero_8x1(&av);
    load_fp12_lane(&av, a, 0);
    fp12_sqr_mont_8x1(&rv, &av);
    store_fp12_lane(ret, &rv, 0);
}

void fp12_mul_by_line_8x(blst_fp12 ret[8], const blst_fp12 a[8],
                         const vec384fp6 line[8])
{
    fp12_8x1w av, rv;
    fp2_8x1x1w l0, l1, l2;
    __m512i l0re[SWORDS], l0im[SWORDS], l1re[SWORDS], l1im[SWORDS], l2re[SWORDS], l2im[SWORDS];
    int i;

    load_fp12_terms_8x1_local(&av, (const vec384fp12 *)a);
    for (i = 0; i < SWORDS; i++)
    {
        l0re[i] = VSET(line[7][0][0][i], line[6][0][0][i], line[5][0][0][i], line[4][0][0][i],
                       line[3][0][0][i], line[2][0][0][i], line[1][0][0][i], line[0][0][0][i]);
        l0im[i] = VSET(line[7][0][1][i], line[6][0][1][i], line[5][0][1][i], line[4][0][1][i],
                       line[3][0][1][i], line[2][0][1][i], line[1][0][1][i], line[0][0][1][i]);
        l1re[i] = VSET(line[7][1][0][i], line[6][1][0][i], line[5][1][0][i], line[4][1][0][i],
                       line[3][1][0][i], line[2][1][0][i], line[1][1][0][i], line[0][1][0][i]);
        l1im[i] = VSET(line[7][1][1][i], line[6][1][1][i], line[5][1][1][i], line[4][1][1][i],
                       line[3][1][1][i], line[2][1][1][i], line[1][1][1][i], line[0][1][1][i]);
        l2re[i] = VSET(line[7][2][0][i], line[6][2][0][i], line[5][2][0][i], line[4][2][0][i],
                       line[3][2][0][i], line[2][2][0][i], line[1][2][0][i], line[0][2][0][i]);
        l2im[i] = VSET(line[7][2][1][i], line[6][2][1][i], line[5][2][1][i], line[4][2][1][i],
                       line[3][2][1][i], line[2][2][1][i], line[1][2][1][i], line[0][2][1][i]);
    }
    conv_64to48_fp_8x1w(l0[0], l0re);
    conv_64to48_fp_8x1w(l0[1], l0im);
    conv_64to48_fp_8x1w(l1[0], l1re);
    conv_64to48_fp_8x1w(l1[1], l1im);
    conv_64to48_fp_8x1w(l2[0], l2re);
    conv_64to48_fp_8x1w(l2[1], l2im);

    fp12_mul_by_line_8x1(&rv, &av, &l0, &l1, &l2);
    store_fp12_terms_8x1_local((vec384fp12 *)ret, &rv);
}

void line_dbl_8x(vec384fp6 line[8], POINTonE23 T[8], const POINTonE23 Q[8])
{
    point_e2_jac_8x1w Tv, Qv;
    fp2_8x1x1w l0, l1, l2;
    __m512i tx0[SWORDS], tx1[SWORDS], ty0[SWORDS], ty1[SWORDS], tz0[SWORDS], tz1[SWORDS];
    __m512i qx0[SWORDS], qx1[SWORDS], qy0[SWORDS], qy1[SWORDS], qz0[SWORDS], qz1[SWORDS];
    __m512i tl0c0[SWORDS], tl0c1[SWORDS], tl1c0[SWORDS], tl1c1[SWORDS], tl2c0[SWORDS], tl2c1[SWORDS];
    uint64_t ux0[SWORDS][8], ux1[SWORDS][8], uy0[SWORDS][8], uy1[SWORDS][8], uz0[SWORDS][8], uz1[SWORDS][8];
    uint64_t ul0c0[SWORDS][8], ul0c1[SWORDS][8], ul1c0[SWORDS][8], ul1c1[SWORDS][8], ul2c0[SWORDS][8], ul2c1[SWORDS][8];
    int lane;

    for (int i = 0; i < SWORDS; i++)
    {
        tx0[i] = VSET(T[7].X[0][i], T[6].X[0][i], T[5].X[0][i], T[4].X[0][i],
                      T[3].X[0][i], T[2].X[0][i], T[1].X[0][i], T[0].X[0][i]);
        tx1[i] = VSET(T[7].X[1][i], T[6].X[1][i], T[5].X[1][i], T[4].X[1][i],
                      T[3].X[1][i], T[2].X[1][i], T[1].X[1][i], T[0].X[1][i]);
        ty0[i] = VSET(T[7].Y[0][i], T[6].Y[0][i], T[5].Y[0][i], T[4].Y[0][i],
                      T[3].Y[0][i], T[2].Y[0][i], T[1].Y[0][i], T[0].Y[0][i]);
        ty1[i] = VSET(T[7].Y[1][i], T[6].Y[1][i], T[5].Y[1][i], T[4].Y[1][i],
                      T[3].Y[1][i], T[2].Y[1][i], T[1].Y[1][i], T[0].Y[1][i]);
        tz0[i] = VSET(T[7].Z[0][i], T[6].Z[0][i], T[5].Z[0][i], T[4].Z[0][i],
                      T[3].Z[0][i], T[2].Z[0][i], T[1].Z[0][i], T[0].Z[0][i]);
        tz1[i] = VSET(T[7].Z[1][i], T[6].Z[1][i], T[5].Z[1][i], T[4].Z[1][i],
                      T[3].Z[1][i], T[2].Z[1][i], T[1].Z[1][i], T[0].Z[1][i]);

        qx0[i] = VSET(Q[7].X[0][i], Q[6].X[0][i], Q[5].X[0][i], Q[4].X[0][i],
                      Q[3].X[0][i], Q[2].X[0][i], Q[1].X[0][i], Q[0].X[0][i]);
        qx1[i] = VSET(Q[7].X[1][i], Q[6].X[1][i], Q[5].X[1][i], Q[4].X[1][i],
                      Q[3].X[1][i], Q[2].X[1][i], Q[1].X[1][i], Q[0].X[1][i]);
        qy0[i] = VSET(Q[7].Y[0][i], Q[6].Y[0][i], Q[5].Y[0][i], Q[4].Y[0][i],
                      Q[3].Y[0][i], Q[2].Y[0][i], Q[1].Y[0][i], Q[0].Y[0][i]);
        qy1[i] = VSET(Q[7].Y[1][i], Q[6].Y[1][i], Q[5].Y[1][i], Q[4].Y[1][i],
                      Q[3].Y[1][i], Q[2].Y[1][i], Q[1].Y[1][i], Q[0].Y[1][i]);
        qz0[i] = VSET(Q[7].Z[0][i], Q[6].Z[0][i], Q[5].Z[0][i], Q[4].Z[0][i],
                      Q[3].Z[0][i], Q[2].Z[0][i], Q[1].Z[0][i], Q[0].Z[0][i]);
        qz1[i] = VSET(Q[7].Z[1][i], Q[6].Z[1][i], Q[5].Z[1][i], Q[4].Z[1][i],
                      Q[3].Z[1][i], Q[2].Z[1][i], Q[1].Z[1][i], Q[0].Z[1][i]);
    }

    conv_64to48_fp_8x1w(Tv.X[0], tx0);
    conv_64to48_fp_8x1w(Tv.X[1], tx1);
    conv_64to48_fp_8x1w(Tv.Y[0], ty0);
    conv_64to48_fp_8x1w(Tv.Y[1], ty1);
    conv_64to48_fp_8x1w(Tv.Z[0], tz0);
    conv_64to48_fp_8x1w(Tv.Z[1], tz1);

    conv_64to48_fp_8x1w(Qv.X[0], qx0);
    conv_64to48_fp_8x1w(Qv.X[1], qx1);
    conv_64to48_fp_8x1w(Qv.Y[0], qy0);
    conv_64to48_fp_8x1w(Qv.Y[1], qy1);
    conv_64to48_fp_8x1w(Qv.Z[0], qz0);
    conv_64to48_fp_8x1w(Qv.Z[1], qz1);

    line_dbl_8x1(&l0, &l1, &l2, &Tv, &Qv);

    conv_48to64_fp_8x1w(tx0, Tv.X[0]);
    conv_48to64_fp_8x1w(tx1, Tv.X[1]);
    conv_48to64_fp_8x1w(ty0, Tv.Y[0]);
    conv_48to64_fp_8x1w(ty1, Tv.Y[1]);
    conv_48to64_fp_8x1w(tz0, Tv.Z[0]);
    conv_48to64_fp_8x1w(tz1, Tv.Z[1]);

    conv_48to64_fp_8x1w(tl0c0, l0[0]);
    conv_48to64_fp_8x1w(tl0c1, l0[1]);
    conv_48to64_fp_8x1w(tl1c0, l1[0]);
    conv_48to64_fp_8x1w(tl1c1, l1[1]);
    conv_48to64_fp_8x1w(tl2c0, l2[0]);
    conv_48to64_fp_8x1w(tl2c1, l2[1]);

    for (int i = 0; i < SWORDS; i++)
    {
        _mm512_storeu_si512((void *)ux0[i], tx0[i]);
        _mm512_storeu_si512((void *)ux1[i], tx1[i]);
        _mm512_storeu_si512((void *)uy0[i], ty0[i]);
        _mm512_storeu_si512((void *)uy1[i], ty1[i]);
        _mm512_storeu_si512((void *)uz0[i], tz0[i]);
        _mm512_storeu_si512((void *)uz1[i], tz1[i]);
        _mm512_storeu_si512((void *)ul0c0[i], tl0c0[i]);
        _mm512_storeu_si512((void *)ul0c1[i], tl0c1[i]);
        _mm512_storeu_si512((void *)ul1c0[i], tl1c0[i]);
        _mm512_storeu_si512((void *)ul1c1[i], tl1c1[i]);
        _mm512_storeu_si512((void *)ul2c0[i], tl2c0[i]);
        _mm512_storeu_si512((void *)ul2c1[i], tl2c1[i]);
    }

    for (lane = 0; lane < 8; lane++)
    {
        for (int i = 0; i < SWORDS; i++)
        {
            T[lane].X[0][i] = ux0[i][lane];
            T[lane].X[1][i] = ux1[i][lane];
            T[lane].Y[0][i] = uy0[i][lane];
            T[lane].Y[1][i] = uy1[i][lane];
            T[lane].Z[0][i] = uz0[i][lane];
            T[lane].Z[1][i] = uz1[i][lane];
            line[lane][0][0][i] = ul0c0[i][lane];
            line[lane][0][1][i] = ul0c1[i][lane];
            line[lane][1][0][i] = ul1c0[i][lane];
            line[lane][1][1][i] = ul1c1[i][lane];
            line[lane][2][0][i] = ul2c0[i][lane];
            line[lane][2][1][i] = ul2c1[i][lane];
        }
    }
}

void line_add_8x(vec384fp6 line[8], POINTonE23 T[8], const POINTonE23 R[8],
                 const POINTonE23_affine Q[8])
{
    point_e2_jac_8x1w Tv, Rv;
    point_e2_affine_8x1w Qv;
    fp2_8x1x1w l0, l1, l2;
    __m512i tx0[SWORDS], tx1[SWORDS], ty0[SWORDS], ty1[SWORDS], tz0[SWORDS], tz1[SWORDS];
    __m512i rx0[SWORDS], rx1[SWORDS], ry0[SWORDS], ry1[SWORDS], rz0[SWORDS], rz1[SWORDS];
    __m512i qx0[SWORDS], qx1[SWORDS], qy0[SWORDS], qy1[SWORDS];
    __m512i tl0c0[SWORDS], tl0c1[SWORDS], tl1c0[SWORDS], tl1c1[SWORDS], tl2c0[SWORDS], tl2c1[SWORDS];
    uint64_t ux0[SWORDS][8], ux1[SWORDS][8], uy0[SWORDS][8], uy1[SWORDS][8], uz0[SWORDS][8], uz1[SWORDS][8];
    uint64_t ul0c0[SWORDS][8], ul0c1[SWORDS][8], ul1c0[SWORDS][8], ul1c1[SWORDS][8], ul2c0[SWORDS][8], ul2c1[SWORDS][8];

    for (int i = 0; i < SWORDS; i++)
    {
        tx0[i] = VSET(T[7].X[0][i], T[6].X[0][i], T[5].X[0][i], T[4].X[0][i],
                      T[3].X[0][i], T[2].X[0][i], T[1].X[0][i], T[0].X[0][i]);
        tx1[i] = VSET(T[7].X[1][i], T[6].X[1][i], T[5].X[1][i], T[4].X[1][i],
                      T[3].X[1][i], T[2].X[1][i], T[1].X[1][i], T[0].X[1][i]);
        ty0[i] = VSET(T[7].Y[0][i], T[6].Y[0][i], T[5].Y[0][i], T[4].Y[0][i],
                      T[3].Y[0][i], T[2].Y[0][i], T[1].Y[0][i], T[0].Y[0][i]);
        ty1[i] = VSET(T[7].Y[1][i], T[6].Y[1][i], T[5].Y[1][i], T[4].Y[1][i],
                      T[3].Y[1][i], T[2].Y[1][i], T[1].Y[1][i], T[0].Y[1][i]);
        tz0[i] = VSET(T[7].Z[0][i], T[6].Z[0][i], T[5].Z[0][i], T[4].Z[0][i],
                      T[3].Z[0][i], T[2].Z[0][i], T[1].Z[0][i], T[0].Z[0][i]);
        tz1[i] = VSET(T[7].Z[1][i], T[6].Z[1][i], T[5].Z[1][i], T[4].Z[1][i],
                      T[3].Z[1][i], T[2].Z[1][i], T[1].Z[1][i], T[0].Z[1][i]);

        rx0[i] = VSET(R[7].X[0][i], R[6].X[0][i], R[5].X[0][i], R[4].X[0][i],
                      R[3].X[0][i], R[2].X[0][i], R[1].X[0][i], R[0].X[0][i]);
        rx1[i] = VSET(R[7].X[1][i], R[6].X[1][i], R[5].X[1][i], R[4].X[1][i],
                      R[3].X[1][i], R[2].X[1][i], R[1].X[1][i], R[0].X[1][i]);
        ry0[i] = VSET(R[7].Y[0][i], R[6].Y[0][i], R[5].Y[0][i], R[4].Y[0][i],
                      R[3].Y[0][i], R[2].Y[0][i], R[1].Y[0][i], R[0].Y[0][i]);
        ry1[i] = VSET(R[7].Y[1][i], R[6].Y[1][i], R[5].Y[1][i], R[4].Y[1][i],
                      R[3].Y[1][i], R[2].Y[1][i], R[1].Y[1][i], R[0].Y[1][i]);
        rz0[i] = VSET(R[7].Z[0][i], R[6].Z[0][i], R[5].Z[0][i], R[4].Z[0][i],
                      R[3].Z[0][i], R[2].Z[0][i], R[1].Z[0][i], R[0].Z[0][i]);
        rz1[i] = VSET(R[7].Z[1][i], R[6].Z[1][i], R[5].Z[1][i], R[4].Z[1][i],
                      R[3].Z[1][i], R[2].Z[1][i], R[1].Z[1][i], R[0].Z[1][i]);

        qx0[i] = VSET(Q[7].X[0][i], Q[6].X[0][i], Q[5].X[0][i], Q[4].X[0][i],
                      Q[3].X[0][i], Q[2].X[0][i], Q[1].X[0][i], Q[0].X[0][i]);
        qx1[i] = VSET(Q[7].X[1][i], Q[6].X[1][i], Q[5].X[1][i], Q[4].X[1][i],
                      Q[3].X[1][i], Q[2].X[1][i], Q[1].X[1][i], Q[0].X[1][i]);
        qy0[i] = VSET(Q[7].Y[0][i], Q[6].Y[0][i], Q[5].Y[0][i], Q[4].Y[0][i],
                      Q[3].Y[0][i], Q[2].Y[0][i], Q[1].Y[0][i], Q[0].Y[0][i]);
        qy1[i] = VSET(Q[7].Y[1][i], Q[6].Y[1][i], Q[5].Y[1][i], Q[4].Y[1][i],
                      Q[3].Y[1][i], Q[2].Y[1][i], Q[1].Y[1][i], Q[0].Y[1][i]);
    }

    conv_64to48_fp_8x1w(Tv.X[0], tx0);
    conv_64to48_fp_8x1w(Tv.X[1], tx1);
    conv_64to48_fp_8x1w(Tv.Y[0], ty0);
    conv_64to48_fp_8x1w(Tv.Y[1], ty1);
    conv_64to48_fp_8x1w(Tv.Z[0], tz0);
    conv_64to48_fp_8x1w(Tv.Z[1], tz1);

    conv_64to48_fp_8x1w(Rv.X[0], rx0);
    conv_64to48_fp_8x1w(Rv.X[1], rx1);
    conv_64to48_fp_8x1w(Rv.Y[0], ry0);
    conv_64to48_fp_8x1w(Rv.Y[1], ry1);
    conv_64to48_fp_8x1w(Rv.Z[0], rz0);
    conv_64to48_fp_8x1w(Rv.Z[1], rz1);

    conv_64to48_fp_8x1w(Qv.X[0], qx0);
    conv_64to48_fp_8x1w(Qv.X[1], qx1);
    conv_64to48_fp_8x1w(Qv.Y[0], qy0);
    conv_64to48_fp_8x1w(Qv.Y[1], qy1);

    line_add_8x1(&l0, &l1, &l2, &Tv, &Rv, &Qv);

    conv_48to64_fp_8x1w(tx0, Tv.X[0]);
    conv_48to64_fp_8x1w(tx1, Tv.X[1]);
    conv_48to64_fp_8x1w(ty0, Tv.Y[0]);
    conv_48to64_fp_8x1w(ty1, Tv.Y[1]);
    conv_48to64_fp_8x1w(tz0, Tv.Z[0]);
    conv_48to64_fp_8x1w(tz1, Tv.Z[1]);

    conv_48to64_fp_8x1w(tl0c0, l0[0]);
    conv_48to64_fp_8x1w(tl0c1, l0[1]);
    conv_48to64_fp_8x1w(tl1c0, l1[0]);
    conv_48to64_fp_8x1w(tl1c1, l1[1]);
    conv_48to64_fp_8x1w(tl2c0, l2[0]);
    conv_48to64_fp_8x1w(tl2c1, l2[1]);

    for (int i = 0; i < SWORDS; i++)
    {
        _mm512_storeu_si512((void *)ux0[i], tx0[i]);
        _mm512_storeu_si512((void *)ux1[i], tx1[i]);
        _mm512_storeu_si512((void *)uy0[i], ty0[i]);
        _mm512_storeu_si512((void *)uy1[i], ty1[i]);
        _mm512_storeu_si512((void *)uz0[i], tz0[i]);
        _mm512_storeu_si512((void *)uz1[i], tz1[i]);
        _mm512_storeu_si512((void *)ul0c0[i], tl0c0[i]);
        _mm512_storeu_si512((void *)ul0c1[i], tl0c1[i]);
        _mm512_storeu_si512((void *)ul1c0[i], tl1c0[i]);
        _mm512_storeu_si512((void *)ul1c1[i], tl1c1[i]);
        _mm512_storeu_si512((void *)ul2c0[i], tl2c0[i]);
        _mm512_storeu_si512((void *)ul2c1[i], tl2c1[i]);
    }

    for (int lane = 0; lane < 8; lane++)
    {
        for (int i = 0; i < SWORDS; i++)
        {
            T[lane].X[0][i] = ux0[i][lane];
            T[lane].X[1][i] = ux1[i][lane];
            T[lane].Y[0][i] = uy0[i][lane];
            T[lane].Y[1][i] = uy1[i][lane];
            T[lane].Z[0][i] = uz0[i][lane];
            T[lane].Z[1][i] = uz1[i][lane];
            line[lane][0][0][i] = ul0c0[i][lane];
            line[lane][0][1][i] = ul0c1[i][lane];
            line[lane][1][0][i] = ul1c0[i][lane];
            line[lane][1][1][i] = ul1c1[i][lane];
            line[lane][2][0][i] = ul2c0[i][lane];
            line[lane][2][1][i] = ul2c1[i][lane];
        }
    }
}

void fp6_sqr_8x1(blst_fp6 *ret, const blst_fp6 *a)
{
    fp6_8x1w av, rv;
    int i;

    for (i = 0; i < 3; i++)
        fp2_zero_8x1(&av.c[i]);
    load_fp6_lane(&av, a, 0);
    fp6_sqr_mont_8x1(&rv, &av);
    store_fp6_lane(ret, &rv, 0);
}

static void load_fp_lane_from_vec384(fp_8x1w out, const vec384 in, int lane)
{
    uint64_t active[NWORDS];

    conv_u64_mont48_to_active_mpi(active, in);
    set_channel_8x1w(out, active, lane);
}

static void load_fp2_lane_from_vec384x(fp2_8x1x1w *out, const vec384x in, int lane)
{
    load_fp_lane_from_vec384((*out)[0], in[0], lane);
    load_fp_lane_from_vec384((*out)[1], in[1], lane);
}

static void load_q_p_pair8_local(point_e2_affine_8x1w *Q,
                                 point_e1_affine_8x1w *Px2,
                                 const POINTonE23_affine Qv[8],
                                 const POINTonE13_affine Pv[8])
{
    uint64_t qx0[8][NWORDS], qx1[8][NWORDS], qy0[8][NWORDS], qy1[8][NWORDS];
    uint64_t px[8][NWORDS], py[8][NWORDS];
    int lane, i;

    fp2_zero_8x1(&Q->X);
    fp2_zero_8x1(&Q->Y);
    fp_zero_8x1w(Px2->X);
    fp_zero_8x1w(Px2->Y);

    for (lane = 0; lane < 8; lane++)
    {
        conv_u64_mont48_to_active_mpi(qx0[lane], Qv[lane].X[0]);
        conv_u64_mont48_to_active_mpi(qx1[lane], Qv[lane].X[1]);
        conv_u64_mont48_to_active_mpi(qy0[lane], Qv[lane].Y[0]);
        conv_u64_mont48_to_active_mpi(qy1[lane], Qv[lane].Y[1]);
        conv_u64_mont48_to_active_mpi(px[lane], Pv[lane].X);
        conv_u64_mont48_to_active_mpi(py[lane], Pv[lane].Y);
    }

    for (i = 0; i < NWORDS; i++)
    {
        Q->X[0][i] = VSET(qx0[7][i], qx0[6][i], qx0[5][i], qx0[4][i],
                          qx0[3][i], qx0[2][i], qx0[1][i], qx0[0][i]);
        Q->X[1][i] = VSET(qx1[7][i], qx1[6][i], qx1[5][i], qx1[4][i],
                          qx1[3][i], qx1[2][i], qx1[1][i], qx1[0][i]);
        Q->Y[0][i] = VSET(qy0[7][i], qy0[6][i], qy0[5][i], qy0[4][i],
                          qy0[3][i], qy0[2][i], qy0[1][i], qy0[0][i]);
        Q->Y[1][i] = VSET(qy1[7][i], qy1[6][i], qy1[5][i], qy1[4][i],
                          qy1[3][i], qy1[2][i], qy1[1][i], qy1[0][i]);
        Px2->X[i] = VSET(px[7][i], px[6][i], px[5][i], px[4][i],
                         px[3][i], px[2][i], px[1][i], px[0][i]);
        Px2->Y[i] = VSET(py[7][i], py[6][i], py[5][i], py[4][i],
                         py[3][i], py[2][i], py[1][i], py[0][i]);
    }
}

static void limbs_from_be_bytes_local(limb_t *ret, size_t ret_bytes,
                                      const unsigned char *in, size_t n)
{
    limb_t limb = 0;

    memset(ret, 0, ret_bytes);
    while (n--)
    {
        limb <<= 8;
        limb |= *in++;
        ret[n / sizeof(limb_t)] = limb;
    }
}

static void sha256_init_Zpad_local(SHA256_CTX *ctx)
{
    ctx->h[0] = 0xda5698beU;
    ctx->h[1] = 0x17b9b469U;
    ctx->h[2] = 0x62335799U;
    ctx->h[3] = 0x779fbecaU;
    ctx->h[4] = 0x8ce5d491U;
    ctx->h[5] = 0xc0d26243U;
    ctx->h[6] = 0xbafef9eaU;
    ctx->h[7] = 0x1837a9d8U;
    ctx->N = 64;
    memset(ctx->buf, 0, sizeof(ctx->buf));
    ctx->off = 0;
}

static const uint32_t sha256_k_local[64] = {
    0x428a2f98U, 0x71374491U, 0xb5c0fbcfU, 0xe9b5dba5U,
    0x3956c25bU, 0x59f111f1U, 0x923f82a4U, 0xab1c5ed5U,
    0xd807aa98U, 0x12835b01U, 0x243185beU, 0x550c7dc3U,
    0x72be5d74U, 0x80deb1feU, 0x9bdc06a7U, 0xc19bf174U,
    0xe49b69c1U, 0xefbe4786U, 0x0fc19dc6U, 0x240ca1ccU,
    0x2de92c6fU, 0x4a7484aaU, 0x5cb0a9dcU, 0x76f988daU,
    0x983e5152U, 0xa831c66dU, 0xb00327c8U, 0xbf597fc7U,
    0xc6e00bf3U, 0xd5a79147U, 0x06ca6351U, 0x14292967U,
    0x27b70a85U, 0x2e1b2138U, 0x4d2c6dfcU, 0x53380d13U,
    0x650a7354U, 0x766a0abbU, 0x81c2c92eU, 0x92722c85U,
    0xa2bfe8a1U, 0xa81a664bU, 0xc24b8b70U, 0xc76c51a3U,
    0xd192e819U, 0xd6990624U, 0xf40e3585U, 0x106aa070U,
    0x19a4c116U, 0x1e376c08U, 0x2748774cU, 0x34b0bcb5U,
    0x391c0cb3U, 0x4ed8aa4aU, 0x5b9cca4fU, 0x682e6ff3U,
    0x748f82eeU, 0x78a5636fU, 0x84c87814U, 0x8cc70208U,
    0x90befffaU, 0xa4506cebU, 0xbef9a3f7U, 0xc67178f2U};

static uint32_t load_be32_local(const unsigned char *p)
{
    return ((uint32_t)p[0] << 24) |
           ((uint32_t)p[1] << 16) |
           ((uint32_t)p[2] << 8) |
           (uint32_t)p[3];
}

static __m512i load_be32x8_local(const unsigned char *const p[8], size_t off)
{
    return _mm512_set_epi64(
        (long long)load_be32_local(p[7] + off),
        (long long)load_be32_local(p[6] + off),
        (long long)load_be32_local(p[5] + off),
        (long long)load_be32_local(p[4] + off),
        (long long)load_be32_local(p[3] + off),
        (long long)load_be32_local(p[2] + off),
        (long long)load_be32_local(p[1] + off),
        (long long)load_be32_local(p[0] + off));
}

static __m512i rotr32x8_local(__m512i x, int n, __m512i m32)
{
    __m512i r = _mm512_or_si512(_mm512_srli_epi64(x, n),
                                _mm512_slli_epi64(x, 32 - n));
    return _mm512_and_si512(r, m32);
}

static __m512i shr32x8_local(__m512i x, int n, __m512i m32)
{
    return _mm512_and_si512(_mm512_srli_epi64(x, n), m32);
}

static __m512i sigma0_32x8_local(__m512i x, __m512i m32)
{
    return _mm512_and_si512(
        _mm512_xor_si512(_mm512_xor_si512(rotr32x8_local(x, 7, m32),
                                          rotr32x8_local(x, 18, m32)),
                         shr32x8_local(x, 3, m32)),
        m32);
}

static __m512i sigma1_32x8_local(__m512i x, __m512i m32)
{
    return _mm512_and_si512(
        _mm512_xor_si512(_mm512_xor_si512(rotr32x8_local(x, 17, m32),
                                          rotr32x8_local(x, 19, m32)),
                         shr32x8_local(x, 10, m32)),
        m32);
}

static __m512i Sigma0_32x8_local(__m512i x, __m512i m32)
{
    return _mm512_and_si512(
        _mm512_xor_si512(_mm512_xor_si512(rotr32x8_local(x, 2, m32),
                                          rotr32x8_local(x, 13, m32)),
                         rotr32x8_local(x, 22, m32)),
        m32);
}

static __m512i Sigma1_32x8_local(__m512i x, __m512i m32)
{
    return _mm512_and_si512(
        _mm512_xor_si512(_mm512_xor_si512(rotr32x8_local(x, 6, m32),
                                          rotr32x8_local(x, 11, m32)),
                         rotr32x8_local(x, 25, m32)),
        m32);
}

static void sha256_init_h_vec8_local(__m512i h[8])
{
    h[0] = _mm512_set1_epi64(0x6a09e667U);
    h[1] = _mm512_set1_epi64(0xbb67ae85U);
    h[2] = _mm512_set1_epi64(0x3c6ef372U);
    h[3] = _mm512_set1_epi64(0xa54ff53aU);
    h[4] = _mm512_set1_epi64(0x510e527fU);
    h[5] = _mm512_set1_epi64(0x9b05688cU);
    h[6] = _mm512_set1_epi64(0x1f83d9abU);
    h[7] = _mm512_set1_epi64(0x5be0cd19U);
}

static void sha256_emit_vec8_local(unsigned char *const out[8], const __m512i h[8])
{
    uint64_t lanes[8];
    int w, lane;

    for (w = 0; w < 8; w++)
    {
        _mm512_storeu_si512((void *)lanes, h[w]);
        for (lane = 0; lane < 8; lane++)
        {
            unsigned int hv = (unsigned int)lanes[lane];
            out[lane][4 * w + 0] = (unsigned char)(hv >> 24);
            out[lane][4 * w + 1] = (unsigned char)(hv >> 16);
            out[lane][4 * w + 2] = (unsigned char)(hv >> 8);
            out[lane][4 * w + 3] = (unsigned char)(hv);
        }
    }
}

static void sha256_block_data_order_vec8_local(__m512i state[8],
                                               const unsigned char *const inp[8],
                                               size_t blocks)
{
    const __m512i m32 = _mm512_set1_epi64(0xFFFFFFFFULL);
    size_t blk;

    for (blk = 0; blk < blocks; blk++)
    {
        __m512i W[64];
        __m512i a, b, c, d, e, f, g, hh;
        __m512i aa, bb, cc, dd, ee, ff, gg, hh0;
        const unsigned char *p[8];
        int t, lane;

        for (lane = 0; lane < 8; lane++)
            p[lane] = inp[lane] + blk * 64;

        a = _mm512_and_si512(state[0], m32);
        b = _mm512_and_si512(state[1], m32);
        c = _mm512_and_si512(state[2], m32);
        d = _mm512_and_si512(state[3], m32);
        e = _mm512_and_si512(state[4], m32);
        f = _mm512_and_si512(state[5], m32);
        g = _mm512_and_si512(state[6], m32);
        hh = _mm512_and_si512(state[7], m32);

        aa = a;
        bb = b;
        cc = c;
        dd = d;
        ee = e;
        ff = f;
        gg = g;
        hh0 = hh;

        for (t = 0; t < 16; t++)
            W[t] = load_be32x8_local(p, (size_t)t * 4);

        for (t = 16; t < 64; t++)
        {
            __m512i s0 = sigma0_32x8_local(W[t - 15], m32);
            __m512i s1 = sigma1_32x8_local(W[t - 2], m32);
            __m512i wt = _mm512_add_epi64(W[t - 16], s0);
            wt = _mm512_add_epi64(wt, W[t - 7]);
            wt = _mm512_add_epi64(wt, s1);
            W[t] = _mm512_and_si512(wt, m32);
        }

        for (t = 0; t < 64; t++)
        {
            __m512i S1 = Sigma1_32x8_local(e, m32);
            __m512i ch = _mm512_xor_si512(_mm512_and_si512(e, f),
                                          _mm512_and_si512(_mm512_xor_si512(e, m32), g));
            __m512i kt = _mm512_set1_epi64((long long)sha256_k_local[t]);
            __m512i T1 = _mm512_add_epi64(hh, S1);
            T1 = _mm512_add_epi64(T1, ch);
            T1 = _mm512_add_epi64(T1, kt);
            T1 = _mm512_add_epi64(T1, W[t]);
            T1 = _mm512_and_si512(T1, m32);

            __m512i S0 = Sigma0_32x8_local(a, m32);
            __m512i maj = _mm512_xor_si512(
                _mm512_xor_si512(_mm512_and_si512(a, b), _mm512_and_si512(a, c)),
                _mm512_and_si512(b, c));
            __m512i T2 = _mm512_add_epi64(S0, maj);
            T2 = _mm512_and_si512(T2, m32);

            hh = g;
            g = f;
            f = e;
            e = _mm512_and_si512(_mm512_add_epi64(d, T1), m32);
            d = c;
            c = b;
            b = a;
            a = _mm512_and_si512(_mm512_add_epi64(T1, T2), m32);
        }

        state[0] = _mm512_and_si512(_mm512_add_epi64(a, aa), m32);
        state[1] = _mm512_and_si512(_mm512_add_epi64(b, bb), m32);
        state[2] = _mm512_and_si512(_mm512_add_epi64(c, cc), m32);
        state[3] = _mm512_and_si512(_mm512_add_epi64(d, dd), m32);
        state[4] = _mm512_and_si512(_mm512_add_epi64(e, ee), m32);
        state[5] = _mm512_and_si512(_mm512_add_epi64(f, ff), m32);
        state[6] = _mm512_and_si512(_mm512_add_epi64(g, gg), m32);
        state[7] = _mm512_and_si512(_mm512_add_epi64(hh, hh0), m32);
    }
}

/*
 * 8-way SHA256 compression for full 64-byte blocks.
 * Lane layout follows _mm512_set_epi64(e7..e0): lane0 uses e0.
 * Design references:
 * - intel/intel-ipsec-mb (multi-buffer SHA)
 * - aws-samples/sha2-with-c-intrinsic (AVX512 schedule/round organization)
 */
static void sha256_block_data_order_8x_local(unsigned int h[8][8],
                                             const unsigned char *const inp[8],
                                             size_t blocks)
{
    const __m512i m32 = _mm512_set1_epi64(0xFFFFFFFFULL);
    size_t blk;

    for (blk = 0; blk < blocks; blk++)
    {
        __m512i W[64];
        __m512i a, b, c, d, e, f, g, hh;
        __m512i aa, bb, cc, dd, ee, ff, gg, hh0;
        const unsigned char *p[8];
        uint64_t t64[8];
        int t, lane;

        for (lane = 0; lane < 8; lane++)
            p[lane] = inp[lane] + blk * 64;

        a = _mm512_set_epi64((long long)h[7][0], (long long)h[6][0], (long long)h[5][0], (long long)h[4][0],
                             (long long)h[3][0], (long long)h[2][0], (long long)h[1][0], (long long)h[0][0]);
        b = _mm512_set_epi64((long long)h[7][1], (long long)h[6][1], (long long)h[5][1], (long long)h[4][1],
                             (long long)h[3][1], (long long)h[2][1], (long long)h[1][1], (long long)h[0][1]);
        c = _mm512_set_epi64((long long)h[7][2], (long long)h[6][2], (long long)h[5][2], (long long)h[4][2],
                             (long long)h[3][2], (long long)h[2][2], (long long)h[1][2], (long long)h[0][2]);
        d = _mm512_set_epi64((long long)h[7][3], (long long)h[6][3], (long long)h[5][3], (long long)h[4][3],
                             (long long)h[3][3], (long long)h[2][3], (long long)h[1][3], (long long)h[0][3]);
        e = _mm512_set_epi64((long long)h[7][4], (long long)h[6][4], (long long)h[5][4], (long long)h[4][4],
                             (long long)h[3][4], (long long)h[2][4], (long long)h[1][4], (long long)h[0][4]);
        f = _mm512_set_epi64((long long)h[7][5], (long long)h[6][5], (long long)h[5][5], (long long)h[4][5],
                             (long long)h[3][5], (long long)h[2][5], (long long)h[1][5], (long long)h[0][5]);
        g = _mm512_set_epi64((long long)h[7][6], (long long)h[6][6], (long long)h[5][6], (long long)h[4][6],
                             (long long)h[3][6], (long long)h[2][6], (long long)h[1][6], (long long)h[0][6]);
        hh = _mm512_set_epi64((long long)h[7][7], (long long)h[6][7], (long long)h[5][7], (long long)h[4][7],
                              (long long)h[3][7], (long long)h[2][7], (long long)h[1][7], (long long)h[0][7]);

        a = _mm512_and_si512(a, m32);
        b = _mm512_and_si512(b, m32);
        c = _mm512_and_si512(c, m32);
        d = _mm512_and_si512(d, m32);
        e = _mm512_and_si512(e, m32);
        f = _mm512_and_si512(f, m32);
        g = _mm512_and_si512(g, m32);
        hh = _mm512_and_si512(hh, m32);

        aa = a;
        bb = b;
        cc = c;
        dd = d;
        ee = e;
        ff = f;
        gg = g;
        hh0 = hh;

        for (t = 0; t < 16; t++)
            W[t] = load_be32x8_local(p, (size_t)t * 4);

        for (t = 16; t < 64; t++)
        {
            __m512i s0 = sigma0_32x8_local(W[t - 15], m32);
            __m512i s1 = sigma1_32x8_local(W[t - 2], m32);
            __m512i wt = _mm512_add_epi64(W[t - 16], s0);
            wt = _mm512_add_epi64(wt, W[t - 7]);
            wt = _mm512_add_epi64(wt, s1);
            W[t] = _mm512_and_si512(wt, m32);
        }

        for (t = 0; t < 64; t++)
        {
            __m512i S1 = Sigma1_32x8_local(e, m32);
            __m512i ch = _mm512_xor_si512(_mm512_and_si512(e, f),
                                          _mm512_and_si512(_mm512_xor_si512(e, m32), g));
            __m512i kt = _mm512_set1_epi64((long long)sha256_k_local[t]);
            __m512i T1 = _mm512_add_epi64(hh, S1);
            T1 = _mm512_add_epi64(T1, ch);
            T1 = _mm512_add_epi64(T1, kt);
            T1 = _mm512_add_epi64(T1, W[t]);
            T1 = _mm512_and_si512(T1, m32);

            __m512i S0 = Sigma0_32x8_local(a, m32);
            __m512i maj = _mm512_xor_si512(
                _mm512_xor_si512(_mm512_and_si512(a, b), _mm512_and_si512(a, c)),
                _mm512_and_si512(b, c));
            __m512i T2 = _mm512_add_epi64(S0, maj);
            T2 = _mm512_and_si512(T2, m32);

            hh = g;
            g = f;
            f = e;
            e = _mm512_and_si512(_mm512_add_epi64(d, T1), m32);
            d = c;
            c = b;
            b = a;
            a = _mm512_and_si512(_mm512_add_epi64(T1, T2), m32);
        }

        a = _mm512_and_si512(_mm512_add_epi64(a, aa), m32);
        b = _mm512_and_si512(_mm512_add_epi64(b, bb), m32);
        c = _mm512_and_si512(_mm512_add_epi64(c, cc), m32);
        d = _mm512_and_si512(_mm512_add_epi64(d, dd), m32);
        e = _mm512_and_si512(_mm512_add_epi64(e, ee), m32);
        f = _mm512_and_si512(_mm512_add_epi64(f, ff), m32);
        g = _mm512_and_si512(_mm512_add_epi64(g, gg), m32);
        hh = _mm512_and_si512(_mm512_add_epi64(hh, hh0), m32);

        _mm512_storeu_si512((__m512i *)t64, a);
        for (lane = 0; lane < 8; lane++)
            h[lane][0] = (unsigned int)t64[lane];
        _mm512_storeu_si512((__m512i *)t64, b);
        for (lane = 0; lane < 8; lane++)
            h[lane][1] = (unsigned int)t64[lane];
        _mm512_storeu_si512((__m512i *)t64, c);
        for (lane = 0; lane < 8; lane++)
            h[lane][2] = (unsigned int)t64[lane];
        _mm512_storeu_si512((__m512i *)t64, d);
        for (lane = 0; lane < 8; lane++)
            h[lane][3] = (unsigned int)t64[lane];
        _mm512_storeu_si512((__m512i *)t64, e);
        for (lane = 0; lane < 8; lane++)
            h[lane][4] = (unsigned int)t64[lane];
        _mm512_storeu_si512((__m512i *)t64, f);
        for (lane = 0; lane < 8; lane++)
            h[lane][5] = (unsigned int)t64[lane];
        _mm512_storeu_si512((__m512i *)t64, g);
        for (lane = 0; lane < 8; lane++)
            h[lane][6] = (unsigned int)t64[lane];
        _mm512_storeu_si512((__m512i *)t64, hh);
        for (lane = 0; lane < 8; lane++)
            h[lane][7] = (unsigned int)t64[lane];
    }
}

static void expand_message_xmd_8x_local(size_t len_in_bytes, unsigned char out[8][len_in_bytes],
                                        const unsigned char *const aug[8], const size_t aug_len[8],
                                        const unsigned char *const msg[8], const size_t msg_len[8],
                                        const unsigned char *DST, size_t DST_len)
{
    static const unsigned char empty[1] = {0};
    static const unsigned char oversize_dst_prefix[] = "H2C-OVERSIZE-DST-";
    unsigned char dst_digest[32];
    const unsigned char *dstp = DST;
    size_t dstp_len = (DST != NULL) ? DST_len : 0;
    unsigned char b0[8][32];
    unsigned char bi[8][33 + 256 + 31];
    unsigned char bi_tmpl[33 + 256 + 31];
    __m512i h8v[8];
    const unsigned char *inp8[8];
    unsigned char *outp8[8];
    size_t b_i_blocks, b_i_bits, ell;
    size_t lane, i, j;
    SHA256_CTX ctx;

    if (len_in_bytes > 255 * 32)
        return;

    if (dstp_len > 255)
    {
        sha256_init(&ctx);
        sha256_update(&ctx, oversize_dst_prefix, sizeof(oversize_dst_prefix) - 1);
        if (dstp != NULL && dstp_len != 0)
            sha256_update(&ctx, dstp, dstp_len);
        sha256_final(dst_digest, &ctx);
        dstp = dst_digest;
        dstp_len = sizeof(dst_digest);
    }

    b_i_blocks = ((33 + dstp_len + 1 + 9) + 63) & (size_t)-64;
    memset(bi_tmpl, 0, b_i_blocks);
    if (dstp_len != 0)
        memcpy(bi_tmpl + 33, dstp, dstp_len);
    bi_tmpl[33 + dstp_len] = (unsigned char)dstp_len;
    bi_tmpl[33 + dstp_len + 1] = 0x80;
    b_i_bits = (33 + dstp_len + 1) * 8;
    bi_tmpl[b_i_blocks - 2] = (unsigned char)(b_i_bits >> 8);
    bi_tmpl[b_i_blocks - 1] = (unsigned char)(b_i_bits);

    for (lane = 0; lane < 8; lane++)
    {
        const unsigned char *a = (aug != NULL && aug[lane] != NULL) ? aug[lane] : empty;
        size_t al = (aug_len != NULL) ? aug_len[lane] : 0;
        const unsigned char *m = (msg != NULL && msg[lane] != NULL) ? msg[lane] : empty;
        size_t ml = (msg_len != NULL) ? msg_len[lane] : 0;
        if (a == empty)
            al = 0;
        if (m == empty)
            ml = 0;

        memcpy(bi[lane], bi_tmpl, b_i_blocks);
        bi[lane][30] = (unsigned char)(len_in_bytes >> 8);
        bi[lane][31] = (unsigned char)(len_in_bytes);
        bi[lane][32] = 0;

        sha256_init_Zpad_local(&ctx);
        sha256_update(&ctx, a, al);
        sha256_update(&ctx, m, ml);
        sha256_update(&ctx, bi[lane] + 30, 3 + dstp_len + 1);
        sha256_final(b0[lane], &ctx);
    }

    ell = (len_in_bytes + 31) / 32;
    for (lane = 0; lane < 8; lane++)
    {
        memcpy(bi[lane], b0[lane], 32);
        bi[lane][32] = 1;
        inp8[lane] = bi[lane];
        outp8[lane] = out[lane];
    }
    sha256_init_h_vec8_local(h8v);
    sha256_block_data_order_vec8_local(h8v, inp8, b_i_blocks / 64);
    sha256_emit_vec8_local(outp8, h8v);

    for (i = 1; i < ell; i++)
    {
        for (lane = 0; lane < 8; lane++)
        {
            for (j = 0; j < 32; j++)
                bi[lane][j] = (unsigned char)(b0[lane][j] ^ out[lane][(i - 1) * 32 + j]);
            bi[lane][32] = (unsigned char)(i + 1);
            inp8[lane] = bi[lane];
            outp8[lane] = out[lane] + i * 32;
        }
        sha256_init_h_vec8_local(h8v);
        sha256_block_data_order_vec8_local(h8v, inp8, b_i_blocks / 64);
        sha256_emit_vec8_local(outp8, h8v);
    }
}

void bench_expand_message_xmd_8x(size_t len_in_bytes, unsigned char out[8][len_in_bytes],
                                 const unsigned char *const aug[8], const size_t aug_len[8],
                                 const unsigned char *const msg[8], const size_t msg_len[8],
                                 const unsigned char *DST, size_t DST_len)
{
    expand_message_xmd_8x_local(len_in_bytes, out, aug, aug_len, msg, msg_len, DST, DST_len);
}

static inline void carryp_fp_8x1w_local(fp_8x1w a)
{
    const __m512i bmask = VSET1(BMASK);

    a[1] = VADD(a[1], VSRA(a[0], BRADIX));
    a[0] = VAND(a[0], bmask);
    a[2] = VADD(a[2], VSRA(a[1], BRADIX));
    a[1] = VAND(a[1], bmask);
    a[3] = VADD(a[3], VSRA(a[2], BRADIX));
    a[2] = VAND(a[2], bmask);
    a[4] = VADD(a[4], VSRA(a[3], BRADIX));
    a[3] = VAND(a[3], bmask);
    a[5] = VADD(a[5], VSRA(a[4], BRADIX));
    a[4] = VAND(a[4], bmask);
    a[6] = VADD(a[6], VSRA(a[5], BRADIX));
    a[5] = VAND(a[5], bmask);
    a[7] = VADD(a[7], VSRA(a[6], BRADIX));
    a[6] = VAND(a[6], bmask);
    a[7] = VAND(a[7], bmask);
}

static inline void pack_elemx2_from_bytes_8x(fpx2_8x1w elemx2,
                                             const unsigned char *pseudo_random[8],
                                             int e, int L)
{
    vec768 elem64;
    uint64_t elem48_lane[8][2 * NWORDS];
    int lane, i;

    for (lane = 0; lane < 8; lane++)
    {
        limbs_from_be_bytes_local((limb_t *)elem64, sizeof(elem64),
                                  pseudo_random[lane] + e * L, L);
        conv_64to48_mpi(elem48_lane[lane], (uint64_t *)elem64, 2 * NWORDS, 2 * SWORDS);
    }

    for (i = 0; i < 2 * NWORDS; i++)
        elemx2[i] = VSET(elem48_lane[7][i], elem48_lane[6][i], elem48_lane[5][i], elem48_lane[4][i],
                         elem48_lane[3][i], elem48_lane[2][i], elem48_lane[1][i], elem48_lane[0][i]);
}

static inline void store_fp_8x1w_to_vec384_8x(vec384 out[8], const fp_8x1w in)
{
    __m512i out64v[6];
    uint64_t out64[6][8];
    int lane, i;
    fp_8x1w norm;

    for (i = 0; i < NWORDS; i++)
        norm[i] = in[i];
    carryp_fp_8x1w_local(norm);
    conv_48to64_fp_8x1w(out64v, norm);
    for (i = 0; i < 6; i++)
        _mm512_storeu_si512((void *)out64[i], out64v[i]);

    for (lane = 0; lane < 8; lane++)
        for (i = 0; i < 6; i++)
            out[lane][i] = out64[i][lane];
}

static inline void hash_to_field_red_8x(fp_8x1w red,
                                        const unsigned char *pseudo_random[8],
                                        int e, int L,
                                        const fp_8x1w mont_rrrr48)
{
    fpx2_8x1w elemx2;

    pack_elemx2_from_bytes_8x(elemx2, pseudo_random, e, L);
    redc_fpx2_8x1w(red, elemx2);
    mul_fp_8x1w(red, red, mont_rrrr48);
}

static void fp2_set_one_alllanes_8x1(fp2_8x1x1w *r)
{
    static const uint64_t one48[NWORDS] = {ONE_MONT_P_R48};
    int i;

    for (i = 0; i < NWORDS; i++)
    {
        (*r)[0][i] = _mm512_set1_epi64((long long)one48[i]);
        (*r)[1][i] = _mm512_setzero_si512();
    }
}

static void fp_broadcast_lane_8x1(fp_8x1w out, const fp_8x1w in, int lane)
{
    __m512i idx;
    int i;

    idx = _mm512_set1_epi64((long long)lane);
    for (i = 0; i < NWORDS; i++)
        out[i] = _mm512_permutexvar_epi64(idx, in[i]);
}

static void fp2_broadcast_lane_8x1(fp2_8x1x1w *out, const fp2_8x1x1w *in, int lane)
{
    fp_broadcast_lane_8x1((*out)[0], (*in)[0], lane);
    fp_broadcast_lane_8x1((*out)[1], (*in)[1], lane);
}

static void fp6_broadcast_lane_8x1(fp6_8x1w *out, const fp6_8x1w *in, int lane)
{
    int i;
    for (i = 0; i < 3; i++)
        fp2_broadcast_lane_8x1(&out->c[i], &in->c[i], lane);
}

static void fp12_broadcast_lane_8x1(fp12_8x1w *out, const fp12_8x1w *in, int lane)
{
    fp6_broadcast_lane_8x1(&out->c0, &in->c0, lane);
    fp6_broadcast_lane_8x1(&out->c1, &in->c1, lane);
}

static void fp_permute_lanes_8x1(fp_8x1w out, const fp_8x1w in, __m512i idx)
{
    int i;

    for (i = 0; i < NWORDS; i++)
        out[i] = _mm512_permutexvar_epi64(idx, in[i]);
}

static void fp2_permute_lanes_8x1(fp2_8x1x1w *out, const fp2_8x1x1w *in, __m512i idx)
{
    fp_permute_lanes_8x1((*out)[0], (*in)[0], idx);
    fp_permute_lanes_8x1((*out)[1], (*in)[1], idx);
}

static void fp6_permute_lanes_8x1(fp6_8x1w *out, const fp6_8x1w *in, __m512i idx)
{
    int i;

    for (i = 0; i < 3; i++)
        fp2_permute_lanes_8x1(&out->c[i], &in->c[i], idx);
}

static void fp12_permute_lanes_8x1(fp12_8x1w *out, const fp12_8x1w *in, __m512i idx)
{
    fp6_permute_lanes_8x1(&out->c0, &in->c0, idx);
    fp6_permute_lanes_8x1(&out->c1, &in->c1, idx);
}

static void fp12_mul_lanes_from_terms_8x1(fp12_8x1w *out, const fp12_8x1w *terms,
                                          int lane_a, int lane_b)
{
    fp12_8x1w a, b;

    fp12_broadcast_lane_8x1(&a, terms, lane_a);
    fp12_broadcast_lane_8x1(&b, terms, lane_b);
    fp12_mul_mont_8x1(out, &a, &b);
}

static void fp12_reduce_lanes_prod_8x1(fp12_8x1w *out, const fp12_8x1w *in,
                                       size_t lanes)
{
    fp12_8x1w p, q, t;
    __m512i idx;
    vec384fp12 lanes_prod[8], acc;
    blst_fp12 tmp;
    size_t i;

    if (lanes == 8)
    {
        idx = _mm512_set_epi64(6, 7, 4, 5, 2, 3, 0, 1);
        fp12_permute_lanes_8x1(&p, in, idx);
        fp12_mul_mont_8x1(&p, in, &p);

        idx = _mm512_set_epi64(5, 4, 7, 6, 1, 0, 3, 2);
        fp12_permute_lanes_8x1(&q, &p, idx);
        fp12_mul_mont_8x1(&q, &p, &q);

        idx = _mm512_set_epi64(3, 2, 1, 0, 7, 6, 5, 4);
        fp12_permute_lanes_8x1(&t, &q, idx);
        fp12_mul_mont_8x1(out, &q, &t);
        return;
    }

    fp12_zero_8x1(out);
    if (lanes == 0)
    {
        vec_copy(acc, BLS12_381_Rx.p12, sizeof(vec384fp12));
    }
    else
    {
        store_fp12_lane((blst_fp12 *)lanes_prod[0], in, 0);
        vec_copy(acc, lanes_prod[0], sizeof(vec384fp12));
        for (i = 1; i < lanes; i++)
        {
            store_fp12_lane((blst_fp12 *)lanes_prod[i], in, (int)i);
            mul_fp12_vector(acc, acc, lanes_prod[i]);
        }
    }

    memcpy(&tmp, acc, sizeof(tmp));
    load_fp12_lane(out, &tmp, 0);
}

static void line_by_px2_8x1(fp2_8x1x1w *l1, fp2_8x1x1w *l2,
                            const point_e1_affine_8x1w *Px2);
static void line_dbl_8x1(fp2_8x1x1w *l0, fp2_8x1x1w *l1, fp2_8x1x1w *l2,
                         point_e2_jac_8x1w *T, const point_e2_jac_8x1w *Q);
static void line_add_8x1(fp2_8x1x1w *l0, fp2_8x1x1w *l1, fp2_8x1x1w *l2,
                         point_e2_jac_8x1w *T, const point_e2_jac_8x1w *R,
                         const point_e2_affine_8x1w *Q);

static void fp_insert_lane_8x1w(fp_8x1w out, int dst_lane, const fp_8x1w in, int src_lane)
{
    __m512i idx;
    __mmask8 mask;
    int i;

    idx = _mm512_set1_epi64((long long)src_lane);
    mask = (__mmask8)(1u << dst_lane);
    for (i = 0; i < NWORDS; i++)
        out[i] = _mm512_mask_mov_epi64(out[i], mask, _mm512_permutexvar_epi64(idx, in[i]));
}

static void fp2_insert_lane_8x1(fp2_8x1x1w *out, int dst_lane, const fp2_8x1x1w *in, int src_lane)
{
    fp_insert_lane_8x1w((*out)[0], dst_lane, (*in)[0], src_lane);
    fp_insert_lane_8x1w((*out)[1], dst_lane, (*in)[1], src_lane);
}

static void fp6_insert_lane_8x1(fp6_8x1w *out, int dst_lane, const fp6_8x1w *in, int src_lane)
{
    int i;
    for (i = 0; i < 3; i++)
        fp2_insert_lane_8x1(&out->c[i], dst_lane, &in->c[i], src_lane);
}

static void fp12_insert_lane_8x1(fp12_8x1w *out, int dst_lane, const fp12_8x1w *in, int src_lane)
{
    fp6_insert_lane_8x1(&out->c0, dst_lane, &in->c0, src_lane);
    fp6_insert_lane_8x1(&out->c1, dst_lane, &in->c1, src_lane);
}

static void fp12_line_product8_to_lane(fp12_8x1w *out, int lane,
                                       const fp2_8x1x1w *l0,
                                       const fp2_8x1x1w *l1,
                                       const fp2_8x1x1w *l2)
{
    fp12_8x1w terms, p01, p23, p45, p67, p0123, p4567, acc;

    fp12_set_one_alllanes_8x1(&terms);
    fp12_mul_by_line_8x1(&terms, &terms, l0, l1, l2);

    fp12_mul_lanes_from_terms_8x1(&p01, &terms, 0, 1);
    fp12_mul_lanes_from_terms_8x1(&p23, &terms, 2, 3);
    fp12_mul_lanes_from_terms_8x1(&p45, &terms, 4, 5);
    fp12_mul_lanes_from_terms_8x1(&p67, &terms, 6, 7);

    fp12_mul_mont_8x1(&p0123, &p01, &p23);
    fp12_mul_mont_8x1(&p4567, &p45, &p67);
    fp12_mul_mont_8x1(&acc, &p0123, &p4567);
    fp12_insert_lane_8x1(out, lane, &acc, 0);
}

typedef struct
{
    point_e2_jac_8x1w T;
    point_e2_affine_8x1w Q;
    point_e1_affine_8x1w Px2;
    __mmask8 active_mask;
} miller_batch8_state;

static __mmask8 miller_active_mask8_from_count(size_t active)
{
    if (active >= 8)
        return 0xFF;
    return (__mmask8)((1u << active) - 1u);
}

static void miller_blend_line_identity_8x1(fp2_8x1x1w *l0,
                                           fp2_8x1x1w *l1,
                                           fp2_8x1x1w *l2,
                                           __mmask8 active_mask)
{
    static const uint64_t one48[NWORDS] = {ONE_MONT_P_R48};
    __mmask8 inactive = (__mmask8)((~active_mask) & 0xFF);
    int i;

    if (inactive == 0)
        return;

    for (i = 0; i < NWORDS; i++)
    {
        __m512i one = _mm512_set1_epi64((long long)one48[i]);
        __m512i zero = _mm512_setzero_si512();

        (*l0)[0][i] = _mm512_mask_blend_epi64(inactive, (*l0)[0][i], one);
        (*l0)[1][i] = _mm512_mask_blend_epi64(inactive, (*l0)[1][i], zero);
        (*l1)[0][i] = _mm512_mask_blend_epi64(inactive, (*l1)[0][i], zero);
        (*l1)[1][i] = _mm512_mask_blend_epi64(inactive, (*l1)[1][i], zero);
        (*l2)[0][i] = _mm512_mask_blend_epi64(inactive, (*l2)[0][i], zero);
        (*l2)[1][i] = _mm512_mask_blend_epi64(inactive, (*l2)[1][i], zero);
    }
}

static void miller_batch8_state_init(miller_batch8_state *st,
                                     const POINTonE23_affine Qv[8],
                                     const POINTonE13_affine Pv[8])
{
    fp_8x1w zero;

    load_q_p_pair8_local(&st->Q, &st->Px2, Qv, Pv);

    fp2_copy_8x1(&st->T.X, &st->Q.X);
    fp2_copy_8x1(&st->T.Y, &st->Q.Y);
    fp2_set_one_alllanes_8x1(&st->T.Z);

    add_fp_8x1w(st->Px2.X, st->Px2.X, st->Px2.X);
    fp_zero_8x1w(zero);
    sub_fp_8x1w(st->Px2.X, zero, st->Px2.X);
    add_fp_8x1w(st->Px2.Y, st->Px2.Y, st->Px2.Y);
    st->active_mask = 0xFF;
}

static void miller_batch8_initial_line_mul(fp12_8x1w *acc, miller_batch8_state *st,
                                           int first)
{
    fp2_8x1x1w l0, l1, l2;

    line_dbl_8x1(&l0, &l1, &l2, &st->T, &st->T);
    line_by_px2_8x1(&l1, &l2, &st->Px2);
    miller_blend_line_identity_8x1(&l0, &l1, &l2, st->active_mask);
    if (first)
    {
        fp12_zero_8x1(acc);
        fp2_copy_8x1(&acc->c0.c[0], &l0);
        fp2_copy_8x1(&acc->c0.c[1], &l1);
        fp2_copy_8x1(&acc->c1.c[1], &l2);
    }
    else
        fp12_mul_by_line_8x1(acc, acc, &l0, &l1, &l2);
}

static void miller_batch8_line_dbl_mul(fp12_8x1w *acc, miller_batch8_state *st)
{
    fp2_8x1x1w l0, l1, l2;

    line_dbl_8x1(&l0, &l1, &l2, &st->T, &st->T);
    line_by_px2_8x1(&l1, &l2, &st->Px2);
    miller_blend_line_identity_8x1(&l0, &l1, &l2, st->active_mask);
    fp12_mul_by_line_8x1(acc, acc, &l0, &l1, &l2);
}

static void miller_batch8_line_add_mul(fp12_8x1w *acc, miller_batch8_state *st)
{
    fp2_8x1x1w l0, l1, l2;

    line_add_8x1(&l0, &l1, &l2, &st->T, &st->T, &st->Q);
    line_by_px2_8x1(&l1, &l2, &st->Px2);
    miller_blend_line_identity_8x1(&l0, &l1, &l2, st->active_mask);
    fp12_mul_by_line_8x1(acc, acc, &l0, &l1, &l2);
}

static void miller_loop_batch8xn_vec(vec384fp12 out,
                                     const POINTonE23_affine Qv[],
                                     const POINTonE13_affine Pv[],
                                     size_t groups)
{
    miller_batch8_state st[8];
    fp12_8x1w acc_v, prod_v, out_v;
    size_t g0 = 0;
    int n, k;
    int out_set = 0;
    static const int ks[5] = {2, 3, 9, 32, 16};

    while (g0 < groups)
    {
        size_t m = groups - g0;
        size_t g;

        if (m > 8)
            m = 8;

        for (g = 0; g < m; g++)
            miller_batch8_state_init(&st[g], Qv + (g0 + g) * 8, Pv + (g0 + g) * 8);

        for (g = 0; g < m; g++)
            miller_batch8_initial_line_mul(&acc_v, &st[g], g == 0);

        for (n = 0; n < 5; n++)
        {
            for (g = 0; g < m; g++)
                miller_batch8_line_add_mul(&acc_v, &st[g]);

            for (k = 0; k < ks[n]; k++)
            {
                fp12_sqr_mont_8x1(&acc_v, &acc_v);
                for (g = 0; g < m; g++)
                    miller_batch8_line_dbl_mul(&acc_v, &st[g]);
            }
        }

        fp12_conjugate_8x1(&acc_v);
        fp12_reduce_lanes_prod_8x1(&prod_v, &acc_v, 8);

        if (!out_set)
        {
            vec_copy(&out_v, &prod_v, sizeof(out_v));
            out_set = 1;
        }
        else
            fp12_mul_mont_8x1(&out_v, &out_v, &prod_v);

        g0 += m;
    }

    if (!out_set)
        vec_copy(out, BLS12_381_Rx.p12, sizeof(vec384fp12));
    else
    {
        blst_fp12 tmp;
        store_fp12_lane(&tmp, &out_v, 0);
        memcpy(out, &tmp, sizeof(tmp));
    }
}

static void miller_loop_batch8xn_padded_vec(vec384fp12 out,
                                            const POINTonE23_affine Qv[],
                                            const POINTonE13_affine Pv[],
                                            size_t n_pairs)
{
    miller_batch8_state st[8];
    fp12_8x1w acc_v, prod_v, out_v;
    size_t groups = (n_pairs + 7u) / 8u;
    size_t g0 = 0;
    int n, k;
    int out_set = 0;
    static const int ks[5] = {2, 3, 9, 32, 16};

    while (g0 < groups)
    {
        size_t m = groups - g0;
        size_t g;

        if (m > 8)
            m = 8;

        for (g = 0; g < m; g++)
        {
            size_t base = (g0 + g) * 8u;
            size_t remaining = n_pairs - base;
            size_t active = remaining >= 8u ? 8u : remaining;

            if (active < 8u)
            {
                POINTonE23_affine q_pad[8];
                POINTonE13_affine p_pad[8];
                size_t lane;

                for (lane = 0; lane < 8u; lane++)
                {
                    size_t src = lane < active ? base + lane : base;
                    q_pad[lane] = Qv[src];
                    p_pad[lane] = Pv[src];
                }
                miller_batch8_state_init(&st[g], q_pad, p_pad);
            }
            else
                miller_batch8_state_init(&st[g], Qv + base, Pv + base);

            st[g].active_mask = miller_active_mask8_from_count(active);
        }

        for (g = 0; g < m; g++)
            miller_batch8_initial_line_mul(&acc_v, &st[g], g == 0);

        for (n = 0; n < 5; n++)
        {
            for (g = 0; g < m; g++)
                miller_batch8_line_add_mul(&acc_v, &st[g]);

            for (k = 0; k < ks[n]; k++)
            {
                fp12_sqr_mont_8x1(&acc_v, &acc_v);
                for (g = 0; g < m; g++)
                    miller_batch8_line_dbl_mul(&acc_v, &st[g]);
            }
        }

        fp12_conjugate_8x1(&acc_v);
        fp12_reduce_lanes_prod_8x1(&prod_v, &acc_v, 8);

        if (!out_set)
        {
            vec_copy(&out_v, &prod_v, sizeof(out_v));
            out_set = 1;
        }
        else
            fp12_mul_mont_8x1(&out_v, &out_v, &prod_v);

        g0 += m;
    }

    if (!out_set)
        vec_copy(out, BLS12_381_Rx.p12, sizeof(vec384fp12));
    else
    {
        blst_fp12 tmp;
        store_fp12_lane(&tmp, &out_v, 0);
        memcpy(out, &tmp, sizeof(tmp));
    }
}

static void line_by_px2_8x1(fp2_8x1x1w *l1, fp2_8x1x1w *l2,
                            const point_e1_affine_8x1w *Px2)
{
    fp2_mul_fp_8x1(l1, l1, Px2->X);
    fp2_mul_fp_8x1(l2, l2, Px2->Y);
}

static void line_dbl_8x1(fp2_8x1x1w *l0, fp2_8x1x1w *l1, fp2_8x1x1w *l2,
                         point_e2_jac_8x1w *T, const point_e2_jac_8x1w *Q)
{
    fp2_8x1x1w ZZ, A, B, C, D, E, F;

    fp2_sqr_mont_8x1(&A, &Q->X);
    fp2_sqr_mont_8x1(&B, &Q->Y);
    fp2_sqr_mont_8x1(&ZZ, &Q->Z);
    fp2_sqr_mont_8x1(&C, &B);

    fp2_add_8x1(&D, &Q->X, &B);
    fp2_sqr_mont_8x1(&D, &D);
    fp2_sub_8x1(&D, &D, &A);
    fp2_sub_8x1(&D, &D, &C);
    fp2_add_8x1(&D, &D, &D);

    fp2_mul_by_3_8x1(&E, &A);
    fp2_sqr_mont_8x1(&F, &E);

    fp2_add_8x1(l0, &E, &Q->X);

    fp2_sub_8x1(&T->X, &F, &D);
    fp2_sub_8x1(&T->X, &T->X, &D);

    fp2_add_8x1(&T->Z, &Q->Y, &Q->Z);
    fp2_sqr_mont_8x1(&T->Z, &T->Z);
    fp2_sub_8x1(&T->Z, &T->Z, &B);
    fp2_sub_8x1(&T->Z, &T->Z, &ZZ);

    fp2_mul_by_8_8x1(&C, &C);
    fp2_sblr_8x1(&T->Y, &D, &T->X);
    fp2_mul_mont_8x1(&T->Y, &T->Y, &E);
    fp2_sub_8x1(&T->Y, &T->Y, &C);

    fp2_sqr_mont_8x1(l0, l0);
    fp2_sub_8x1(l0, l0, &A);
    fp2_sub_8x1(l0, l0, &F);
    fp2_lshift2_8x1(&B, &B);
    fp2_sub_8x1(l0, l0, &B);

    fp2_mul_mont_8x1(l1, &E, &ZZ);
    fp2_mul_mont_8x1(l2, &T->Z, &ZZ);
}

static void line_add_8x1(fp2_8x1x1w *l0, fp2_8x1x1w *l1, fp2_8x1x1w *l2,
                         point_e2_jac_8x1w *T, const point_e2_jac_8x1w *R,
                         const point_e2_affine_8x1w *Q)
{
    fp2_8x1x1w Z1Z1, U2, S2, H, HH, I, J, V, rr;

    fp2_sqr_mont_8x1(&Z1Z1, &R->Z);
    fp2_mul_mont_8x1(&U2, &Q->X, &Z1Z1);

    fp2_mul_mont_8x1(&S2, &Q->Y, &R->Z);
    fp2_mul_mont_8x1(&S2, &S2, &Z1Z1);

    fp2_sub_8x1(&H, &U2, &R->X);

    fp2_sqr_mont_8x1(&HH, &H);
    fp2_add_8x1(&I, &HH, &HH);
    fp2_adlr_8x1(&I, &I, &I);

    fp2_mul_mont_8x1(&J, &H, &I);

    fp2_sub_8x1(&rr, &S2, &R->Y);
    fp2_add_8x1(&rr, &rr, &rr);

    fp2_mul_mont_8x1(&V, &R->X, &I);

    fp2_sqr_mont_8x1(&T->X, &rr);
    fp2_sub_8x1(&T->X, &T->X, &J);
    fp2_sub_8x1(&T->X, &T->X, &V);
    fp2_sub_8x1(&T->X, &T->X, &V);

    fp2_mul_mont_8x1(&J, &J, &R->Y);
    fp2_sblr_8x1(&T->Y, &V, &T->X);
    fp2_mul_mont_8x1(&T->Y, &T->Y, &rr);
    fp2_sub_8x1(&T->Y, &T->Y, &J);
    fp2_sub_8x1(&T->Y, &T->Y, &J);

    fp2_add_8x1(&T->Z, &R->Z, &H);
    fp2_sqr_mont_8x1(&T->Z, &T->Z);
    fp2_sub_8x1(&T->Z, &T->Z, &Z1Z1);
    fp2_sub_8x1(&T->Z, &T->Z, &HH);

    fp2_mul_mont_8x1(&I, &rr, &Q->X);
    fp2_mul_mont_8x1(&J, &Q->Y, &T->Z);
    fp2_sub_8x1(&I, &I, &J);
    fp2_add_8x1(l0, &I, &I);
    fp2_copy_8x1(l1, &rr);
    fp2_copy_8x1(l2, &T->Z);
}

static void miller_loop_batch8_terms(fp12_8x1w *out,
                                     const POINTonE23_affine Qv[8],
                                     const POINTonE13_affine Pv[8])
{
    point_e2_jac_8x1w T;
    point_e2_affine_8x1w Q;
    point_e1_affine_8x1w Px2;
    fp12_8x1w acc;
    fp2_8x1x1w l0, l1, l2;
    int i, n, k;
    fp_8x1w zero;
    static const int ks[5] = {2, 3, 9, 32, 16};

    load_q_p_pair8_local(&Q, &Px2, Qv, Pv);

    fp2_copy_8x1(&T.X, &Q.X);
    fp2_copy_8x1(&T.Y, &Q.Y);
    fp2_set_one_alllanes_8x1(&T.Z);

    add_fp_8x1w(Px2.X, Px2.X, Px2.X);
    fp_zero_8x1w(zero);
    sub_fp_8x1w(Px2.X, zero, Px2.X);

    add_fp_8x1w(Px2.Y, Px2.Y, Px2.Y);

    line_dbl_8x1(&l0, &l1, &l2, &T, &T);
    line_by_px2_8x1(&l1, &l2, &Px2);
    fp12_zero_8x1(&acc);
    fp2_copy_8x1(&acc.c0.c[0], &l0);
    fp2_copy_8x1(&acc.c0.c[1], &l1);
    fp2_copy_8x1(&acc.c1.c[1], &l2);

    for (n = 0; n < 5; n++)
    {
        line_add_8x1(&l0, &l1, &l2, &T, &T, &Q);
        line_by_px2_8x1(&l1, &l2, &Px2);
        fp12_mul_by_line_8x1(&acc, &acc, &l0, &l1, &l2);

        for (k = 0; k < ks[n]; k++)
        {
            fp12_sqr_mont_8x1(&acc, &acc);
            line_dbl_8x1(&l0, &l1, &l2, &T, &T);
            line_by_px2_8x1(&l1, &l2, &Px2);
            fp12_mul_by_line_8x1(&acc, &acc, &l0, &l1, &l2);
        }
    }

    fp12_conjugate_8x1(&acc);
    *out = acc;
}

static void hash_to_field4_8x(vec384x u0[8], vec384x u1[8],
                              const unsigned char *const msg[8], const size_t msg_len[8],
                              const unsigned char *DST, size_t DST_len,
                              const unsigned char *const aug[8], const size_t aug_len[8])
{
    int lane;
    for (lane = 0; lane < 8; lane++)
    {
        vec384 tmp[4];
        const unsigned char *a = (aug != NULL) ? aug[lane] : NULL;
        size_t al = (aug_len != NULL) ? aug_len[lane] : 0;
        hash_to_field(tmp, 4, a, al, msg[lane], msg_len[lane], DST, DST_len);
        memcpy(u0[lane][0], tmp[0], sizeof(vec384));
        memcpy(u0[lane][1], tmp[1], sizeof(vec384));
        memcpy(u1[lane][0], tmp[2], sizeof(vec384));
        memcpy(u1[lane][1], tmp[3], sizeof(vec384));
    }
}

static void hash_to_field4_8x_fp2(fp2_8x1x1w u0, fp2_8x1x1w u1,
                                  const unsigned char *const msg[8], const size_t msg_len[8],
                                  const unsigned char *DST, size_t DST_len,
                                  const unsigned char *const aug[8], const size_t aug_len[8])
{
    uint64_t lane48[8][4][NWORDS];
    int lane, i;
    for (lane = 0; lane < 8; lane++)
    {
        vec384 tmp[4];
        const unsigned char *a = (aug != NULL) ? aug[lane] : NULL;
        size_t al = (aug_len != NULL) ? aug_len[lane] : 0;
        hash_to_field(tmp, 4, a, al, msg[lane], msg_len[lane], DST, DST_len);
        for (i = 0; i < 4; i++)
            conv_64to48_mpi(lane48[lane][i], tmp[i], NWORDS, SWORDS);
    }
    for (i = 0; i < NWORDS; i++)
    {
        u0[0][i] = VSET(lane48[7][0][i], lane48[6][0][i], lane48[5][0][i], lane48[4][0][i], lane48[3][0][i], lane48[2][0][i], lane48[1][0][i], lane48[0][0][i]);
        u0[1][i] = VSET(lane48[7][1][i], lane48[6][1][i], lane48[5][1][i], lane48[4][1][i], lane48[3][1][i], lane48[2][1][i], lane48[1][1][i], lane48[0][1][i]);
        u1[0][i] = VSET(lane48[7][2][i], lane48[6][2][i], lane48[5][2][i], lane48[4][2][i], lane48[3][2][i], lane48[2][2][i], lane48[1][2][i], lane48[0][2][i]);
        u1[1][i] = VSET(lane48[7][3][i], lane48[6][3][i], lane48[5][3][i], lane48[4][3][i], lane48[3][3][i], lane48[2][3][i], lane48[1][3][i], lane48[0][3][i]);
    }
}

static void hash_to_field2_8x(vec384 u[8][2],
                              const unsigned char *const msg[8], const size_t msg_len[8],
                              const unsigned char *DST, size_t DST_len,
                              const unsigned char *const aug[8], const size_t aug_len[8])
{
    int lane;
    for (lane = 0; lane < 8; lane++)
    {
        const unsigned char *a = (aug != NULL) ? aug[lane] : NULL;
        size_t al = (aug_len != NULL) ? aug_len[lane] : 0;
        hash_to_field(u[lane], 2, a, al, msg[lane], msg_len[lane], DST, DST_len);
    }
}

void bench_hash_to_field2_8x(vec384 u[8][2],
                             const unsigned char *const msg[8], const size_t msg_len[8],
                             const unsigned char *DST, size_t DST_len,
                             const unsigned char *const aug[8], const size_t aug_len[8])
{
    hash_to_field2_8x(u, msg, msg_len, DST, DST_len, aug, aug_len);
}

static void hash_to_field1_8x(vec384 u[8],
                              const unsigned char *const msg[8], const size_t msg_len[8],
                              const unsigned char *DST, size_t DST_len,
                              const unsigned char *const aug[8], const size_t aug_len[8])
{
    int lane;
    for (lane = 0; lane < 8; lane++)
    {
        vec384 tmp[1];
        const unsigned char *a = (aug != NULL) ? aug[lane] : NULL;
        size_t al = (aug_len != NULL) ? aug_len[lane] : 0;
        hash_to_field(tmp, 1, a, al, msg[lane], msg_len[lane], DST, DST_len);
        memcpy(u[lane], tmp[0], sizeof(vec384));
    }
}

static void hash_to_field3_8x(vec384x u0[8],
                              const unsigned char *const msg[8], const size_t msg_len[8],
                              const unsigned char *DST, size_t DST_len,
                              const unsigned char *const aug[8], const size_t aug_len[8])
{
    int lane;
    for (lane = 0; lane < 8; lane++)
    {
        vec384 tmp[3];
        const unsigned char *a = (aug != NULL) ? aug[lane] : NULL;
        size_t al = (aug_len != NULL) ? aug_len[lane] : 0;
        hash_to_field(tmp, 3, a, al, msg[lane], msg_len[lane], DST, DST_len);
        memcpy(u0[lane][0], tmp[0], sizeof(vec384));
        memcpy(u0[lane][1], tmp[1], sizeof(vec384));
    }
}

void bench_hash_to_field4_8x(vec384x u0[8], vec384x u1[8],
                             const unsigned char *const msg[8], const size_t msg_len[8],
                             const unsigned char *DST, size_t DST_len,
                             const unsigned char *const aug[8], const size_t aug_len[8])
{
    hash_to_field4_8x(u0, u1, msg, msg_len, DST, DST_len, aug, aug_len);
}

bool_t groupcheck_g2_8x(const blst_p2 in[8], uint8_t out_mask[8])
{
    pointe2_8x vin;
    __mmask8 subgroup_mask;
    //__mmask8 oncurve_mask;
    __mmask8 inf_mask;
    __mmask8 ok_mask;
    int i;

    blstp2_8x_to_vec8x(&vin, (const blst_p2_8x *)in);
    subgroup_mask = subgroup_test_g2_pointe2_v8x(&vin);
    // oncurve_mask = pointe2_v8x_oncurve_mask(&vin);
    inf_mask = pointe2_v8x_is_inf_mask(&vin);
    // ok_mask = subgroup_mask & oncurve_mask & (~inf_mask);
    ok_mask = subgroup_mask & (~inf_mask);

    if (out_mask != NULL)
        for (i = 0; i < 8; i++)
            out_mask[i] = (uint8_t)((ok_mask >> i) & 1);

    return (bool_t)(ok_mask == 0xFF);
}

void hash_to_g1_8x(blst_p1 out[8],
                   const unsigned char *const msg[8], const size_t msg_len[8],
                   const unsigned char *DST, size_t DST_len,
                   const unsigned char *const aug[8], const size_t aug_len[8])
{
    vec384 u[8][2];
    vec384 u0[8], u1[8];
    pointe1_8x vp0, vp1, vsum, vin, vout;
    fp_8x1w a4;
    int i;

    hash_to_field2_8x(u, msg, msg_len, DST, DST_len, aug, aug_len);
    for (i = 0; i < 8; i++)
    {
        memcpy(u0[i], u[i][0], sizeof(vec384));
        memcpy(u1[i], u[i][1], sizeof(vec384));
    }

    set_const_fp_from_vec384_8x1w(a4, Aprime_E11);
    map_to_isogenous_e1_pair_pointe1_v8x(&vp0, &vp1, u0, u1);
    pointe1_v8x_dadd_a4(&vsum, &vp0, &vp1, a4);
    isogeny_map_to_e1_pointe1_v8x(&vin, &vsum);
    clear_cofactor_g1_pointe1_v8x(&vout, &vin);
    vec8x_to_blstp1_8x((blst_p1_8x *)out, &vout);
}

void encode_to_g1_8x(blst_p1 out[8],
                     const unsigned char *const msg[8], const size_t msg_len[8],
                     const unsigned char *DST, size_t DST_len,
                     const unsigned char *const aug[8], const size_t aug_len[8])
{
    vec384 u[8];
    pointe1_8x vin, vmid, vout;

    hash_to_field1_8x(u, msg, msg_len, DST, DST_len, aug, aug_len);
    map_to_isogenous_e1_pointe1_v8x(&vin, u);
    isogeny_map_to_e1_pointe1_v8x(&vmid, &vin);
    clear_cofactor_g1_pointe1_v8x(&vout, &vmid);
    vec8x_to_blstp1_8x((blst_p1_8x *)out, &vout);
}

void hash_to_g2_8x(blst_p2 out[8],
                   const unsigned char *const msg[8], const size_t msg_len[8],
                   const unsigned char *DST, size_t DST_len,
                   const unsigned char *const aug[8], const size_t aug_len[8])
{
    fp2_8x1x1w u0, u1;
    pointe2_8x vp0, vp1, vsum, vin, vout;
    fp2_8x1x1w a4;

    hash_to_field4_8x_fp2(u0, u1, msg, msg_len, DST, DST_len, aug, aug_len);

    fp_zero_8x1w(a4[0]);
    set_const_fp_from_vec384_8x1w(a4[1], Aprime_E21[1]);

    map_to_isogenous_e2_pair_pointe2_v8x_fp2(&vp0, &vp1, u0, u1);
    pointe2_v8x_dadd_a4(&vsum, &vp0, &vp1, a4);
    isogeny_map_to_e2_pointe2_v8x(&vin, &vsum);

    clear_cofactor_g2_pointe2_v8x(&vout, &vin);
    vec8x_to_blstp2_8x((blst_p2_8x *)out, &vout);
}

static inline void pack_fp2_8x1x1w_from_4x_pairs_local(fp2_8x1x1w out,
                                                       const vec384x u0[4],
                                                       const vec384x u1[4])
{
    __m512i re64[SWORDS], im64[SWORDS];
    int i;

    for (i = 0; i < SWORDS; i++)
    {
        re64[i] = VSET(u1[3][0][i], u1[2][0][i], u1[1][0][i], u1[0][0][i],
                       u0[3][0][i], u0[2][0][i], u0[1][0][i], u0[0][0][i]);
        im64[i] = VSET(u1[3][1][i], u1[2][1][i], u1[1][1][i], u1[0][1][i],
                       u0[3][1][i], u0[2][1][i], u0[1][1][i], u0[0][1][i]);
    }

    conv_64to48_fp_8x1w(out[0], re64);
    conv_64to48_fp_8x1w(out[1], im64);
}

static inline void split_pointe2_8x_to_two_4x_local(pointe2_4x *out0,
                                                    pointe2_4x *out1,
                                                    const pointe2_8x *in)
{
    uint64_t re[8], im[8];

    for (int i = 0; i < NWORDS; i++)
    {
        _mm512_storeu_si512((void *)re, in->x[0][i]);
        _mm512_storeu_si512((void *)im, in->x[1][i]);
        out0->x[i] = VSET(im[3], re[3], im[2], re[2],
                          im[1], re[1], im[0], re[0]);
        out1->x[i] = VSET(im[7], re[7], im[6], re[6],
                          im[5], re[5], im[4], re[4]);

        _mm512_storeu_si512((void *)re, in->y[0][i]);
        _mm512_storeu_si512((void *)im, in->y[1][i]);
        out0->y[i] = VSET(im[3], re[3], im[2], re[2],
                          im[1], re[1], im[0], re[0]);
        out1->y[i] = VSET(im[7], re[7], im[6], re[6],
                          im[5], re[5], im[4], re[4]);

        _mm512_storeu_si512((void *)re, in->z[0][i]);
        _mm512_storeu_si512((void *)im, in->z[1][i]);
        out0->z[i] = VSET(im[3], re[3], im[2], re[2],
                          im[1], re[1], im[0], re[0]);
        out1->z[i] = VSET(im[7], re[7], im[6], re[6],
                          im[5], re[5], im[4], re[4]);
    }
}

void hash_to_g2_4x(blst_p2 out[4],
                   const unsigned char *const msg[4], const size_t msg_len[4],
                   const unsigned char *DST, size_t DST_len,
                   const unsigned char *const aug[4], const size_t aug_len[4])
{
    const unsigned char *const *aug_ptr = aug;
    const size_t *aug_len_ptr = aug_len;
    const unsigned char *null_aug[4] = {NULL, NULL, NULL, NULL};
    const size_t zero_aug_len[4] = {0, 0, 0, 0};

    if (aug_ptr == NULL)
        aug_ptr = null_aug;
    if (aug_len_ptr == NULL)
        aug_len_ptr = zero_aug_len;
    vec384x u0[4], u1[4];
    pointe2_8x vmap;
    pointe2_4x vp0, vp1, vsum, vin, vout;
    fp2_8x1x1w u01;
    fp2_4x2x1w a4;

    for (int lane = 0; lane < 4; lane++)
    {
        vec384x lane_u[2];

        hash_to_field(lane_u[0], 4, aug_ptr[lane], aug_len_ptr[lane], msg[lane], msg_len[lane], DST, DST_len);
        memcpy(u0[lane], lane_u[0], sizeof(vec384x));
        memcpy(u1[lane], lane_u[1], sizeof(vec384x));
    }

    fp_zero_8x1w(a4);
    for (int i = 0; i < NWORDS; i++)
        a4[i] = _mm512_mask_set1_epi64(a4[i], 0xAA, (long long)Aprime_E21[1][i]);

    pack_fp2_8x1x1w_from_4x_pairs_local(u01, u0, u1);
    map_to_isogenous_e2_pointe2_v8x_fp2(&vmap, u01);
    split_pointe2_8x_to_two_4x_local(&vp0, &vp1, &vmap);
    pointe2_dadd_a4_4x(&vsum, &vp0, &vp1, a4);
    isogeny_map_to_e2_pointe2_4x(&vin, &vsum);
    clear_cofactor_g2_pointe2_4x(&vout, &vin);
    vec4x2x1_to_p2_4x((blst_p2_4x *)out, vout.x, vout.y, vout.z);
}

static void pointe2_2x2x2_to_blstp2_pair_local_fp12(blst_p2 out[2], const pointe2_2x2x2 *in)
{
    uint64_t active[NWORDS];

    memset(out, 0, 2 * sizeof(*out));
    for (int lane = 0; lane < 2; lane++)
    {
        const int rech = lane == 0 ? 4 : 0;
        const int imch = lane == 0 ? 6 : 2;

        get_channel_4x2w(active, in->x, rech);
        conv_active_to_u64_mont48_mpi(out[lane].x.fp[0].l, active);
        get_channel_4x2w(active, in->x, imch);
        conv_active_to_u64_mont48_mpi(out[lane].x.fp[1].l, active);

        get_channel_4x2w(active, in->y, rech);
        conv_active_to_u64_mont48_mpi(out[lane].y.fp[0].l, active);
        get_channel_4x2w(active, in->y, imch);
        conv_active_to_u64_mont48_mpi(out[lane].y.fp[1].l, active);

        get_channel_4x2w(active, in->z, rech);
        conv_active_to_u64_mont48_mpi(out[lane].z.fp[0].l, active);
        get_channel_4x2w(active, in->z, imch);
        conv_active_to_u64_mont48_mpi(out[lane].z.fp[1].l, active);
    }
}

static void pointe2_2x2x2_to_pointe2_2x_local_fp12(pointe2_2x *out, const pointe2_2x2x2 *in)
{
    blst_p2 pair[2];

    pointe2_2x2x2_to_blstp2_pair_local_fp12(pair, in);
    p2_2x_to_vec4x2x1(out->xy, out->zz, (const blst_p2_2x *)pair);
}

extern void isogeny_map_to_e2_pointe2_2x_2(pointe2_2x *out, const blst_p2 in[2]);

void hash_to_g2_2x(blst_p2 out[2],
                   const unsigned char *const msg[2], const size_t msg_len[2],
                   const unsigned char *DST, size_t DST_len,
                   const unsigned char *const aug[2], const size_t aug_len[2])
{
    const unsigned char *const *aug_ptr = aug;
    const size_t *aug_len_ptr = aug_len;
    const unsigned char *null_aug[2] = {NULL, NULL};
    const size_t zero_aug_len[2] = {0, 0};

    if (aug_ptr == NULL)
        aug_ptr = null_aug;
    if (aug_len_ptr == NULL)
        aug_len_ptr = zero_aug_len;
    vec384x u0[2], u1[2], u4[4];
    pointe2_4x vmap;
    pointe2_2x vin, vout;
    blst_p2 pmap0[2], pmap1[2], psum[2];
    blst_p2 mapped[4];

    for (int lane = 0; lane < 2; lane++)
    {
        vec384x lane_u[2];

        hash_to_field(lane_u[0], 4, aug_ptr[lane], aug_len_ptr[lane], msg[lane], msg_len[lane], DST, DST_len);
        memcpy(u0[lane], lane_u[0], sizeof(vec384x));
        memcpy(u1[lane], lane_u[1], sizeof(vec384x));
    }

    memcpy(u4[0], u0[0], sizeof(vec384x));
    memcpy(u4[1], u0[1], sizeof(vec384x));
    memcpy(u4[2], u1[0], sizeof(vec384x));
    memcpy(u4[3], u1[1], sizeof(vec384x));
    map_to_isogenous_e2_pointe2_4x(&vmap, u4);
    vec4x2x1_to_p2_4x((blst_p2_4x *)mapped, vmap.x, vmap.y, vmap.z);
    pmap0[0] = mapped[0];
    pmap0[1] = mapped[1];
    pmap1[0] = mapped[2];
    pmap1[1] = mapped[3];

    for (int lane = 0; lane < 2; lane++)
        blst_p2_add_or_double(&psum[lane], &pmap0[lane], &pmap1[lane], Aprime_E21);

    isogeny_map_to_e2_pointe2_2x_2(&vin, psum);
    clear_cofactor_g2_pointe2_2x(&vout, &vin);
    vec4x2x1_to_p2_2x((blst_p2_2x *)out, vout.xy, vout.zz);
}

void encode_to_g2_8x(blst_p2 out[8],
                     const unsigned char *const msg[8], const size_t msg_len[8],
                     const unsigned char *DST, size_t DST_len,
                     const unsigned char *const aug[8], const size_t aug_len[8])
{
    vec384x u0[8];
    pointe2_8x vin, vmid, vout;

    hash_to_field3_8x(u0, msg, msg_len, DST, DST_len, aug, aug_len);
    map_to_isogenous_e2_pointe2_v8x(&vin, u0);
    isogeny_map_to_e2_pointe2_v8x(&vmid, &vin);
    clear_cofactor_g2_pointe2_v8x(&vout, &vmid);
    vec8x_to_blstp2_8x((blst_p2_8x *)out, &vout);
}

void miller_loop_n_8x(vec384fp12 ret, const POINTonE23_affine Q[8],
                      const POINTonE13_affine P[8])
{
    fp12_8x1w terms;
    vec384fp12 lanes[8];
    vec384fp12 p01, p23, p45, p67, p0123, p4567;

    miller_loop_batch8_terms(&terms, Q, P);
    store_fp12_terms_8x1_local(lanes, &terms);

    mul_fp12_vector(p01, lanes[0], lanes[1]);
    mul_fp12_vector(p23, lanes[2], lanes[3]);
    mul_fp12_vector(p45, lanes[4], lanes[5]);
    mul_fp12_vector(p67, lanes[6], lanes[7]);
    mul_fp12_vector(p0123, p01, p23);
    mul_fp12_vector(p4567, p45, p67);
    mul_fp12_vector(ret, p0123, p4567);
}

void miller_loop_8xn_8x(vec384fp12 ret, const POINTonE23_affine Q[],
                        const POINTonE13_affine P[], size_t n)
{
    vec384fp12 out;
    size_t groups;

    if (n == 0)
    {
        vec_copy(ret, BLS12_381_Rx.p12, sizeof(vec384fp12));
        return;
    }

    /* This path is designed for full 8-way chunks. */
    if ((n & 7u) != 0)
    {
        miller_loop_vec(ret, Q, P, n);
        return;
    }

    groups = n / 8;
    if (groups == 1)
    {
        miller_loop_n_8x(ret, Q, P);
        return;
    }

    miller_loop_batch8xn_vec(out, Q, P, groups);
    vec_copy(ret, out, sizeof(out));
}

void miller_loop_8xn_8x_padded(vec384fp12 ret, const POINTonE23_affine Q[],
                               const POINTonE13_affine P[], size_t n)
{
    vec384fp12 out;

    if (n == 0)
    {
        vec_copy(ret, BLS12_381_Rx.p12, sizeof(vec384fp12));
        return;
    }

    if ((n & 7u) == 0)
    {
        miller_loop_8xn_8x(ret, Q, P, n);
        return;
    }

    miller_loop_batch8xn_padded_vec(out, Q, P, n);
    vec_copy(ret, out, sizeof(out));
}
