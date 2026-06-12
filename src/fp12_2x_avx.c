#include "fp12_avx.h"
#include "fp12_avx_local.h"

typedef struct
{
    fp2_4x2x1w x;
    fp2_4x2x1w y;
    fp2_4x2x1w z;
} point2_2x_packed_local;

typedef struct
{
    fp2_4x2x1w l0;
    fp2_4x2x1w l1;
    fp2_4x2x1w l2;
} linefp6_2x_packed_local;

static void carryp_fp_8x1w_local(fp_8x1w a)
{
    (void)a;
}

static inline void fp6_add_local(vec384fp6 r, const vec384fp6 a, const vec384fp6 b)
{
    add_fp2(r[0], a[0], b[0]);
    add_fp2(r[1], a[1], b[1]);
    add_fp2(r[2], a[2], b[2]);
}

static inline void fp6_sub_local(vec384fp6 r, const vec384fp6 a, const vec384fp6 b)
{
    sub_fp2(r[0], a[0], b[0]);
    sub_fp2(r[1], a[1], b[1]);
    sub_fp2(r[2], a[2], b[2]);
}

static inline void fp2_mul_by_u_plus_1_local(vec384x ret, const vec384x a)
{
    mul_by_1_plus_i_mod_384x(ret, a, BLS12_381_P);
}

static inline void add_fp2_8x1x1w_local(fp2_8x1x1w r, const fp2_8x1x1w a, const fp2_8x1x1w b)
{
    add_fp_8x1w(r[0], a[0], b[0]);
    add_fp_8x1w(r[1], a[1], b[1]);
}

static void asax6_fp_8x1w_local(fp_8x1w r, const fp_8x1w a, const fp_8x1w b)
{
    const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
    const __m512i a4 = a[4], a5 = a[5], a6 = a[6], a7 = a[7];
    const __m512i b0 = b[0], b1 = b[1], b2 = b[2], b3 = b[3];
    const __m512i b4 = b[4], b5 = b[5], b6 = b[6], b7 = b[7];
    const __m512i p0 = VSET1(P48[0]), p1 = VSET1(P48[1]), p2 = VSET1(P48[2]);
    const __m512i p3 = VSET1(P48[3]), p4 = VSET1(P48[4]), p5 = VSET1(P48[5]);
    const __m512i p6 = VSET1(P48[6]), p7 = VSET1(P48[7]);
    const __m512i bmask = VSET1(BMASK);
    __m512i r0, r1, r2, r3, r4, r5, r6, r7, smask;
    __m512i t0, t1, t2, t3, t4, t5, t6, t7;

    r0 = VMADD(a0, 0xBF, a0, b0);
    r1 = VMADD(a1, 0xBF, a1, b1);
    r2 = VMADD(a2, 0xBF, a2, b2);
    r3 = VMADD(a3, 0xBF, a3, b3);
    r4 = VMADD(a4, 0xBF, a4, b4);
    r5 = VMADD(a5, 0xBF, a5, b5);
    r6 = VMADD(a6, 0xBF, a6, b6);
    r7 = VMADD(a7, 0xBF, a7, b7);

    t0 = VMBLEND(0xBF, b0, p0);
    t1 = VMBLEND(0xBF, b1, p1);
    t2 = VMBLEND(0xBF, b2, p2);
    t3 = VMBLEND(0xBF, b3, p3);
    t4 = VMBLEND(0xBF, b4, p4);
    t5 = VMBLEND(0xBF, b5, p5);
    t6 = VMBLEND(0xBF, b6, p6);
    t7 = VMBLEND(0xBF, b7, p7);

    r0 = VSUB(r0, t0);
    r1 = VSUB(r1, t1);
    r2 = VSUB(r2, t2);
    r3 = VSUB(r3, t3);
    r4 = VSUB(r4, t4);
    r5 = VSUB(r5, t5);
    r6 = VSUB(r6, t6);
    r7 = VSUB(r7, t7);

    t0 = VADD(r1, VSRA(r0, BRADIX));
    t0 = VADD(r2, VSRA(t0, BRADIX));
    t0 = VADD(r3, VSRA(t0, BRADIX));
    t0 = VADD(r4, VSRA(t0, BRADIX));
    t0 = VADD(r5, VSRA(t0, BRADIX));
    t0 = VADD(r6, VSRA(t0, BRADIX));
    t0 = VADD(r7, VSRA(t0, BRADIX));
    smask = VSRA(t0, 63);

    r0 = VADD(r0, VAND(p0, smask));
    r1 = VADD(r1, VAND(p1, smask));
    r2 = VADD(r2, VAND(p2, smask));
    r3 = VADD(r3, VAND(p3, smask));
    r4 = VADD(r4, VAND(p4, smask));
    r5 = VADD(r5, VAND(p5, smask));
    r6 = VADD(r6, VAND(p6, smask));
    r7 = VADD(r7, VAND(p7, smask));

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
    r7 = VAND(r7, bmask);

    r[0] = r0;
    r[1] = r1;
    r[2] = r2;
    r[3] = r3;
    r[4] = r4;
    r[5] = r5;
    r[6] = r6;
    r[7] = r7;
}

static void assx6_fp_8x1w_local(fp_8x1w r, const fp_8x1w a, const fp_8x1w b)
{
    const __m512i a0 = a[0], a1 = a[1], a2 = a[2], a3 = a[3];
    const __m512i a4 = a[4], a5 = a[5], a6 = a[6], a7 = a[7];
    const __m512i b0 = b[0], b1 = b[1], b2 = b[2], b3 = b[3];
    const __m512i b4 = b[4], b5 = b[5], b6 = b[6], b7 = b[7];
    const __m512i p0 = VSET1(P48[0]), p1 = VSET1(P48[1]), p2 = VSET1(P48[2]);
    const __m512i p3 = VSET1(P48[3]), p4 = VSET1(P48[4]), p5 = VSET1(P48[5]);
    const __m512i p6 = VSET1(P48[6]), p7 = VSET1(P48[7]);
    const __m512i bmask = VSET1(BMASK);
    __m512i r0, r1, r2, r3, r4, r5, r6, r7, smask;
    __m512i t0, t1, t2, t3, t4, t5, t6, t7;

    r0 = VMADD(a0, 0x80, a0, b0);
    r1 = VMADD(a1, 0x80, a1, b1);
    r2 = VMADD(a2, 0x80, a2, b2);
    r3 = VMADD(a3, 0x80, a3, b3);
    r4 = VMADD(a4, 0x80, a4, b4);
    r5 = VMADD(a5, 0x80, a5, b5);
    r6 = VMADD(a6, 0x80, a6, b6);
    r7 = VMADD(a7, 0x80, a7, b7);

    t0 = VMBLEND(0x80, b0, p0);
    t1 = VMBLEND(0x80, b1, p1);
    t2 = VMBLEND(0x80, b2, p2);
    t3 = VMBLEND(0x80, b3, p3);
    t4 = VMBLEND(0x80, b4, p4);
    t5 = VMBLEND(0x80, b5, p5);
    t6 = VMBLEND(0x80, b6, p6);
    t7 = VMBLEND(0x80, b7, p7);

    r0 = VSUB(r0, t0);
    r1 = VSUB(r1, t1);
    r2 = VSUB(r2, t2);
    r3 = VSUB(r3, t3);
    r4 = VSUB(r4, t4);
    r5 = VSUB(r5, t5);
    r6 = VSUB(r6, t6);
    r7 = VSUB(r7, t7);

    t0 = VADD(r1, VSRA(r0, BRADIX));
    t0 = VADD(r2, VSRA(t0, BRADIX));
    t0 = VADD(r3, VSRA(t0, BRADIX));
    t0 = VADD(r4, VSRA(t0, BRADIX));
    t0 = VADD(r5, VSRA(t0, BRADIX));
    t0 = VADD(r6, VSRA(t0, BRADIX));
    t0 = VADD(r7, VSRA(t0, BRADIX));
    smask = VSRA(t0, 63);

    r0 = VADD(r0, VAND(p0, smask));
    r1 = VADD(r1, VAND(p1, smask));
    r2 = VADD(r2, VAND(p2, smask));
    r3 = VADD(r3, VAND(p3, smask));
    r4 = VADD(r4, VAND(p4, smask));
    r5 = VADD(r5, VAND(p5, smask));
    r6 = VADD(r6, VAND(p6, smask));
    r7 = VADD(r7, VAND(p7, smask));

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
    r7 = VAND(r7, bmask);

    r[0] = r0;
    r[1] = r1;
    r[2] = r2;
    r[3] = r3;
    r[4] = r4;
    r[5] = r5;
    r[6] = r6;
    r[7] = r7;
}

static void sqr_fp12_vec_v1_prepare_local(fp2_4x2x1w s0, fp2_4x2x1w s1, fp2_4x2x1w s2,
                                          const fp2_4x2x1w a0, const fp2_4x2x1w a1)
{
    fp2_4x2x1w t0, t1, t2, t3;
    const __m512i m0 = VSET(5, 4, 3, 2, 1, 0, 7, 6);
    const __m512i m1 = VSET(3, 2, 1, 0, 7, 6, 5, 4);
    const __m512i m2 = VSET(5, 4, 1, 0, 7, 6, 3, 2);
    const __m512i m3 = VSET(7, 6, 3, 2, 5, 4, 1, 0);

    asax6_fp_8x1w_local(t0, a0, a1);
    blend_0x0F(t1, t0, a1);
    perm_var(t1, t1, m0);
    add_fp2_4x2x1w(t1, a0, t1);
    perm_var(t2, a1, m1);
    blend_0x0F(t2, t2, a0);

    perm_var(s0, t2, m2);
    perm_1032(t3, t0);
    blend_0x03(t3, t3, t1);
    blend_0x0F(s0, s0, t3);

    perm_var(s1, t2, m3);
    perm_1032(t3, t1);
    blend_0x03(t3, t0, t3);
    blend_0x0F(s1, s1, t3);

    perm_1032(s2, a1);
    blend_0xC0(s2, a0, s2);
    perm_var(t2, t0, m3);
    perm_var(t3, t1, m1);
    blend_0x03(t2, t2, t3);
    blend_0x0F(s2, s2, t2);
}

static void sqr_fp12_vec_v1_finish_local(fp2_4x2x1w r0, fp2_4x2x1w r1,
                                         const fp2_4x2x1w in_t0, const fp2_4x2x1w in_t1)
{
    fp2_4x2x1w t0, t1, t2, t3, t4;
    const __m512i m0 = VSET(5, 4, 3, 2, 1, 0, 7, 6);
    const __m512i m1 = VSET(3, 2, 1, 0, 7, 6, 5, 4);
    const __m512i m4 = VSET(4, 4, 1, 0, 7, 6, 3, 2);
    const __m512i m5 = VSET(5, 5, 5, 4, 7, 6, 3, 2);

    vec_copy(t0, in_t0, sizeof(t0));
    vec_copy(t1, in_t1, sizeof(t1));

    perm_var(t2, t0, m1);
    blend_0x0F(t2, t1, t2);
    add_fp2_4x2x1w(r1, t2, t2);

    perm_var(t4, t1, m4);
    blend_0x0F(t4, t4, t0);
    perm_var(t3, t1, m5);
    blend_0x0F(t3, t3, t2);
    assx6_fp_8x1w_local(t3, t4, t3);
    blend_0x0F(t4, t3, t2);
    perm_var(t4, t4, m0);
    sub_fp2_4x2x1w(r0, t3, t4);
}

static void pack_mul_fp6_sqrx2_8x1x1w_local(fp2_8x1x1w ab0, fp2_8x1x1w ab1, fp2_8x1x1w ab2,
                                            const fp2_4x2x1w s0a, const fp2_4x2x1w s1a, const fp2_4x2x1w s2a,
                                            const fp2_4x2x1w s0b, const fp2_4x2x1w s1b, const fp2_4x2x1w s2b)
{
    const __m512i idx_re = _mm512_set_epi64(6, 4, 6, 4, 2, 0, 2, 0);
    const __m512i idx_im = _mm512_set_epi64(7, 5, 7, 5, 3, 1, 3, 1);
    const __mmask8 mask_b = 0xCC;
    const __m512i *srca, *srcb;
    int i, j;

    for (i = 0; i < 3; i++)
    {
        if (i == 0)
        {
            srca = s0a;
            srcb = s0b;
        }
        else if (i == 1)
        {
            srca = s1a;
            srcb = s1b;
        }
        else
        {
            srca = s2a;
            srcb = s2b;
        }
        if (i == 0)
        {
            for (j = 0; j < NWORDS; j++)
            {
                ab0[0][j] = _mm512_permutexvar_epi64(idx_re, srca[j]);
                ab0[0][j] = _mm512_mask_blend_epi64(mask_b, ab0[0][j], _mm512_permutexvar_epi64(idx_re, srcb[j]));
                ab0[1][j] = _mm512_permutexvar_epi64(idx_im, srca[j]);
                ab0[1][j] = _mm512_mask_blend_epi64(mask_b, ab0[1][j], _mm512_permutexvar_epi64(idx_im, srcb[j]));
            }
        }
        else if (i == 1)
        {
            for (j = 0; j < NWORDS; j++)
            {
                ab1[0][j] = _mm512_permutexvar_epi64(idx_re, srca[j]);
                ab1[0][j] = _mm512_mask_blend_epi64(mask_b, ab1[0][j], _mm512_permutexvar_epi64(idx_re, srcb[j]));
                ab1[1][j] = _mm512_permutexvar_epi64(idx_im, srca[j]);
                ab1[1][j] = _mm512_mask_blend_epi64(mask_b, ab1[1][j], _mm512_permutexvar_epi64(idx_im, srcb[j]));
            }
        }
        else
        {
            for (j = 0; j < NWORDS; j++)
            {
                ab2[0][j] = _mm512_permutexvar_epi64(idx_re, srca[j]);
                ab2[0][j] = _mm512_mask_blend_epi64(mask_b, ab2[0][j], _mm512_permutexvar_epi64(idx_re, srcb[j]));
                ab2[1][j] = _mm512_permutexvar_epi64(idx_im, srca[j]);
                ab2[1][j] = _mm512_mask_blend_epi64(mask_b, ab2[1][j], _mm512_permutexvar_epi64(idx_im, srcb[j]));
            }
        }
    }
}

static void unpack_mul_fp6_sqrx2_to_t_local(fp2_4x2x1w t0a, fp2_4x2x1w t1a,
                                            fp2_4x2x1w t0b, fp2_4x2x1w t1b,
                                            const fp2_8x1x1w p01, const fp2_8x1x1w p2)
{
    const __m512i idx_a = _mm512_set_epi64(13, 5, 12, 4, 9, 1, 8, 0);
    const __m512i idx_b = _mm512_set_epi64(15, 7, 14, 6, 11, 3, 10, 2);
    int j;

    for (j = 0; j < NWORDS; j++)
    {
        t0a[j] = _mm512_permutex2var_epi64(p01[0][j], idx_a, p01[1][j]);
        t1a[j] = _mm512_permutex2var_epi64(p2[0][j], idx_a, p2[1][j]);
        t0b[j] = _mm512_permutex2var_epi64(p01[0][j], idx_b, p01[1][j]);
        t1b[j] = _mm512_permutex2var_epi64(p2[0][j], idx_b, p2[1][j]);
    }
}

static inline void dup_low_half_fp2_4x2x1w_local(fp2_4x2x1w out, const fp2_4x2x1w in)
{
    const __m512i idx = VSET(3, 2, 1, 0, 3, 2, 1, 0);
    int i;

    for (i = 0; i < NWORDS; i++)
        out[i] = _mm512_permutexvar_epi64(idx, in[i]);
}

static inline void dup_high_half_fp2_4x2x1w_local(fp2_4x2x1w out, const fp2_4x2x1w in)
{
    const __m512i idx = VSET(7, 6, 5, 4, 7, 6, 5, 4);
    int i;

    for (i = 0; i < NWORDS; i++)
        out[i] = _mm512_permutexvar_epi64(idx, in[i]);
}

static void load_affine_p2_pair_packed_local(point2_2x_packed_local *out,
                                             const POINTonE23_affine in[2],
                                             const vec384x z)
{
    __m512i t[SWORDS];
    int i;

    for (i = 0; i < SWORDS; i++)
    {
        t[i] = VSET(in[1].X[1][i], in[1].X[0][i],
                    in[0].X[1][i], in[0].X[0][i],
                    in[1].X[1][i], in[1].X[0][i],
                    in[0].X[1][i], in[0].X[0][i]);
    }
    conv_64to48_fp_8x1w(out->x, t);

    for (i = 0; i < SWORDS; i++)
    {
        t[i] = VSET(in[1].Y[1][i], in[1].Y[0][i],
                    in[0].Y[1][i], in[0].Y[0][i],
                    in[1].Y[1][i], in[1].Y[0][i],
                    in[0].Y[1][i], in[0].Y[0][i]);
    }
    conv_64to48_fp_8x1w(out->y, t);

    for (i = 0; i < SWORDS; i++)
    {
        t[i] = VSET(z[1][i], z[0][i], z[1][i], z[0][i],
                    z[1][i], z[0][i], z[1][i], z[0][i]);
    }
    conv_64to48_fp_8x1w(out->z, t);
}

static void load_affine_p1_pair_packed_local(point2_2x_packed_local *out,
                                             const POINTonE13_affine in[2])
{
    __m512i t[SWORDS];
    int i;

    vec_zero(out, sizeof(*out));
    for (i = 0; i < SWORDS; i++)
    {
        t[i] = VSET(in[1].X[i], in[1].X[i], in[0].X[i], in[0].X[i],
                    in[1].X[i], in[1].X[i], in[0].X[i], in[0].X[i]);
    }
    conv_64to48_fp_8x1w(out->x, t);

    for (i = 0; i < SWORDS; i++)
    {
        t[i] = VSET(in[1].Y[i], in[1].Y[i], in[0].Y[i], in[0].Y[i],
                    in[1].Y[i], in[1].Y[i], in[0].Y[i], in[0].Y[i]);
    }
    conv_64to48_fp_8x1w(out->y, t);
}

static void redc_fp2x2_2x2x2w_local(fp2_2x2x2w r, const fp2x2_2x2x2w a)
{
    redc_fpx2_4x2w(r, a);
}

static void set_fp2_lane_from_vec384_local(fp2_4x2x1w out, int lane, const vec384x v)
{
    uint64_t active[NWORDS];

    conv_u64_mont48_to_active_mpi(active, v[0]);
    set_channel_8x1w(out, active, 2 * lane);
    conv_u64_mont48_to_active_mpi(active, v[1]);
    set_channel_8x1w(out, active, 2 * lane + 1);
}

static void add_fp2x2_2x2x2w_local(fp2x2_2x2x2w r, const fp2x2_2x2x2w a, const fp2x2_2x2x2w b)
{
    add_fpx2_4x2w(r, a, b);
}

static void mul_by_u_plus_1_fp2x2_2x2x2w_local(fp2x2_2x2x2w r, const fp2x2_2x2x2w a)
{
    fp2x2_2x2x2w t0;

    perm_1032(t0, a);
    perm_1032_hl(&t0[NWORDS], &a[NWORDS]);
    asx2_fpx2_4x2w(r, a, t0);
}

static void pack_concat_fp2_4x2x1_to_8x1x1_local(fp2_8x1x1w out,
                                                 const fp2_4x2x1w a,
                                                 const fp2_4x2x1w b)
{
    const __m512i idx_re = _mm512_set_epi64(6, 4, 2, 0, 6, 4, 2, 0);
    const __m512i idx_im = _mm512_set_epi64(7, 5, 3, 1, 7, 5, 3, 1);
    const __mmask8 mask_hi = 0xF0;
    int j;

    for (j = 0; j < NWORDS; j++)
    {
        out[0][j] = _mm512_permutexvar_epi64(idx_re, a[j]);
        out[0][j] = _mm512_mask_blend_epi64(mask_hi, out[0][j], _mm512_permutexvar_epi64(idx_re, b[j]));
        out[1][j] = _mm512_permutexvar_epi64(idx_im, a[j]);
        out[1][j] = _mm512_mask_blend_epi64(mask_hi, out[1][j], _mm512_permutexvar_epi64(idx_im, b[j]));
    }
}

static void unpack_concat_fp2x2_8x1x1_to_4x2x1_local(fp2x2_4x2x1w low,
                                                     fp2x2_4x2x1w high,
                                                     const fp2x2_8x1x1w in)
{
    const __m512i idx_low = _mm512_set_epi64(11, 3, 10, 2, 9, 1, 8, 0);
    const __m512i idx_high = _mm512_set_epi64(15, 7, 14, 6, 13, 5, 12, 4);
    int j;

    for (j = 0; j < 2 * NWORDS; j++)
    {
        low[j] = _mm512_permutex2var_epi64(in[0][j], idx_low, in[1][j]);
        high[j] = _mm512_permutex2var_epi64(in[0][j], idx_high, in[1][j]);
    }
}

static void mul_by_xy00z0_fp12_vec_v1_finish_local(fp2_4x2x1w r0, fp2_2x2x2w r1,
                                                   const fp2x2_4x2x1w tt0, const fp2x2_4x2x1w tt1,
                                                   const fp2x2_4x2x1w tt2, const fp2x2_4x2x1w tt3)
{
    fp2x2_4x2x1w t4, t5;
    fp2x2_2x2x2w s0, s1, s2;
    const __m512i m0 = VSET(1, 0, 3, 2, 7, 6, 5, 4);
    const __m512i m1 = VSET(3, 3, 2, 2, 3, 3, 2, 2);
    const __m512i m2 = VSET(7, 7, 6, 6, 7, 7, 6, 6);

    blend_0x03_dl(t5, tt0, tt1);
    blend_0x33_dl(t4, tt2, tt3);
    perm_var_dl(t4, t4, m0);
    add_fp2x2_4x2x1w(t5, t5, t4);
    redc_fp2x2_4x2x1w(r0, t5);

    perm_1100_dl(t5, tt0);
    perm_var_dl(t4, tt3, m1);
    blend_0x0F_dl(t4, t4, t5);
    conv_dltovl(s0, t4);
    perm_1100_dl(t5, tt1);
    perm_var_dl(t4, tt3, m2);
    blend_0x0F_dl(t5, t5, t4);
    conv_dltovl(s1, t5);
    mul_by_u_plus_1_fp2x2_2x2x2w_local(s2, s1);
    blend_0x0F_vl(s1, s1, s2);
    add_fp2x2_2x2x2w_local(s1, s1, s0);
    redc_fp2x2_2x2x2w_local(r1, s1);
}

// madd-2007-bl formula
void line_add_2x_impl(fp2_4x2x1w l0Y3, fp2_4x2x1w l1, fp2_4x2x1w X3, fp2_4x2x1w Z3, const fp2_4x2x1w X1Y1, const fp2_4x2x1w Z1Y2, const fp2_4x2x1w X2)
{
    fp2_4x2x1w H, J, ZZ, US, V;
    fp2_4x2x1w t0, t1, t2, t3, t4;
    const __m512i m0 = VSET(3, 2, 1, 0, 7, 6, 5, 4);
    const __m512i m1 = VSET(7, 6, 5, 4, 7, 6, 5, 4);

    // X1Y1 = X1 | Y1 at Fp2 layer
    // Z1Y2 = Z1 | Y2 at Fp2 layer
    //   X2 = X2 | X2 at Fp2 layer
    perm_var(t0, Z1Y2, m1);        //                  Z1 |                  Z1
    mul_fp2_4x2x1w(ZZ, t0, Z1Y2);  //           ZZ = Z1^2 |               Y2*Z1
    blend_0x0F(t0, X2, ZZ);        //                  X2 |               Y2*Z1
    perm_var(t1, ZZ, m1);          //                  ZZ |                  ZZ
    mul_fp2_4x2x1w(US, t0, t1);    //           U = X2*ZZ |        S = Y2*Z1*ZZ
    sub_fp2_4x2x1w(H, US, X1Y1);   //            H = U-X1 |                S-Y1
    blend_0x0F(t0, Z1Y2, H);       //                  Z1 |                S-Y1
    add_fp2_4x2x1w(l1, H, t0);     //                Z1+H |   l1 = r = 2*(S-Y1)
    perm_var(t0, H, m0);           //                 ... |                   H
    blend_0x0F(t0, l1, t0);        //                Z1+H |                   H
    sqr_fp2_4x2x1w(t0, t0);        //            (Z1+H)^2 |            HH = H^2
    blend_0x0F(t1, ZZ, t0);        //                  ZZ |                  HH
    ssaa_fp2_4x2x1w(t0, t0, t1);   //         (Z1+H)^2-ZZ |                2*HH
    perm_var(t1, t1, m0);          //                  HH |                 ...
    blend_0x0F(t1, t1, t0);        //                  HH |                2*HH
    ssaa_fp2_4x2x1w(Z3, t0, t1);   // Z3 = (Z1+H)^2-ZZ-HH |            I = 4*HH
    blend_0x0F(t0, H, l1);         //                   H |                   r
    perm_var(t3, Z3, m0);          //                   I |                  Z3
    blend_0x0F(t1, t3, X2);        //                   I |                  X2
    mul_fp2_4x2x1w(J, t0, t1);     //             J = H*I |                r*X2
    perm_var(t1, l1, m0);          //                   r |                 ...
    blend_0x0F(t2, t1, Z1Y2);      //                   r |                  Y2
    blend_0x0F(t0, t1, t3);        //                   r |                  Z3
    mul_fp2_4x2x1w(t0, t0, t2);    //                 r^2 |               Y2*Z3
    perm_var(t2, J, m0);           //                 ... |                   J
    blend_0x0F(t2, t3, t2);        //                   I |                   J
    mul_fp2_4x2x1w(V, X1Y1, t2);   //            V = X1*I |                Y1*J
    perm_var(t3, V, m0);           //                 ... |                   V
    blend_0x0F(t2, t0, t3);        //                 r^2 |                   V
    blend_0x0F(t3, J, t3);         //                   J |                   V
    ssaa_fp2_4x2x1w(t2, t2, t3);   //               r^2-J |                 2*V
    blend_0x0F(t3, t2, V);         //               r^2-J |                Y1*J
    perm_var(t2, t2, m0);          //                 2*V |                 ...
    blend_0x0F(t2, t2, t3);        //                 2*V |                Y1*J
    ssaa_fp2_4x2x1w(X3, t3, t2);   //      X3 = r^2-J-2*V |              2*Y1*J
    blend_0x0F(t3, V, J);          //                   V |                r*X2
    blend_0x0F(t0, X3, t0);        //                  X3 |               Y2*Z3
    sub_fp2_4x2x1w(t0, t3, t0);    //                V-X3 |          r*X2-Y2*Z3
    mul_fp2_4x2x1w(t2, t0, t1);    //             r(V-X3) |                 ...
    blend_0x0F(t0, t2, t0);        //             r(V-X3) |          r*X2-Y2*Z3
    perm_var(t1, X3, m0);          //              2*Y1*J |                 ...
    blend_0x0F(t1, t1, t0);        //              2*Y1*J |          r*X2-Y2*Z3
    ssaa_fp2_4x2x1w(l0Y3, t0, t1); // Y3 = r(V-X3)-2*Y1*J | l0 = 2*(r*X2-Y2*Z3)
}

void line_add_2x(vec384fp6 line[2], POINTonE23 T[2], const POINTonE23 R[2],
                 const POINTonE23_affine Q[2])
{
    fp2_4x2x1w X1Y1, Z1Y2, X2, l0Y3, l1, X3, Z3;
    __m512i t[5][SWORDS];
    int i;

    for (i = 0; i < SWORDS; i++)
    {
        t[0][i] = VSET(R[1].X[1][i], R[1].X[0][i],
                       R[0].X[1][i], R[0].X[0][i],
                       R[1].Y[1][i], R[1].Y[0][i],
                       R[0].Y[1][i], R[0].Y[0][i]);
        t[1][i] = VSET(R[1].Z[1][i], R[1].Z[0][i],
                       R[0].Z[1][i], R[0].Z[0][i],
                       Q[1].Y[1][i], Q[1].Y[0][i],
                       Q[0].Y[1][i], Q[0].Y[0][i]);
        t[2][i] = VSET(Q[1].X[1][i], Q[1].X[0][i],
                       Q[0].X[1][i], Q[0].X[0][i],
                       Q[1].X[1][i], Q[1].X[0][i],
                       Q[0].X[1][i], Q[0].X[0][i]);
    }
    conv_64to48_fp_8x1w(X1Y1, t[0]);
    conv_64to48_fp_8x1w(Z1Y2, t[1]);
    conv_64to48_fp_8x1w(X2, t[2]);

    line_add_2x_impl(l0Y3, l1, X3, Z3, X1Y1, Z1Y2, X2);

    carryp_fp_8x1w_local(l0Y3);
    carryp_fp_8x1w_local(l1);
    carryp_fp_8x1w_local(X3);
    carryp_fp_8x1w_local(Z3);

    conv_48to64_fp_8x1w(t[0], l0Y3);
    conv_48to64_fp_8x1w(t[1], l1);
    conv_48to64_fp_8x1w(t[2], X3);
    conv_48to64_fp_8x1w(t[3], Z3);

    for (i = 0; i < SWORDS; i++)
    {
        line[0][0][0][i] = ((uint64_t *)&t[0][i])[0];
        line[0][0][1][i] = ((uint64_t *)&t[0][i])[1];
        line[1][0][0][i] = ((uint64_t *)&t[0][i])[2];
        line[1][0][1][i] = ((uint64_t *)&t[0][i])[3];

        line[0][1][0][i] = ((uint64_t *)&t[1][i])[0];
        line[0][1][1][i] = ((uint64_t *)&t[1][i])[1];
        line[1][1][0][i] = ((uint64_t *)&t[1][i])[2];
        line[1][1][1][i] = ((uint64_t *)&t[1][i])[3];

        T[0].X[0][i] = ((uint64_t *)&t[2][i])[4];
        T[0].X[1][i] = ((uint64_t *)&t[2][i])[5];
        T[1].X[0][i] = ((uint64_t *)&t[2][i])[6];
        T[1].X[1][i] = ((uint64_t *)&t[2][i])[7];

        T[0].Y[0][i] = ((uint64_t *)&t[0][i])[4];
        T[0].Y[1][i] = ((uint64_t *)&t[0][i])[5];
        T[1].Y[0][i] = ((uint64_t *)&t[0][i])[6];
        T[1].Y[1][i] = ((uint64_t *)&t[0][i])[7];

        T[0].Z[0][i] = ((uint64_t *)&t[3][i])[4];
        T[0].Z[1][i] = ((uint64_t *)&t[3][i])[5];
        T[1].Z[0][i] = ((uint64_t *)&t[3][i])[6];
        T[1].Z[1][i] = ((uint64_t *)&t[3][i])[7];
        line[0][2][0][i] = T[0].Z[0][i];
        line[0][2][1][i] = T[0].Z[1][i];
        line[1][2][0][i] = T[1].Z[0][i];
        line[1][2][1][i] = T[1].Z[1][i];
    }
}
// dbl-2009-alnr formula
// 2-way
void line_dbl_2x_impl(fp2_4x2x1w l0Y3, fp2_4x2x1w l1, fp2_4x2x1w l2, fp2_4x2x1w X3, fp2_4x2x1w Z3, const fp2_4x2x1w X1Y1, const fp2_4x2x1w Z1)
{
    fp2_4x2x1w AB, C, D, E, FZZ;
    fp2_4x2x1w t0, t1, t2, t3, t4, t5;
    const __m512i m0 = VSET(3, 2, 1, 0, 7, 6, 5, 4);
    const __m512i m1 = VSET(3, 2, 1, 0, 3, 2, 1, 0);

    // Y1 | X1 at Fp2 layer
    // Z1 | Z1 at Fp2 layer
    sqr_fp2_4x2x1w(AB, X1Y1);     //             B = Y1^2 |            A = X1^2
    perm_var(t3, X1Y1, m0);       //                   X1 |                  Y1
    blend_0x0F(t0, t3, AB);       //                   X1 |                   A
    add_fp2_4x2x1w(t0, t0, AB);   //                 X1+B |                 A+A
    perm_var(t1, AB, m0);         //                    A |                   B
    blend_0x0F(t2, t0, t1);       //                 X1+B |                   B
    sqr_fp2_4x2x1w(C, t2);        //             (X1+B)^2 |             C = B^2
    blend_0x0F(t2, C, t0);        //             (X1+B)^2 |                  2A
    blend_0x0F(t0, t1, AB);       //                    A |                   A
    ssaa_fp2_4x2x1w(E, t2, t0);   //           (X1+B)^2-A |              E = 3A
    perm_var(t5, C, m0);          //                    C |            (X1+B)^2
    blend_0x0F(t2, t5, X1Y1);     //                    C |                  X1
    ssaa_fp2_4x2x1w(t0, E, t2);   //         (X1+B)^2-A-C |               3A+X1
    blend_0x0F(t2, Z1, E);        //                   Z1 |                   E
    sqr_fp2_4x2x1w(FZZ, t2);      //            ZZ = Z1^2 |             F = E^2
    blend_0x0F(t3, t0, t3);       //         (X1+B)^2-A-C |                  Y1
    blend_0x0F(t2, t0, Z1);       //         (X1+B)^2-A-C |                  Z1
    add_fp2_4x2x1w(D, t3, t2);    // D = 2*((X1+B)^2-A-C) |               Y1+Z1
    perm_var(t0, t0, m0);         //                3A+X1 |                 ...
    blend_0x0F(t0, t0, D);        //                3A+X1 |               Y1+Z1
    sqr_fp2_4x2x1w(t0, t0);       //            (3A+X1)^2 |           (Y1+Z1)^2
    perm_var(t2, FZZ, m0);        //                    F |                  ZZ
    blend_0x0F(t3, t2, t0);       //                    F |           (Y1+Z1)^2
    blend_0x0F(t1, D, t1);        //                    D |                   B
    sub_fp2_4x2x1w(t3, t3, t1);   //                  F-D |         (Y1+Z1)^2-B
    perm_var(t0, t0, m0);         //                  ... |           (3A+X1)^2
    blend_0x0F(t0, t3, t0);       //                  F-D |           (3A+X1)^2
    blend_0x0F(t4, D, AB);        //                    D |                   A
    sub_fp2_4x2x1w(X3, t0, t4);   //            X3 = F-2D |      (3A+X1)^2-X1^2
    perm_var(t3, t3, m0);         //          (Y1+Z1)^2-B |                 ...
    blend_0x0F(t3, t3, C);        //          (Y1+Z1)^2-B |                   C
    blend_0x0F(t4, FZZ, C);       //                   ZZ |                   C
    ssaa_fp2_4x2x1w(Z3, t3, t4);  //  Z3 = (Y1+Z1)^2-B-ZZ |                  2C
    perm_var(t4, Z3, m0);         //                   2C |                 ...
    blend_0x0F(t1, t4, t1);       //                   2C |                   B
    add_fp2_4x2x1w(t1, t1, t1);   //                   4C |                  2B
    add_fp2_4x2x1w(t1, t1, t1);   //                   8C |               4Y1^2
    blend_0x0F(t0, D, X3);        //                    D |      (3A+X1)^2-X1^2
    blend_0x0F(t3, X3, FZZ);      //                   X3 |                   F
    sub_fp2_4x2x1w(t0, t0, t3);   //                 D-X3 | (3A+X1)^2-X1^2-9A^2
    blend_0x0F(t2, t0, t2);       //                 D-X3 |                  ZZ
    perm_var(t3, E, m1);          //                    E |                   E
    mul_fp2_4x2x1w(l1, t2, t3);   //              E(D-X3) |    l1 = 3 X1^2 Z1^2
    blend_0x0F(t0, l1, t0);       //              E(D-X3) | (3A+X1)^2-X1^2-9A^2
    sub_fp2_4x2x1w(l0Y3, t0, t1); //      Y3 = E(D-X3)-8C |    l0 = 6X1^3-4Y1^2
    mul_fp2_4x2x1w(l2, Z3, FZZ);  //          l2 = Z3Z1^2 |                 ...
}

void line_dbl_2x(vec384fp6 line[2], POINTonE23 T[2], const POINTonE23 Q[2])
{
    fp2_4x2x1w X1Y1, Z1, l0Y3, l1, l2, X3, Z3;
    __m512i t[5][SWORDS];
    int i;

    for (i = 0; i < SWORDS; i++)
    {
        t[0][i] = VSET(Q[1].Y[1][i], Q[1].Y[0][i],
                       Q[0].Y[1][i], Q[0].Y[0][i],
                       Q[1].X[1][i], Q[1].X[0][i],
                       Q[0].X[1][i], Q[0].X[0][i]);
        t[1][i] = VSET(Q[1].Z[1][i], Q[1].Z[0][i],
                       Q[0].Z[1][i], Q[0].Z[0][i],
                       Q[1].Z[1][i], Q[1].Z[0][i],
                       Q[0].Z[1][i], Q[0].Z[0][i]);
    }
    conv_64to48_fp_8x1w(X1Y1, t[0]);
    conv_64to48_fp_8x1w(Z1, t[1]);

    line_dbl_2x_impl(l0Y3, l1, l2, X3, Z3, X1Y1, Z1);

    carryp_fp_8x1w_local(l0Y3);
    carryp_fp_8x1w_local(l1);
    carryp_fp_8x1w_local(l2);
    carryp_fp_8x1w_local(X3);
    carryp_fp_8x1w_local(Z3);

    conv_48to64_fp_8x1w(t[0], l0Y3);
    conv_48to64_fp_8x1w(t[1], l1);
    conv_48to64_fp_8x1w(t[2], l2);
    conv_48to64_fp_8x1w(t[3], X3);
    conv_48to64_fp_8x1w(t[4], Z3);

    for (i = 0; i < SWORDS; i++)
    {
        line[0][0][0][i] = ((uint64_t *)&t[0][i])[0];
        line[0][0][1][i] = ((uint64_t *)&t[0][i])[1];
        line[1][0][0][i] = ((uint64_t *)&t[0][i])[2];
        line[1][0][1][i] = ((uint64_t *)&t[0][i])[3];

        line[0][1][0][i] = ((uint64_t *)&t[1][i])[0];
        line[0][1][1][i] = ((uint64_t *)&t[1][i])[1];
        line[1][1][0][i] = ((uint64_t *)&t[1][i])[2];
        line[1][1][1][i] = ((uint64_t *)&t[1][i])[3];

        line[0][2][0][i] = ((uint64_t *)&t[2][i])[4];
        line[0][2][1][i] = ((uint64_t *)&t[2][i])[5];
        line[1][2][0][i] = ((uint64_t *)&t[2][i])[6];
        line[1][2][1][i] = ((uint64_t *)&t[2][i])[7];

        T[0].X[0][i] = ((uint64_t *)&t[3][i])[4];
        T[0].X[1][i] = ((uint64_t *)&t[3][i])[5];
        T[1].X[0][i] = ((uint64_t *)&t[3][i])[6];
        T[1].X[1][i] = ((uint64_t *)&t[3][i])[7];

        T[0].Y[0][i] = ((uint64_t *)&t[0][i])[4];
        T[0].Y[1][i] = ((uint64_t *)&t[0][i])[5];
        T[1].Y[0][i] = ((uint64_t *)&t[0][i])[6];
        T[1].Y[1][i] = ((uint64_t *)&t[0][i])[7];

        T[0].Z[0][i] = ((uint64_t *)&t[4][i])[4];
        T[0].Z[1][i] = ((uint64_t *)&t[4][i])[5];
        T[1].Z[0][i] = ((uint64_t *)&t[4][i])[6];
        T[1].Z[1][i] = ((uint64_t *)&t[4][i])[7];
    }
}

// void mul_fp6x2_2x2x2x1w_2x(fp2x2_4x2x1w r01[2], fp2x2_4x2x1w r2[2],
//                            const fp2_4x2x1w a0, const fp2_4x2x1w a1, const fp2_4x2x1w a2,
//                            const fp2_4x2x1w b0, const fp2_4x2x1w b1, const fp2_4x2x1w b2)
// {
//     fp2_4x2x1w t0, t1, t2, t3, t4, s0, s1, s2;
//     fp2x2_4x2x1w tt0, tt1, tt2, ss0, ss1, ss2;
//     add_fp2_4x2x1w(t0, b1, b2);
//     add_fp2_4x2x1w(s0, a1, a2);
//     add_fp2_4x2x1w(t1, b0, b1);
//     add_fp2_4x2x1w(s1, a0, a1);
//     add_fp2_4x2x1w(t2, b0, b2);
//     add_fp2_4x2x1w(s2, a0, a2);
//     mul_fp2x2_4x2x1w(tt0, a1, b1);
//     mul_fp2x2_4x2x1w(ss0, a0, b0);
//     mul_fp2x2_4x2x1w(tt1, a2, b2);
//     mul_fp2x2_4x2x1w(ss1, s0, t0);
//     mul_fp2x2_4x2x1w(tt2, s1, t1);
//     mul_fp2x2_4x2x1w(ss2, s2, t2);
//     sub_fp2x2_4x2x1w(tt2, tt2, tt0);
//     sub_fp2x2_4x2x1w(ss1, ss1, tt0);
//     sub_fp2x2_4x2x1w(ss2, ss2, tt1);
//     sub_fp2x2_4x2x1w(ss1, ss1, tt1);

// }

void sqr_fp12_2x(vec384fp12 ret[2], const vec384fp12 a[2])
{
    fp2_4x2x1w a0[2], a1[2], s0[2], s1[2], s2[2], t0[2], t1[2], r0, r1;
    fp2_8x1x1w ab0, ab1, ab2, p01, p2;
    fp2x2_8x1x1w tt01, tt2;
    __m512i t[2][SWORDS];
    int i;

    for (i = 0; i < 2; i++)
    {
        int j;
        for (j = 0; j < SWORDS; j++)
        {
            t[0][j] = VSET(a[i][1][2][0][j], a[i][1][2][0][j],
                           a[i][0][2][1][j], a[i][0][2][0][j],
                           a[i][0][1][1][j], a[i][0][1][0][j],
                           a[i][0][0][1][j], a[i][0][0][0][j]);
            t[1][j] = VSET(a[i][1][2][1][j], a[i][1][2][1][j],
                           a[i][1][2][1][j], a[i][1][2][0][j],
                           a[i][1][1][1][j], a[i][1][1][0][j],
                           a[i][1][0][1][j], a[i][1][0][0][j]);
        }
        conv_64to48_fp_8x1w(a0[i], t[0]);
        conv_64to48_fp_8x1w(a1[i], t[1]);
        sqr_fp12_vec_v1_prepare_local(s0[i], s1[i], s2[i], a0[i], a1[i]);
    }

    pack_mul_fp6_sqrx2_8x1x1w_local(ab0, ab1, ab2, s0[0], s1[0], s2[0], s0[1], s1[1], s2[1]);
    mul_fp6x2_4x2x1x1w(tt01, tt2, ab0, ab1, ab2);
    redc_fpx2_8x1w(p01[0], tt01[0]);
    redc_fpx2_8x1w(p01[1], tt01[1]);
    redc_fpx2_8x1w(p2[0], tt2[0]);
    redc_fpx2_8x1w(p2[1], tt2[1]);
    unpack_mul_fp6_sqrx2_to_t_local(t0[0], t1[0], t0[1], t1[1], p01, p2);

    for (i = 0; i < 2; i++)
    {
        __m512i out_t[2][SWORDS];

        sqr_fp12_vec_v1_finish_local(r0, r1, t0[i], t1[i]);
        conv_48to64_fp_8x1w(out_t[0], r0);
        conv_48to64_fp_8x1w(out_t[1], r1);

        for (int j = 0; j < SWORDS; j++)
        {
            ret[i][0][0][0][j] = ((uint64_t *)&out_t[0][j])[0];
            ret[i][0][0][1][j] = ((uint64_t *)&out_t[0][j])[1];
            ret[i][0][1][0][j] = ((uint64_t *)&out_t[0][j])[2];
            ret[i][0][1][1][j] = ((uint64_t *)&out_t[0][j])[3];
            ret[i][0][2][0][j] = ((uint64_t *)&out_t[0][j])[4];
            ret[i][0][2][1][j] = ((uint64_t *)&out_t[0][j])[5];
            ret[i][1][0][0][j] = ((uint64_t *)&out_t[1][j])[0];
            ret[i][1][0][1][j] = ((uint64_t *)&out_t[1][j])[1];
            ret[i][1][1][0][j] = ((uint64_t *)&out_t[1][j])[2];
            ret[i][1][1][1][j] = ((uint64_t *)&out_t[1][j])[3];
            ret[i][1][2][0][j] = ((uint64_t *)&out_t[1][j])[4];
            ret[i][1][2][1][j] = ((uint64_t *)&out_t[1][j])[5];
        }
    }
}

void mul_by_xy00z0_fp12_2x(fp2_4x2x1w r0[2], fp2_2x2x2w r1[2],
                           const fp2_4x2x1w a01[2], const fp2_4x2x1w a2[2],
                           const fp2_4x2x1w b01[2], const fp2_4x2x1w b4[2])
{
    fp2_8x1x1w pa01, pa2, pb01, pb4;
    fp2x2_8x1x1w tt0, tt1, tt2, tt3;
    fp2x2_4x2x1w u0[2], u1[2], u2[2], u3[2];

    pack_concat_fp2_4x2x1_to_8x1x1_local(pa01, a01[0], a01[1]);
    pack_concat_fp2_4x2x1_to_8x1x1_local(pa2, a2[0], a2[1]);
    pack_concat_fp2_4x2x1_to_8x1x1_local(pb01, b01[0], b01[1]);
    pack_concat_fp2_4x2x1_to_8x1x1_local(pb4, b4[0], b4[1]);

    mul_by_xy00z0_fp6x2_4x2x1x1w(tt0, tt1, tt2, tt3, pa01, pa2, pb01, pb4);

    unpack_concat_fp2x2_8x1x1_to_4x2x1_local(u0[0], u0[1], tt0);
    unpack_concat_fp2x2_8x1x1_to_4x2x1_local(u1[0], u1[1], tt1);
    unpack_concat_fp2x2_8x1x1_to_4x2x1_local(u2[0], u2[1], tt2);
    unpack_concat_fp2x2_8x1x1_to_4x2x1_local(u3[0], u3[1], tt3);

    mul_by_xy00z0_fp12_vec_v1_finish_local(r0[0], r1[0], u0[0], u1[0], u2[0], u3[0]);
    mul_by_xy00z0_fp12_vec_v1_finish_local(r0[1], r1[1], u0[1], u1[1], u2[1], u3[1]);
}

static void line_by_Px2_pair_local(vec384fp6 line[2], const POINTonE13_affine Px2[2])
{
    fp2_4x2x1w l12, pxy;
    __m512i t[SWORDS];
    int i;

    for (i = 0; i < SWORDS; i++)
    {
        t[i] = VSET(Px2[1].Y[i], Px2[1].Y[i],
                    Px2[1].X[i], Px2[1].X[i],
                    Px2[0].Y[i], Px2[0].Y[i],
                    Px2[0].X[i], Px2[0].X[i]);
    }
    conv_64to48_fp_8x1w(pxy, t);

    for (i = 0; i < SWORDS; i++)
    {
        t[i] = VSET(line[1][2][1][i], line[1][2][0][i],
                    line[1][1][1][i], line[1][1][0][i],
                    line[0][2][1][i], line[0][2][0][i],
                    line[0][1][1][i], line[0][1][0][i]);
    }
    conv_64to48_fp_8x1w(l12, t);
    line_by_Px2_4x2x1w(l12, l12, pxy);
    carryp_fp_8x1w_local(l12);
    conv_48to64_fp_8x1w(t, l12);
    for (i = 0; i < SWORDS; i++)
    {
        line[0][1][0][i] = ((uint64_t *)&t[i])[0];
        line[0][1][1][i] = ((uint64_t *)&t[i])[1];
        line[0][2][0][i] = ((uint64_t *)&t[i])[2];
        line[0][2][1][i] = ((uint64_t *)&t[i])[3];
        line[1][1][0][i] = ((uint64_t *)&t[i])[4];
        line[1][1][1][i] = ((uint64_t *)&t[i])[5];
        line[1][2][0][i] = ((uint64_t *)&t[i])[6];
        line[1][2][1][i] = ((uint64_t *)&t[i])[7];
    }
}

static void pack_line_mul_inputs_packed_2x_local(fp2_4x2x1w b01[2], fp2_4x2x1w b4[2],
                                                 const linefp6_2x_packed_local *line)
{
    __m512i l0[SWORDS], l1[SWORDS], l2[SWORDS], t[SWORDS];
    int lane, j;

    conv_48to64_fp_8x1w(l0, line->l0);
    conv_48to64_fp_8x1w(l1, line->l1);
    conv_48to64_fp_8x1w(l2, line->l2);

    for (lane = 0; lane < 2; lane++)
    {
        const int c0 = 2 * lane;
        const int c1 = c0 + 1;

        for (j = 0; j < SWORDS; j++)
        {
            t[j] = VSET(((uint64_t *)&l1[j])[c1], ((uint64_t *)&l1[j])[c0],
                        ((uint64_t *)&l0[j])[c1], ((uint64_t *)&l0[j])[c0],
                        ((uint64_t *)&l1[j])[c1], ((uint64_t *)&l1[j])[c0],
                        ((uint64_t *)&l0[j])[c1], ((uint64_t *)&l0[j])[c0]);
        }
        conv_64to48_fp_8x1w(b01[lane], t);

        for (j = 0; j < SWORDS; j++)
        {
            t[j] = VSET(((uint64_t *)&l2[j])[c1], ((uint64_t *)&l2[j])[c0],
                        ((uint64_t *)&l2[j])[c1], ((uint64_t *)&l2[j])[c0],
                        ((uint64_t *)&l2[j])[c1], ((uint64_t *)&l2[j])[c0],
                        ((uint64_t *)&l2[j])[c1], ((uint64_t *)&l2[j])[c0]);
        }
        conv_64to48_fp_8x1w(b4[lane], t);
    }
}

static void line_by_Px2_pair_packed_local(linefp6_2x_packed_local *line,
                                          const point2_2x_packed_local *Px2)
{
    fp2_4x2x1w l12, pxy;
    __m512i l1[SWORDS], l2[SWORDS], px[SWORDS], py[SWORDS], t[SWORDS];
    int j;

    conv_48to64_fp_8x1w(l1, line->l1);
    conv_48to64_fp_8x1w(l2, line->l2);
    conv_48to64_fp_8x1w(px, Px2->x);
    conv_48to64_fp_8x1w(py, Px2->y);

    for (j = 0; j < SWORDS; j++)
    {
        t[j] = VSET(((uint64_t *)&l2[j])[3], ((uint64_t *)&l2[j])[2],
                    ((uint64_t *)&l1[j])[3], ((uint64_t *)&l1[j])[2],
                    ((uint64_t *)&l2[j])[1], ((uint64_t *)&l2[j])[0],
                    ((uint64_t *)&l1[j])[1], ((uint64_t *)&l1[j])[0]);
    }
    conv_64to48_fp_8x1w(l12, t);

    for (j = 0; j < SWORDS; j++)
    {
        t[j] = VSET(((uint64_t *)&py[j])[3], ((uint64_t *)&py[j])[2],
                    ((uint64_t *)&px[j])[3], ((uint64_t *)&px[j])[2],
                    ((uint64_t *)&py[j])[1], ((uint64_t *)&py[j])[0],
                    ((uint64_t *)&px[j])[1], ((uint64_t *)&px[j])[0]);
    }
    conv_64to48_fp_8x1w(pxy, t);
    line_by_Px2_4x2x1w(l12, l12, pxy);
    carryp_fp_8x1w_local(l12);
    conv_48to64_fp_8x1w(l1, l12);

    for (j = 0; j < SWORDS; j++)
    {
        t[j] = VSET(((uint64_t *)&l1[j])[5], ((uint64_t *)&l1[j])[4],
                    ((uint64_t *)&l1[j])[1], ((uint64_t *)&l1[j])[0],
                    ((uint64_t *)&l1[j])[5], ((uint64_t *)&l1[j])[4],
                    ((uint64_t *)&l1[j])[1], ((uint64_t *)&l1[j])[0]);
    }
    conv_64to48_fp_8x1w(line->l1, t);

    for (j = 0; j < SWORDS; j++)
    {
        t[j] = VSET(((uint64_t *)&l1[j])[7], ((uint64_t *)&l1[j])[6],
                    ((uint64_t *)&l1[j])[3], ((uint64_t *)&l1[j])[2],
                    ((uint64_t *)&l1[j])[7], ((uint64_t *)&l1[j])[6],
                    ((uint64_t *)&l1[j])[3], ((uint64_t *)&l1[j])[2]);
    }
    conv_64to48_fp_8x1w(line->l2, t);
}

static void line_add_2x_packed_local(linefp6_2x_packed_local *line,
                                     point2_2x_packed_local *T,
                                     const point2_2x_packed_local *Q)
{
    fp2_4x2x1w X1Y1, Z1Y2, X2, l0Y3, l1, X3, Z3;

    blend_0x0F(X1Y1, T->x, T->y);
    blend_0x0F(Z1Y2, T->z, Q->y);
    vec_copy(X2, Q->x, sizeof(X2));

    line_add_2x_impl(l0Y3, l1, X3, Z3, X1Y1, Z1Y2, X2);
    carryp_fp_8x1w_local(l0Y3);
    carryp_fp_8x1w_local(l1);
    carryp_fp_8x1w_local(X3);
    carryp_fp_8x1w_local(Z3);

    dup_low_half_fp2_4x2x1w_local(line->l0, l0Y3);
    dup_low_half_fp2_4x2x1w_local(line->l1, l1);
    dup_high_half_fp2_4x2x1w_local(T->x, X3);
    dup_high_half_fp2_4x2x1w_local(T->y, l0Y3);
    dup_high_half_fp2_4x2x1w_local(T->z, Z3);
    vec_copy(line->l2, T->z, sizeof(line->l2));
}

static void line_dbl_2x_packed_local(linefp6_2x_packed_local *line,
                                     point2_2x_packed_local *T)
{
    fp2_4x2x1w X1Y1, Z1, l0Y3, l1, l2, X3, Z3;

    blend_0x0F(X1Y1, T->y, T->x);
    vec_copy(Z1, T->z, sizeof(Z1));

    line_dbl_2x_impl(l0Y3, l1, l2, X3, Z3, X1Y1, Z1);
    carryp_fp_8x1w_local(l0Y3);
    carryp_fp_8x1w_local(l1);
    carryp_fp_8x1w_local(l2);
    carryp_fp_8x1w_local(X3);
    carryp_fp_8x1w_local(Z3);

    dup_low_half_fp2_4x2x1w_local(line->l0, l0Y3);
    dup_low_half_fp2_4x2x1w_local(line->l1, l1);
    dup_high_half_fp2_4x2x1w_local(line->l2, l2);
    dup_high_half_fp2_4x2x1w_local(T->x, X3);
    dup_high_half_fp2_4x2x1w_local(T->y, l0Y3);
    dup_high_half_fp2_4x2x1w_local(T->z, Z3);
}

static void pack_mul_by_xy00z0_inputs_2x_local(fp2_4x2x1w a01[2], fp2_4x2x1w a2[2],
                                               fp2_4x2x1w b01[2], fp2_4x2x1w b4[2],
                                               const vec384fp12 acc[2], const vec384fp6 line[2])
{
    __m512i t[SWORDS];
    int i, j;

    for (i = 0; i < 2; i++)
    {
        for (j = 0; j < SWORDS; j++)
        {
            t[j] = VSET(acc[i][1][1][1][j], acc[i][1][1][0][j],
                        acc[i][1][0][1][j], acc[i][1][0][0][j],
                        acc[i][0][1][1][j], acc[i][0][1][0][j],
                        acc[i][0][0][1][j], acc[i][0][0][0][j]);
        }
        conv_64to48_fp_8x1w(a01[i], t);

        for (j = 0; j < SWORDS; j++)
        {
            t[j] = VSET(acc[i][1][2][1][j], acc[i][1][2][0][j],
                        acc[i][1][2][1][j], acc[i][1][2][0][j],
                        acc[i][0][2][1][j], acc[i][0][2][0][j],
                        acc[i][0][2][1][j], acc[i][0][2][0][j]);
        }
        conv_64to48_fp_8x1w(a2[i], t);

        for (j = 0; j < SWORDS; j++)
        {
            t[j] = VSET(line[i][1][1][j], line[i][1][0][j],
                        line[i][0][1][j], line[i][0][0][j],
                        line[i][1][1][j], line[i][1][0][j],
                        line[i][0][1][j], line[i][0][0][j]);
        }
        conv_64to48_fp_8x1w(b01[i], t);

        for (j = 0; j < SWORDS; j++)
        {
            t[j] = VSET(line[i][2][1][j], line[i][2][0][j],
                        line[i][2][1][j], line[i][2][0][j],
                        line[i][2][1][j], line[i][2][0][j],
                        line[i][2][1][j], line[i][2][0][j]);
        }
        conv_64to48_fp_8x1w(b4[i], t);
    }
}

static void unpack_mul_by_xy00z0_outputs_2x_local(vec384fp12 ret[2],
                                                  const fp2_4x2x1w r0[2],
                                                  const fp2_2x2x2w r1[2])
{
    __m512i t0[SWORDS], t1[VWORDS];
    int i, j;

    for (i = 0; i < 2; i++)
    {
        conv_48to64_fp_8x1w(t0, r0[i]);
        // carryp_fp_4x2w(r1[i]);
        conv_48to64_fp_4x2w(t1, r1[i]);

        for (j = 0; j < SWORDS; j++)
        {
            ret[i][0][2][0][j] = ((uint64_t *)&t0[j])[0];
            ret[i][0][2][1][j] = ((uint64_t *)&t0[j])[1];
            ret[i][0][1][0][j] = ((uint64_t *)&t0[j])[2];
            ret[i][0][1][1][j] = ((uint64_t *)&t0[j])[3];
            ret[i][1][0][0][j] = ((uint64_t *)&t0[j])[4];
            ret[i][1][0][1][j] = ((uint64_t *)&t0[j])[5];
            ret[i][1][1][0][j] = ((uint64_t *)&t0[j])[6];
            ret[i][1][1][1][j] = ((uint64_t *)&t0[j])[7];
        }

        for (j = 0; j < SWORDS / 2; j++)
        {
            ret[i][0][0][0][j] = ((uint64_t *)&t1[j])[0];
            ret[i][0][0][0][j + SWORDS / 2] = ((uint64_t *)&t1[j])[1];
            ret[i][0][0][1][j] = ((uint64_t *)&t1[j])[2];
            ret[i][0][0][1][j + SWORDS / 2] = ((uint64_t *)&t1[j])[3];
            ret[i][1][2][0][j] = ((uint64_t *)&t1[j])[4];
            ret[i][1][2][0][j + SWORDS / 2] = ((uint64_t *)&t1[j])[5];
            ret[i][1][2][1][j] = ((uint64_t *)&t1[j])[6];
            ret[i][1][2][1][j + SWORDS / 2] = ((uint64_t *)&t1[j])[7];
        }
    }
}

void fp12_mul_by_line_2x(blst_fp12 ret[2], const blst_fp12 a[2],
                         const vec384fp6 line[2])
{
    fp2_4x2x1w a01[2], a2[2], b01[2], b4[2];
    fp2_4x2x1w r0[2];
    fp2_2x2x2w r1[2];
    vec384fp12 in_v[2], out_v[2];

    memcpy(in_v, a, sizeof(in_v));
    pack_mul_by_xy00z0_inputs_2x_local(a01, a2, b01, b4, in_v, line);
    mul_by_xy00z0_fp12_2x(r0, r1, a01, a2, b01, b4);
    unpack_mul_by_xy00z0_outputs_2x_local(out_v, r0, r1);
    memcpy(ret, out_v, sizeof(out_v));
}

static void sparse_acc_to_sqr_inputs_local(fp2_4x2x1w a0, fp2_4x2x1w a1,
                                           const fp2_4x2x1w r0, const fp2_2x2x2w r1)
{
    fp2_4x2x1w t0, t1;
    const __m512i m2 = VSET(3, 2, 1, 0, 7, 6, 5, 4);
    const __m512i m5 = VSET(0, 0, 1, 0, 3, 2, 0, 0);
    const __m512i m6 = VSET(4, 4, 0, 0, 0, 0, 2, 0);
    const __m512i m7 = VSET(5, 5, 0, 0, 0, 0, 3, 1);
    const __m512i m8 = VSET(6, 6, 6, 4, 0, 0, 0, 0);
    const __m512i m9 = VSET(7, 7, 7, 5, 0, 0, 0, 0);
    int i;

    perm_var(a0, r0, m5);
    perm_var(a1, r0, m2);
    for (i = 0; i < VWORDS; i++)
    {
        t0[i] = VPERMV(m6, r1[i]);
        t0[i + VWORDS] = VPERMV(m7, r1[i]);
        t1[i] = VPERMV(m8, r1[i]);
        t1[i + VWORDS] = VPERMV(m9, r1[i]);
    }
    blend_0xC3(a0, a0, t0);
    blend_0x0F(a1, t1, a1);
}

static void dense_acc_to_mul_inputs_local(fp2_4x2x1w a01, fp2_4x2x1w a2,
                                          const fp2_4x2x1w r0, const fp2_4x2x1w r1)
{
    fp2_4x2x1w t0, t1;
    const __m512i m2 = VSET(3, 2, 1, 0, 7, 6, 5, 4);
    const __m512i m10 = VSET(5, 4, 5, 4, 5, 4, 5, 4);

    perm_var(a01, r1, m2);
    blend_0x0F(a01, a01, r0);
    perm_var(t0, r0, m10);
    perm_var(t1, r1, m10);
    blend_0x0F(a2, t1, t0);
}

static void sparse_acc_to_mul_inputs_local(fp2_4x2x1w a01, fp2_4x2x1w a2,
                                           const fp2_4x2x1w r0, const fp2_2x2x2w r1)
{
    const __m512i idx_a01_lo_even = VSET(0, 0, 0, 0, 0, 0, 2, 0);
    const __m512i idx_a01_lo_odd = VSET(0, 0, 0, 0, 0, 0, 3, 1);
    const __m512i idx_a2_lo = VSET(0, 0, 0, 0, 1, 0, 1, 0);
    const __m512i idx_a2_hi_even = VSET(6, 4, 6, 4, 0, 0, 0, 0);
    const __m512i idx_a2_hi_odd = VSET(7, 5, 7, 5, 0, 0, 0, 0);
    int i;

    for (i = 0; i < VWORDS; i++)
    {
        a01[i] = VPERMV(idx_a01_lo_even, r1[i]);
        a01[i] = _mm512_mask_blend_epi64(0xFC, a01[i], r0[i]);
        a01[i + VWORDS] = VPERMV(idx_a01_lo_odd, r1[i]);
        a01[i + VWORDS] = _mm512_mask_blend_epi64(0xFC, a01[i + VWORDS], r0[i + VWORDS]);

        a2[i] = VPERMV(idx_a2_lo, r0[i]);
        a2[i] = _mm512_mask_blend_epi64(0xF0, a2[i], VPERMV(idx_a2_hi_even, r1[i]));
        a2[i + VWORDS] = VPERMV(idx_a2_lo, r0[i + VWORDS]);
        a2[i + VWORDS] = _mm512_mask_blend_epi64(0xF0, a2[i + VWORDS], VPERMV(idx_a2_hi_odd, r1[i]));
    }
}

static void sqr_sparse_fp12_2x_to_dense_local(fp2_4x2x1w r0[2], fp2_4x2x1w r1[2],
                                              const fp2_4x2x1w a_r0[2], const fp2_2x2x2w a_r1[2])
{
    fp2_4x2x1w a0[2], a1[2], s0[2], s1[2], s2[2], t0[2], t1[2];
    fp2_8x1x1w ab0, ab1, ab2, p01, p2;
    fp2x2_8x1x1w tt01, tt2;
    int i;

    for (i = 0; i < 2; i++)
    {
        sparse_acc_to_sqr_inputs_local(a0[i], a1[i], a_r0[i], a_r1[i]);
        sqr_fp12_vec_v1_prepare_local(s0[i], s1[i], s2[i], a0[i], a1[i]);
    }

    pack_mul_fp6_sqrx2_8x1x1w_local(ab0, ab1, ab2, s0[0], s1[0], s2[0], s0[1], s1[1], s2[1]);
    mul_fp6x2_4x2x1x1w(tt01, tt2, ab0, ab1, ab2);
    redc_fpx2_8x1w(p01[0], tt01[0]);
    redc_fpx2_8x1w(p01[1], tt01[1]);
    redc_fpx2_8x1w(p2[0], tt2[0]);
    redc_fpx2_8x1w(p2[1], tt2[1]);
    unpack_mul_fp6_sqrx2_to_t_local(t0[0], t1[0], t0[1], t1[1], p01, p2);

    for (i = 0; i < 2; i++)
        sqr_fp12_vec_v1_finish_local(r0[i], r1[i], t0[i], t1[i]);
}

static void pack_line_mul_inputs_2x_local(fp2_4x2x1w b01[2], fp2_4x2x1w b4[2],
                                          const vec384fp6 line[2])
{
    __m512i t[SWORDS];
    int i, j;

    for (i = 0; i < 2; i++)
    {
        for (j = 0; j < SWORDS; j++)
        {
            t[j] = VSET(line[i][1][1][j], line[i][1][0][j],
                        line[i][0][1][j], line[i][0][0][j],
                        line[i][1][1][j], line[i][1][0][j],
                        line[i][0][1][j], line[i][0][0][j]);
        }
        conv_64to48_fp_8x1w(b01[i], t);

        for (j = 0; j < SWORDS; j++)
        {
            t[j] = VSET(line[i][2][1][j], line[i][2][0][j],
                        line[i][2][1][j], line[i][2][0][j],
                        line[i][2][1][j], line[i][2][0][j],
                        line[i][2][1][j], line[i][2][0][j]);
        }
        conv_64to48_fp_8x1w(b4[i], t);
    }
}

static void line_sparse_to_sparse_acc_2x_local(fp2_4x2x1w r0[2], fp2_2x2x2w r1[2],
                                               const linefp6_2x_packed_local *line)
{
    int i, j;

    for (i = 0; i < 2; i++)
    {
        const int c0 = 2 * i;
        const int c1 = c0 + 1;

        for (j = 0; j < NWORDS; j++)
        {
            uint64_t *dst = (uint64_t *)&r0[i][j];
            uint64_t *s1 = (uint64_t *)&line->l1[j];
            uint64_t *s2 = (uint64_t *)&line->l2[j];

            dst[0] = 0;
            dst[1] = 0;
            dst[2] = s1[c0];
            dst[3] = s1[c1];
            dst[4] = 0;
            dst[5] = 0;
            dst[6] = s2[c0];
            dst[7] = s2[c1];
        }

        for (j = 0; j < VWORDS; j++)
        {
            uint64_t *dst = (uint64_t *)&r1[i][j];
            uint64_t *lo = (uint64_t *)&line->l0[j];
            uint64_t *hi = (uint64_t *)&line->l0[j + VWORDS];

            dst[0] = lo[c0];
            dst[1] = hi[c0];
            dst[2] = lo[c1];
            dst[3] = hi[c1];
            dst[4] = 0;
            dst[5] = 0;
            dst[6] = 0;
            dst[7] = 0;
        }
    }
}

static void sparse_mul_by_line_fp12_2x_local(fp2_4x2x1w r0[2], fp2_2x2x2w r1[2],
                                             const linefp6_2x_packed_local *line)
{
    fp2_4x2x1w a01[2], a2[2], b01[2], b4[2];
    int i;

    for (i = 0; i < 2; i++)
        sparse_acc_to_mul_inputs_local(a01[i], a2[i], r0[i], r1[i]);
    pack_line_mul_inputs_packed_2x_local(b01, b4, line);
    mul_by_xy00z0_fp12_2x(r0, r1, a01, a2, b01, b4);
}

static void add_n_dbl_n_2x_local(fp2_4x2x1w mr0[2], fp2_2x2x2w mr1[2],
                                 point2_2x_packed_local *T,
                                 const point2_2x_packed_local *Q,
                                 const point2_2x_packed_local *Px2, size_t k)
{
    linefp6_2x_packed_local line;
    fp2_4x2x1w sr0[2], sr1[2], a01[2], a2[2], b01[2], b4[2];
    int i;

    line_add_2x_packed_local(&line, T, Q);
    line_by_Px2_pair_packed_local(&line, Px2);
    sparse_mul_by_line_fp12_2x_local(mr0, mr1, &line);
    if (k == 0)
        return;

    while (k--)
    {
        sqr_sparse_fp12_2x_to_dense_local(sr0, sr1, mr0, mr1);
        line_dbl_2x_packed_local(&line, T);
        line_by_Px2_pair_packed_local(&line, Px2);
        pack_line_mul_inputs_packed_2x_local(b01, b4, &line);
        for (i = 0; i < 2; i++)
            dense_acc_to_mul_inputs_local(a01[i], a2[i], sr0[i], sr1[i]);
        mul_by_xy00z0_fp12_2x(mr0, mr1, a01, a2, b01, b4);
    }
}

typedef struct
{
    point2_2x_packed_local T;
    point2_2x_packed_local Q;
    point2_2x_packed_local Px2;
} miller_batch2_state;

static void miller_batch2_state_init(miller_batch2_state *st,
                                     const POINTonE23_affine Q[2],
                                     const POINTonE13_affine P[2])
{
    POINTonE13_affine Px2_aff[2];
    vec384x one_fp2;
    int i;

    vec_copy(one_fp2, BLS12_381_Rx.p2, sizeof(one_fp2));
    for (i = 0; i < 2; i++)
    {
        vec384 x2, y2;

        add_fp(x2, P[i].X, P[i].X);
        neg_fp(x2, x2);
        add_fp(y2, P[i].Y, P[i].Y);
        vec_copy(Px2_aff[i].X, x2, sizeof(x2));
        vec_copy(Px2_aff[i].Y, y2, sizeof(y2));
    }

    load_affine_p2_pair_packed_local(&st->Q, Q, one_fp2);
    vec_copy(st->T.x, st->Q.x, sizeof(st->T.x));
    vec_copy(st->T.y, st->Q.y, sizeof(st->T.y));
    vec_copy(st->T.z, st->Q.z, sizeof(st->T.z));
    load_affine_p1_pair_packed_local(&st->Px2, Px2_aff);
}

static void dense_mul_by_line_fp12_2x_local(fp2_4x2x1w r0[2], fp2_2x2x2w r1[2],
                                            const fp2_4x2x1w a_r0[2],
                                            const fp2_4x2x1w a_r1[2],
                                            const linefp6_2x_packed_local *line)
{
    fp2_4x2x1w a01[2], a2[2], b01[2], b4[2];
    int i;

    pack_line_mul_inputs_packed_2x_local(b01, b4, line);
    for (i = 0; i < 2; i++)
        dense_acc_to_mul_inputs_local(a01[i], a2[i], a_r0[i], a_r1[i]);
    mul_by_xy00z0_fp12_2x(r0, r1, a01, a2, b01, b4);
}

static void miller_batch2_initial_line_mul(fp2_4x2x1w mr0[2], fp2_2x2x2w mr1[2],
                                           miller_batch2_state *st, int first)
{
    linefp6_2x_packed_local line;

    line_dbl_2x_packed_local(&line, &st->T);
    line_by_Px2_pair_packed_local(&line, &st->Px2);
    if (first)
        line_sparse_to_sparse_acc_2x_local(mr0, mr1, &line);
    else
        sparse_mul_by_line_fp12_2x_local(mr0, mr1, &line);
}

static void miller_batch2_line_add_mul(fp2_4x2x1w mr0[2], fp2_2x2x2w mr1[2],
                                       miller_batch2_state *st)
{
    linefp6_2x_packed_local line;

    line_add_2x_packed_local(&line, &st->T, &st->Q);
    line_by_Px2_pair_packed_local(&line, &st->Px2);
    sparse_mul_by_line_fp12_2x_local(mr0, mr1, &line);
}

static void miller_batch2_line_dbl_mul_sparse(fp2_4x2x1w mr0[2],
                                              fp2_2x2x2w mr1[2],
                                              miller_batch2_state *st)
{
    linefp6_2x_packed_local line;

    line_dbl_2x_packed_local(&line, &st->T);
    line_by_Px2_pair_packed_local(&line, &st->Px2);
    sparse_mul_by_line_fp12_2x_local(mr0, mr1, &line);
}

static void miller_batch2_line_dbl_mul_dense(fp2_4x2x1w mr0[2],
                                             fp2_2x2x2w mr1[2],
                                             const fp2_4x2x1w sr0[2],
                                             const fp2_4x2x1w sr1[2],
                                             miller_batch2_state *st)
{
    linefp6_2x_packed_local line;

    line_dbl_2x_packed_local(&line, &st->T);
    line_by_Px2_pair_packed_local(&line, &st->Px2);
    dense_mul_by_line_fp12_2x_local(mr0, mr1, sr0, sr1, &line);
}

void miller_loop_batch2xn_vec(vec384fp12 ret, const POINTonE23_affine Q[],
                              const POINTonE13_affine P[], size_t groups)
{
    if (groups == 0)
    {
        vec_copy(ret, BLS12_381_Rx.p12, sizeof(vec384fp12));
        return;
    }

    enum { MILLER_BATCH2_MAX_GROUPS = 8 };
    miller_batch2_state st[MILLER_BATCH2_MAX_GROUPS];
    fp2_4x2x1w mr0[2], sr0[2], sr1[2];
    fp2_2x2x2w mr1[2];
    vec384fp12 lanes[2], block_prod, out;
    size_t g0 = 0;
    int n, k;
    int out_set = 0;
    static const size_t ks[5] = {2, 3, 9, 32, 16};

    while (g0 < groups)
    {
        size_t m = groups - g0;
        size_t g;

        if (m > MILLER_BATCH2_MAX_GROUPS)
            m = MILLER_BATCH2_MAX_GROUPS;

        for (g = 0; g < m; g++)
            miller_batch2_state_init(&st[g], Q + (g0 + g) * 2, P + (g0 + g) * 2);

        for (g = 0; g < m; g++)
            miller_batch2_initial_line_mul(mr0, mr1, &st[g], g == 0);

        for (n = 0; n < 5; n++)
        {
            for (g = 0; g < m; g++)
                miller_batch2_line_add_mul(mr0, mr1, &st[g]);

            for (k = 0; k < (int)ks[n]; k++)
            {
                sqr_sparse_fp12_2x_to_dense_local(sr0, sr1, mr0, mr1);
                miller_batch2_line_dbl_mul_dense(mr0, mr1, sr0, sr1, &st[0]);
                for (g = 1; g < m; g++)
                    miller_batch2_line_dbl_mul_sparse(mr0, mr1, &st[g]);
            }
        }

        unpack_mul_by_xy00z0_outputs_2x_local(lanes, mr0, mr1);
        conjugate_fp12(lanes[0]);
        conjugate_fp12(lanes[1]);
        mul_fp12_vector(block_prod, lanes[0], lanes[1]);

        if (!out_set)
        {
            vec_copy(out, block_prod, sizeof(out));
            out_set = 1;
        }
        else
            mul_fp12_vector(out, out, block_prod);

        g0 += m;
    }

    vec_copy(ret, out, sizeof(out));
}

void miller_loop_2x_unmerged(vec384fp12 ret[2], const POINTonE23_affine Q[2],
                             const POINTonE13_affine P[2])
{
    point2_2x_packed_local T, Qp, Px2;
    POINTonE13_affine Px2_aff[2];
    linefp6_2x_packed_local line;
    vec384x one_fp2;
    fp2_4x2x1w mr0[2];
    fp2_2x2x2w mr1[2];
    int i;
    static const size_t ks[5] = {2, 3, 9, 32, 16};

    vec_copy(one_fp2, BLS12_381_Rx.p2, sizeof(one_fp2));

    for (i = 0; i < 2; i++)
    {
        vec384 x2, y2;

        add_fp(x2, P[i].X, P[i].X);
        neg_fp(x2, x2);
        add_fp(y2, P[i].Y, P[i].Y);
        vec_copy(Px2_aff[i].X, x2, sizeof(x2));
        vec_copy(Px2_aff[i].Y, y2, sizeof(y2));
    }

    load_affine_p2_pair_packed_local(&Qp, Q, one_fp2);
    vec_copy(T.x, Qp.x, sizeof(T.x));
    vec_copy(T.y, Qp.y, sizeof(T.y));
    vec_copy(T.z, Qp.z, sizeof(T.z));
    load_affine_p1_pair_packed_local(&Px2, Px2_aff);

    line_dbl_2x_packed_local(&line, &T);
    line_by_Px2_pair_packed_local(&line, &Px2);
    line_sparse_to_sparse_acc_2x_local(mr0, mr1, &line);

    for (i = 0; i < 5; i++)
        add_n_dbl_n_2x_local(mr0, mr1, &T, &Qp, &Px2, ks[i]);

    unpack_mul_by_xy00z0_outputs_2x_local(ret, mr0, mr1);
}

void miller_loop_2x(vec384fp12 ret, const POINTonE23_affine Q[2],
                    const POINTonE13_affine P[2])
{
    vec384fp12 out[2], p01;

    miller_loop_2x_unmerged(out, Q, P);
    conjugate_fp12(out[0]);
    conjugate_fp12(out[1]);
    mul_fp12_vector(p01, out[0], out[1]);
    vec_copy(ret, p01, sizeof(vec384fp12));
}
