#include "fp12_avx.h"
#include "batch_avx.h"

typedef struct
{
    fp2_4x2x1w c[3];
} fp6_4x2x1w_local;

typedef struct
{
    fp6_4x2x1w_local c0;
    fp6_4x2x1w_local c1;
} fp12_4x2x1w_local;

typedef struct
{
    fp2x2_4x2x1w c[3];
} fp6x2_4x2x1w_lazy_local;

typedef struct
{
    fp2_4x2x1w X;
    fp2_4x2x1w Y;
    fp2_4x2x1w Z;
} point_e2_jac_4x2x1w_local;

typedef struct
{
    fp2_4x2x1w X;
    fp2_4x2x1w Y;
} point_e2_affine_4x2x1w_local;

typedef struct
{
    fp_4x2w X;
    fp_4x2w Y;
} point_e1_affine_4x2w_local;

static inline void fp_zero_4x2w_local(fp_4x2w r)
{
    vec_zero(r, sizeof(fp_4x2w));
}

static inline void fp_copy_4x2w_local(fp_4x2w r, const fp_4x2w a)
{
    vec_copy(r, a, sizeof(fp_4x2w));
}

static inline void fp_load_lane_from_vec384_4x2w_local(fp_4x2w out, const vec384 in, int lane)
{
    uint64_t active[NWORDS];

    conv_u64_mont48_to_active_mpi(active, in);
    set_channel_4x2w(out, active, 2 * lane);
}

static inline void fp_store_lane_to_vec384_4x2w_local(vec384 out, const fp_4x2w in, int lane)
{
    uint64_t active[NWORDS];

    get_channel_4x2w(active, in, 2 * lane);
    conv_active_to_u64_mont48_mpi(out, active);
}

static inline void fp_broadcast_lane_4x2w_local(fp_4x2w out, const fp_4x2w in, int lane)
{
    uint64_t active[NWORDS];
    int i;

    get_channel_4x2w(active, in, 2 * lane);
    for (i = 0; i < 4; i++)
        set_channel_4x2w(out, active, 2 * i);
}

static inline void fp_neg_4x2w_local(fp_4x2w r, const fp_4x2w a)
{
    fp_4x2w zero;

    fp_zero_4x2w_local(zero);
    sub_fp_4x2w(r, zero, a);
}

static inline void fp2_zero_4x2x1w_local(fp2_4x2x1w r)
{
    vec_zero(r, sizeof(fp2_4x2x1w));
}

static inline void fp2_copy_4x2x1w_local(fp2_4x2x1w r, const fp2_4x2x1w a)
{
    vec_copy(r, a, sizeof(fp2_4x2x1w));
}

static inline void fp2_set_one_alllanes_4x2x1w_local(fp2_4x2x1w r)
{
    static const uint64_t one48[NWORDS] = {ONE_MONT_P_R48};
    int i;

    for (i = 0; i < NWORDS; i++)
    {
        __m512i even = _mm512_set1_epi64((long long)one48[i]);
        r[i] = _mm512_mask_set1_epi64(even, 0xAA, 0);
    }
}

static inline void fp2_split_4x2x1_to_fp_4x2_local(fp_4x2w re, fp_4x2w im, const fp2_4x2x1w a)
{
    uint64_t active[NWORDS];
    int lane;

    fp_zero_4x2w_local(re);
    fp_zero_4x2w_local(im);
    for (lane = 0; lane < 4; lane++)
    {
        get_channel_8x1w(active, a, 2 * lane);
        set_channel_4x2w(re, active, 2 * lane);
        get_channel_8x1w(active, a, 2 * lane + 1);
        set_channel_4x2w(im, active, 2 * lane);
    }
}

static inline void fp2_join_fp_4x2_to_4x2x1_local(fp2_4x2x1w r, const fp_4x2w re, const fp_4x2w im)
{
    uint64_t active[NWORDS];
    int lane;

    fp2_zero_4x2x1w_local(r);
    for (lane = 0; lane < 4; lane++)
    {
        get_channel_4x2w(active, re, 2 * lane);
        set_channel_8x1w(r, active, 2 * lane);
        get_channel_4x2w(active, im, 2 * lane);
        set_channel_8x1w(r, active, 2 * lane + 1);
    }
}

static inline void fp2_neg_4x2x1w_local(fp2_4x2x1w r, const fp2_4x2x1w a)
{
    fp2_4x2x1w zero;

    fp2_zero_4x2x1w_local(zero);
    sub_fp2_4x2x1w(r, zero, a);
}

static inline void fp2_mul_by_nonresidue_u_plus_1_4x2x1w_local(fp2_4x2x1w r,
                                                                const fp2_4x2x1w a)
{
    mul_by_u_plus_1_fp2_4x2x1w(r, a);
}

static inline void fp2_mul_by_3_4x2x1w_local(fp2_4x2x1w r, const fp2_4x2x1w a)
{
    fp2_4x2x1w t;

    add_fp2_4x2x1w(t, a, a);
    add_fp2_4x2x1w(r, t, a);
}

static inline void fp2_mul_by_8_4x2x1w_local(fp2_4x2x1w r, const fp2_4x2x1w a)
{
    fp2_4x2x1w t;

    add_fp2_4x2x1w(t, a, a);
    add_fp2_4x2x1w(t, t, t);
    add_fp2_4x2x1w(r, t, t);
}

static inline void fp2_lshift2_4x2x1w_local(fp2_4x2x1w r, const fp2_4x2x1w a)
{
    fp2_4x2x1w t;

    add_fp2_4x2x1w(t, a, a);
    add_fp2_4x2x1w(r, t, t);
}

static inline void fp2_mul_fp_4x2x1w_local(fp2_4x2x1w r, const fp2_4x2x1w a, const fp_4x2w b)
{
    fp_4x2w re, im, o0, o1;

    fp2_split_4x2x1_to_fp_4x2_local(re, im, a);
    mul_fp_4x2w(o0, re, b);
    mul_fp_4x2w(o1, im, b);
    fp2_join_fp_4x2_to_4x2x1_local(r, o0, o1);
}

static inline void fp2_load_lane_from_vec384x_4x2x1w_local(fp2_4x2x1w out,
                                                            const vec384x in, int lane)
{
    uint64_t active[NWORDS];

    conv_u64_mont48_to_active_mpi(active, in[0]);
    set_channel_8x1w(out, active, 2 * lane);
    conv_u64_mont48_to_active_mpi(active, in[1]);
    set_channel_8x1w(out, active, 2 * lane + 1);
}

static inline void fp2_store_lane_to_vec384x_4x2x1w_local(vec384x out,
                                                          const fp2_4x2x1w in, int lane)
{
    uint64_t active[NWORDS];

    get_channel_8x1w(active, in, 2 * lane);
    conv_active_to_u64_mont48_mpi(out[0], active);
    get_channel_8x1w(active, in, 2 * lane + 1);
    conv_active_to_u64_mont48_mpi(out[1], active);
}

static void load_q_p_pair4_local(point_e2_affine_4x2x1w_local *Q,
                                 point_e1_affine_4x2w_local *Px2,
                                 const POINTonE23_affine Qv[4],
                                 const POINTonE13_affine Pv[4])
{
    uint64_t qx0[4][NWORDS], qx1[4][NWORDS], qy0[4][NWORDS], qy1[4][NWORDS];
    uint64_t px[4][NWORDS], py[4][NWORDS];
    int lane, i, j;

    fp2_zero_4x2x1w_local(Q->X);
    fp2_zero_4x2x1w_local(Q->Y);
    fp_zero_4x2w_local(Px2->X);
    fp_zero_4x2w_local(Px2->Y);

    for (lane = 0; lane < 4; lane++)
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
        Q->X[i] = VSET(qx1[3][i], qx0[3][i], qx1[2][i], qx0[2][i],
                       qx1[1][i], qx0[1][i], qx1[0][i], qx0[0][i]);
        Q->Y[i] = VSET(qy1[3][i], qy0[3][i], qy1[2][i], qy0[2][i],
                       qy1[1][i], qy0[1][i], qy1[0][i], qy0[0][i]);
    }

    for (j = 0; j < VWORDS; j++)
    {
        Px2->X[j] = VSET(px[3][j + VWORDS], px[3][j], px[2][j + VWORDS], px[2][j],
                         px[1][j + VWORDS], px[1][j], px[0][j + VWORDS], px[0][j]);
        Px2->Y[j] = VSET(py[3][j + VWORDS], py[3][j], py[2][j + VWORDS], py[2][j],
                         py[1][j + VWORDS], py[1][j], py[0][j + VWORDS], py[0][j]);
    }
}

static inline void fp2_broadcast_lane_4x2x1w_local(fp2_4x2x1w out, const fp2_4x2x1w in, int lane)
{
    uint64_t re[NWORDS], im[NWORDS];
    int i;

    get_channel_8x1w(re, in, 2 * lane);
    get_channel_8x1w(im, in, 2 * lane + 1);
    fp2_zero_4x2x1w_local(out);
    for (i = 0; i < 4; i++)
    {
        set_channel_8x1w(out, re, 2 * i);
        set_channel_8x1w(out, im, 2 * i + 1);
    }
}

static inline void fp6_add_4x2x1w_local(fp6_4x2x1w_local *r, const fp6_4x2x1w_local *a,
                                        const fp6_4x2x1w_local *b)
{
    int i;

    for (i = 0; i < 3; i++)
        add_fp2_4x2x1w(r->c[i], a->c[i], b->c[i]);
}

static inline void fp6_sub_4x2x1w_local(fp6_4x2x1w_local *r, const fp6_4x2x1w_local *a,
                                        const fp6_4x2x1w_local *b)
{
    int i;

    for (i = 0; i < 3; i++)
        sub_fp2_4x2x1w(r->c[i], a->c[i], b->c[i]);
}

static inline void fp6x2_add_lazy_4x2x1w_local(fp6x2_4x2x1w_lazy_local *r,
                                                const fp6x2_4x2x1w_lazy_local *a,
                                                const fp6x2_4x2x1w_lazy_local *b)
{
    int i;

    for (i = 0; i < 3; i++)
        add_fp2x2_4x2x1w(r->c[i], a->c[i], b->c[i]);
}

static inline void fp6x2_sub_lazy_4x2x1w_local(fp6x2_4x2x1w_lazy_local *r,
                                                const fp6x2_4x2x1w_lazy_local *a,
                                                const fp6x2_4x2x1w_lazy_local *b)
{
    int i;

    for (i = 0; i < 3; i++)
        sub_fp2x2_4x2x1w(r->c[i], a->c[i], b->c[i]);
}

static inline void redc_fp6x2_lazy_4x2x1w_local(fp6_4x2x1w_local *r,
                                                const fp6x2_4x2x1w_lazy_local *a)
{
    int i;

    for (i = 0; i < 3; i++)
        redc_fp2x2_4x2x1w(r->c[i], a->c[i]);
}

static inline void fp6_mul_by_v_4x2x1w_local(fp6_4x2x1w_local *r, const fp6_4x2x1w_local *a)
{
    fp2_mul_by_nonresidue_u_plus_1_4x2x1w_local(r->c[0], a->c[2]);
    fp2_copy_4x2x1w_local(r->c[1], a->c[0]);
    fp2_copy_4x2x1w_local(r->c[2], a->c[1]);
}

static inline void fp6_mul_mont_4x2x1w_local(fp6_4x2x1w_local *r, const fp6_4x2x1w_local *a,
                                             const fp6_4x2x1w_local *b)
{
    fp6x2_4x2x1w_lazy_local rx;
    fp2x2_4x2x1w t0, t1, t2, ta, tb;
    fp2_4x2x1w aa, bb;

    mul_fp2x2_4x2x1w(t0, a->c[0], b->c[0]);
    mul_fp2x2_4x2x1w(t1, a->c[1], b->c[1]);
    mul_fp2x2_4x2x1w(t2, a->c[2], b->c[2]);

    add_fp2_4x2x1w(aa, a->c[1], a->c[2]);
    add_fp2_4x2x1w(bb, b->c[1], b->c[2]);
    mul_fp2x2_4x2x1w(rx.c[0], aa, bb);
    sub_fp2x2_4x2x1w(rx.c[0], rx.c[0], t1);
    sub_fp2x2_4x2x1w(rx.c[0], rx.c[0], t2);
    mul_by_u_plus_1_fp2x2_4x2x1w(ta, rx.c[0]);
    add_fp2x2_4x2x1w(rx.c[0], ta, t0);

    add_fp2_4x2x1w(aa, a->c[0], a->c[1]);
    add_fp2_4x2x1w(bb, b->c[0], b->c[1]);
    mul_fp2x2_4x2x1w(rx.c[1], aa, bb);
    sub_fp2x2_4x2x1w(rx.c[1], rx.c[1], t0);
    sub_fp2x2_4x2x1w(rx.c[1], rx.c[1], t1);
    mul_by_u_plus_1_fp2x2_4x2x1w(tb, t2);
    add_fp2x2_4x2x1w(rx.c[1], rx.c[1], tb);

    add_fp2_4x2x1w(aa, a->c[0], a->c[2]);
    add_fp2_4x2x1w(bb, b->c[0], b->c[2]);
    mul_fp2x2_4x2x1w(rx.c[2], aa, bb);
    sub_fp2x2_4x2x1w(rx.c[2], rx.c[2], t0);
    sub_fp2x2_4x2x1w(rx.c[2], rx.c[2], t2);
    add_fp2x2_4x2x1w(rx.c[2], rx.c[2], t1);

    redc_fp6x2_lazy_4x2x1w_local(r, &rx);
}

static inline void fp6_sqr_mont_4x2x1w_local(fp6_4x2x1w_local *r, const fp6_4x2x1w_local *a)
{
    fp2_4x2x1w s0, m01, m12, s2, rx;

    sqr_fp2_4x2x1w(s0, a->c[0]);
    mul_fp2_4x2x1w(m01, a->c[0], a->c[1]);
    add_fp2_4x2x1w(m01, m01, m01);
    mul_fp2_4x2x1w(m12, a->c[1], a->c[2]);
    add_fp2_4x2x1w(m12, m12, m12);
    sqr_fp2_4x2x1w(s2, a->c[2]);

    add_fp2_4x2x1w(rx, a->c[2], a->c[1]);
    add_fp2_4x2x1w(rx, rx, a->c[0]);
    sqr_fp2_4x2x1w(rx, rx);
    sub_fp2_4x2x1w(rx, rx, s0);
    sub_fp2_4x2x1w(rx, rx, s2);
    sub_fp2_4x2x1w(rx, rx, m01);
    sub_fp2_4x2x1w(rx, rx, m12);
    fp2_copy_4x2x1w_local(r->c[2], rx);

    fp2_mul_by_nonresidue_u_plus_1_4x2x1w_local(rx, m12);
    add_fp2_4x2x1w(r->c[0], rx, s0);

    fp2_mul_by_nonresidue_u_plus_1_4x2x1w_local(rx, s2);
    add_fp2_4x2x1w(r->c[1], rx, m01);
}

static inline void fp12_zero_4x2x1w_local(fp12_4x2x1w_local *r)
{
    int i;

    for (i = 0; i < 3; i++)
    {
        fp2_zero_4x2x1w_local(r->c0.c[i]);
        fp2_zero_4x2x1w_local(r->c1.c[i]);
    }
}

static inline void fp12_set_one_alllanes_4x2x1w_local(fp12_4x2x1w_local *r)
{
    fp12_zero_4x2x1w_local(r);
    fp2_set_one_alllanes_4x2x1w_local(r->c0.c[0]);
}

static inline void fp12_mul_mont_4x2x1w_local(fp12_4x2x1w_local *r,
                                              const fp12_4x2x1w_local *a,
                                              const fp12_4x2x1w_local *b)
{
    fp6_4x2x1w_local t0, t1, t2, t3;

    fp6_mul_mont_4x2x1w_local(&t0, &a->c0, &b->c0);
    fp6_mul_mont_4x2x1w_local(&t1, &a->c1, &b->c1);

    fp6_add_4x2x1w_local(&t2, &a->c0, &a->c1);
    fp6_add_4x2x1w_local(&t3, &b->c0, &b->c1);
    fp6_mul_mont_4x2x1w_local(&r->c1, &t2, &t3);
    fp6_sub_4x2x1w_local(&r->c1, &r->c1, &t0);
    fp6_sub_4x2x1w_local(&r->c1, &r->c1, &t1);

    fp2_mul_by_nonresidue_u_plus_1_4x2x1w_local(r->c0.c[0], t1.c[2]);
    add_fp2_4x2x1w(r->c0.c[0], r->c0.c[0], t0.c[0]);
    add_fp2_4x2x1w(r->c0.c[1], t0.c[1], t1.c[0]);
    add_fp2_4x2x1w(r->c0.c[2], t0.c[2], t1.c[1]);
}

static inline void fp12_sqr_mont_4x2x1w_local(fp12_4x2x1w_local *r,
                                              const fp12_4x2x1w_local *a)
{
    fp6_4x2x1w_local t0, t1, t2, m0, m1, m1v;

    fp6_add_4x2x1w_local(&t0, &a->c0, &a->c1);
    fp6_mul_by_v_4x2x1w_local(&t1, &a->c1);
    fp6_add_4x2x1w_local(&t1, &a->c0, &t1);

    fp6_mul_mont_4x2x1w_local(&m0, &t0, &t1);
    fp6_mul_mont_4x2x1w_local(&m1, &a->c0, &a->c1);

    fp6_add_4x2x1w_local(&r->c1, &m1, &m1);

    fp6_sub_4x2x1w_local(&t2, &m0, &m1);
    fp6_mul_by_v_4x2x1w_local(&m1v, &m1);
    fp6_sub_4x2x1w_local(&r->c0, &t2, &m1v);
}

static inline void fp12_conjugate_4x2x1w_local(fp12_4x2x1w_local *a)
{
    int i;

    for (i = 0; i < 3; i++)
        fp2_neg_4x2x1w_local(a->c1.c[i], a->c1.c[i]);
}

static inline void fp6_mul_by_0y0_4x2x1w_local(fp6_4x2x1w_local *r, const fp6_4x2x1w_local *a,
                                               const fp2_4x2x1w b)
{
    mul_fp2_4x2x1w(r->c[0], a->c[2], b);
    fp2_mul_by_nonresidue_u_plus_1_4x2x1w_local(r->c[0], r->c[0]);
    mul_fp2_4x2x1w(r->c[1], a->c[0], b);
    mul_fp2_4x2x1w(r->c[2], a->c[1], b);
}

static inline void fp6_mul_by_0y0_x2_lazy_4x2x1w_local(fp6x2_4x2x1w_lazy_local *r,
                                                       const fp6_4x2x1w_local *a,
                                                       const fp2_4x2x1w b)
{
    mul_fp2x2_4x2x1w(r->c[1], a->c[2], b);
    mul_by_u_plus_1_fp2x2_4x2x1w(r->c[0], r->c[1]);
    mul_fp2x2_4x2x1w(r->c[1], a->c[0], b);
    mul_fp2x2_4x2x1w(r->c[2], a->c[1], b);
}

static inline void fp6_mul_by_xy0_4x2x1w_local(fp6_4x2x1w_local *r, const fp6_4x2x1w_local *a,
                                               const fp2_4x2x1w b0, const fp2_4x2x1w b1)
{
    fp2_4x2x1w t0, t1, aa, bb;

    mul_fp2_4x2x1w(t0, a->c[0], b0);
    mul_fp2_4x2x1w(t1, a->c[1], b1);

    mul_fp2_4x2x1w(r->c[0], a->c[2], b1);
    fp2_mul_by_nonresidue_u_plus_1_4x2x1w_local(r->c[0], r->c[0]);
    add_fp2_4x2x1w(r->c[0], r->c[0], t0);

    add_fp2_4x2x1w(aa, a->c[0], a->c[1]);
    add_fp2_4x2x1w(bb, b0, b1);
    mul_fp2_4x2x1w(r->c[1], aa, bb);
    sub_fp2_4x2x1w(r->c[1], r->c[1], t0);
    sub_fp2_4x2x1w(r->c[1], r->c[1], t1);

    mul_fp2_4x2x1w(r->c[2], a->c[2], b0);
    add_fp2_4x2x1w(r->c[2], r->c[2], t1);
}

static inline void fp6_mul_by_xy0_x2_lazy_4x2x1w_local(fp6x2_4x2x1w_lazy_local *r,
                                                       const fp6_4x2x1w_local *a,
                                                       const fp2_4x2x1w b0,
                                                       const fp2_4x2x1w b1)
{
    fp2x2_4x2x1w t0, t1;
    fp2_4x2x1w aa, bb;

    mul_fp2x2_4x2x1w(t0, a->c[0], b0);
    mul_fp2x2_4x2x1w(t1, a->c[1], b1);

    mul_fp2x2_4x2x1w(r->c[1], a->c[2], b1);
    mul_by_u_plus_1_fp2x2_4x2x1w(r->c[0], r->c[1]);
    add_fp2x2_4x2x1w(r->c[0], r->c[0], t0);

    add_fp2_4x2x1w(aa, a->c[0], a->c[1]);
    add_fp2_4x2x1w(bb, b0, b1);
    mul_fp2x2_4x2x1w(r->c[1], aa, bb);
    sub_fp2x2_4x2x1w(r->c[1], r->c[1], t0);
    sub_fp2x2_4x2x1w(r->c[1], r->c[1], t1);

    mul_fp2x2_4x2x1w(r->c[2], a->c[2], b0);
    add_fp2x2_4x2x1w(r->c[2], r->c[2], t1);
}

static inline void fp12_mul_by_line_4x2x1w_local(fp12_4x2x1w_local *r,
                                                 const fp12_4x2x1w_local *a,
                                                 const fp2_4x2x1w l0,
                                                 const fp2_4x2x1w l1,
                                                 const fp2_4x2x1w l2)
{
    fp12_4x2x1w_local aa;
    fp6_4x2x1w_local t2;
    fp6x2_4x2x1w_lazy_local t0, t1, rx;
    fp2_4x2x1w b0, b1;

    aa = *a;

    fp6_mul_by_xy0_x2_lazy_4x2x1w_local(&t0, &aa.c0, l0, l1);
    fp6_mul_by_0y0_x2_lazy_4x2x1w_local(&t1, &aa.c1, l2);

    fp2_copy_4x2x1w_local(b0, l0);
    add_fp2_4x2x1w(b1, l1, l2);
    fp6_add_4x2x1w_local(&t2, &aa.c0, &aa.c1);
    fp6_mul_by_xy0_x2_lazy_4x2x1w_local(&rx, &t2, b0, b1);
    fp6x2_sub_lazy_4x2x1w_local(&rx, &rx, &t0);
    fp6x2_sub_lazy_4x2x1w_local(&rx, &rx, &t1);
    redc_fp6x2_lazy_4x2x1w_local(&r->c1, &rx);

    mul_by_u_plus_1_fp2x2_4x2x1w(rx.c[0], t1.c[2]);
    add_fp2x2_4x2x1w(rx.c[0], rx.c[0], t0.c[0]);
    add_fp2x2_4x2x1w(rx.c[1], t0.c[1], t1.c[0]);
    add_fp2x2_4x2x1w(rx.c[2], t0.c[2], t1.c[1]);
    redc_fp6x2_lazy_4x2x1w_local(&r->c0, &rx);
}

static inline void fp12_store_lane_to_vec384fp12_4x2x1w_local(vec384fp12 out,
                                                              const fp12_4x2x1w_local *in,
                                                              int lane)
{
    int i;

    for (i = 0; i < 3; i++)
    {
        fp2_store_lane_to_vec384x_4x2x1w_local(out[0][i], in->c0.c[i], lane);
        fp2_store_lane_to_vec384x_4x2x1w_local(out[1][i], in->c1.c[i], lane);
    }
}

static void fp12_load_terms_4x2x1w_local(fp12_4x2x1w_local *out,
                                         const vec384fp12 in[4])
{
    int half, c, i;
    __m512i t[SWORDS];

    for (half = 0; half < 2; half++)
    {
        fp6_4x2x1w_local *dst6 = (half == 0) ? &out->c0 : &out->c1;
        for (c = 0; c < 3; c++)
        {
            for (i = 0; i < SWORDS; i++)
            {
                t[i] = VSET(in[3][half][c][1][i], in[3][half][c][0][i],
                            in[2][half][c][1][i], in[2][half][c][0][i],
                            in[1][half][c][1][i], in[1][half][c][0][i],
                            in[0][half][c][1][i], in[0][half][c][0][i]);
            }
            conv_64to48_fp_8x1w(dst6->c[c], t);
        }
    }
}

static void fp12_store_terms_4x2x1w_local(vec384fp12 out[4],
                                          const fp12_4x2x1w_local *in)
{
    uint64_t lanes[4][2][3][2][NWORDS];
    uint64_t tmp[8];
    int half, c, limb, lane;

    for (half = 0; half < 2; half++)
    {
        const fp6_4x2x1w_local *src = (half == 0) ? &in->c0 : &in->c1;
        for (c = 0; c < 3; c++)
        {
            for (limb = 0; limb < NWORDS; limb++)
            {
                _mm512_storeu_si512((void *)tmp, src->c[c][limb]);
                for (lane = 0; lane < 4; lane++)
                {
                    lanes[lane][half][c][0][limb] = tmp[2 * lane];
                    lanes[lane][half][c][1][limb] = tmp[2 * lane + 1];
                }
            }
        }
    }

    for (lane = 0; lane < 4; lane++)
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

static inline void fp2_permute_lanes_4x2x1w_local(fp2_4x2x1w out,
                                                  const fp2_4x2x1w in,
                                                  __m512i idx)
{
    int i;

    for (i = 0; i < NWORDS; i++)
        out[i] = _mm512_permutexvar_epi64(idx, in[i]);
}

static inline void fp6_permute_lanes_4x2x1w_local(fp6_4x2x1w_local *out,
                                                  const fp6_4x2x1w_local *in,
                                                  __m512i idx)
{
    int i;

    for (i = 0; i < 3; i++)
        fp2_permute_lanes_4x2x1w_local(out->c[i], in->c[i], idx);
}

static inline void fp12_permute_lanes_4x2x1w_local(fp12_4x2x1w_local *out,
                                                   const fp12_4x2x1w_local *in,
                                                   __m512i idx)
{
    fp6_permute_lanes_4x2x1w_local(&out->c0, &in->c0, idx);
    fp6_permute_lanes_4x2x1w_local(&out->c1, &in->c1, idx);
}

static void fp12_reduce_lanes_prod_4x2x1w_local(vec384fp12 out,
                                                const fp12_4x2x1w_local *in)
{
    fp12_4x2x1w_local p, q, t;
    __m512i idx;

    idx = VSET(5, 4, 7, 6, 1, 0, 3, 2);
    fp12_permute_lanes_4x2x1w_local(&p, in, idx);
    fp12_mul_mont_4x2x1w_local(&p, in, &p);

    idx = VSET(3, 2, 1, 0, 7, 6, 5, 4);
    fp12_permute_lanes_4x2x1w_local(&t, &p, idx);
    fp12_mul_mont_4x2x1w_local(&q, &p, &t);

    fp12_store_lane_to_vec384fp12_4x2x1w_local(out, &q, 0);
}

static void line_dbl_4x2x1w_local(fp2_4x2x1w l0, fp2_4x2x1w l1, fp2_4x2x1w l2,
                                  point_e2_jac_4x2x1w_local *T,
                                  const point_e2_jac_4x2x1w_local *Q);
static void line_add_4x2x1w_local(fp2_4x2x1w l0, fp2_4x2x1w l1, fp2_4x2x1w l2,
                                  point_e2_jac_4x2x1w_local *T,
                                  const point_e2_jac_4x2x1w_local *R,
                                  const point_e2_affine_4x2x1w_local *Q);

void fp12_sqr_4x(blst_fp12 ret[4], const blst_fp12 a[4])
{
    fp12_4x2x1w_local av, rv;

    fp12_load_terms_4x2x1w_local(&av, (const vec384fp12 *)a);
    fp12_sqr_mont_4x2x1w_local(&rv, &av);
    fp12_store_terms_4x2x1w_local((vec384fp12 *)ret, &rv);
}

void fp12_mul_by_line_4x(blst_fp12 ret[4], const blst_fp12 a[4],
                         const vec384fp6 line[4])
{
    fp12_4x2x1w_local av, rv;
    fp2_4x2x1w l0, l1, l2;
    __m512i t0[SWORDS], t1[SWORDS], t2[SWORDS];
    int i;

    fp12_load_terms_4x2x1w_local(&av, (const vec384fp12 *)a);
    for (i = 0; i < SWORDS; i++)
    {
        t0[i] = VSET(line[3][0][1][i], line[3][0][0][i],
                     line[2][0][1][i], line[2][0][0][i],
                     line[1][0][1][i], line[1][0][0][i],
                     line[0][0][1][i], line[0][0][0][i]);
        t1[i] = VSET(line[3][1][1][i], line[3][1][0][i],
                     line[2][1][1][i], line[2][1][0][i],
                     line[1][1][1][i], line[1][1][0][i],
                     line[0][1][1][i], line[0][1][0][i]);
        t2[i] = VSET(line[3][2][1][i], line[3][2][0][i],
                     line[2][2][1][i], line[2][2][0][i],
                     line[1][2][1][i], line[1][2][0][i],
                     line[0][2][1][i], line[0][2][0][i]);
    }
    conv_64to48_fp_8x1w(l0, t0);
    conv_64to48_fp_8x1w(l1, t1);
    conv_64to48_fp_8x1w(l2, t2);
    fp12_mul_by_line_4x2x1w_local(&rv, &av, l0, l1, l2);
    fp12_store_terms_4x2x1w_local((vec384fp12 *)ret, &rv);
}

void line_dbl_4x(vec384fp6 line[4], POINTonE23 T[4], const POINTonE23 Q[4])
{
    point_e2_jac_4x2x1w_local Tv, Qv;
    __m512i tx[SWORDS], ty[SWORDS], tz[SWORDS], qx[SWORDS], qy[SWORDS], qz[SWORDS];
    __m512i tl0[SWORDS], tl1[SWORDS], tl2[SWORDS];
    uint64_t ux[SWORDS][8], uy[SWORDS][8], uz[SWORDS][8];
    uint64_t ul0[SWORDS][8], ul1[SWORDS][8], ul2[SWORDS][8];
    fp2_4x2x1w l0, l1, l2;
    for (int i = 0; i < SWORDS; i++)
    {
        tx[i] = VSET(T[3].X[1][i], T[3].X[0][i], T[2].X[1][i], T[2].X[0][i],
                     T[1].X[1][i], T[1].X[0][i], T[0].X[1][i], T[0].X[0][i]);
        ty[i] = VSET(T[3].Y[1][i], T[3].Y[0][i], T[2].Y[1][i], T[2].Y[0][i],
                     T[1].Y[1][i], T[1].Y[0][i], T[0].Y[1][i], T[0].Y[0][i]);
        tz[i] = VSET(T[3].Z[1][i], T[3].Z[0][i], T[2].Z[1][i], T[2].Z[0][i],
                     T[1].Z[1][i], T[1].Z[0][i], T[0].Z[1][i], T[0].Z[0][i]);
        qx[i] = VSET(Q[3].X[1][i], Q[3].X[0][i], Q[2].X[1][i], Q[2].X[0][i],
                     Q[1].X[1][i], Q[1].X[0][i], Q[0].X[1][i], Q[0].X[0][i]);
        qy[i] = VSET(Q[3].Y[1][i], Q[3].Y[0][i], Q[2].Y[1][i], Q[2].Y[0][i],
                     Q[1].Y[1][i], Q[1].Y[0][i], Q[0].Y[1][i], Q[0].Y[0][i]);
        qz[i] = VSET(Q[3].Z[1][i], Q[3].Z[0][i], Q[2].Z[1][i], Q[2].Z[0][i],
                     Q[1].Z[1][i], Q[1].Z[0][i], Q[0].Z[1][i], Q[0].Z[0][i]);
    }
    conv_64to48_fp_8x1w(Tv.X, tx);
    conv_64to48_fp_8x1w(Tv.Y, ty);
    conv_64to48_fp_8x1w(Tv.Z, tz);
    conv_64to48_fp_8x1w(Qv.X, qx);
    conv_64to48_fp_8x1w(Qv.Y, qy);
    conv_64to48_fp_8x1w(Qv.Z, qz);
    line_dbl_4x2x1w_local(l0, l1, l2, &Tv, &Qv);
    conv_48to64_fp_8x1w(tx, Tv.X);
    conv_48to64_fp_8x1w(ty, Tv.Y);
    conv_48to64_fp_8x1w(tz, Tv.Z);
    conv_48to64_fp_8x1w(tl0, l0);
    conv_48to64_fp_8x1w(tl1, l1);
    conv_48to64_fp_8x1w(tl2, l2);
    for (int i = 0; i < SWORDS; i++)
    {
        _mm512_storeu_si512((void *)ux[i], tx[i]);
        _mm512_storeu_si512((void *)uy[i], ty[i]);
        _mm512_storeu_si512((void *)uz[i], tz[i]);
        _mm512_storeu_si512((void *)ul0[i], tl0[i]);
        _mm512_storeu_si512((void *)ul1[i], tl1[i]);
        _mm512_storeu_si512((void *)ul2[i], tl2[i]);
    }
    for (int lane = 0; lane < 4; lane++)
    {
        for (int i = 0; i < SWORDS; i++)
        {
            const int off = 2 * lane;

            T[lane].X[0][i] = ux[i][off + 0];
            T[lane].X[1][i] = ux[i][off + 1];
            T[lane].Y[0][i] = uy[i][off + 0];
            T[lane].Y[1][i] = uy[i][off + 1];
            T[lane].Z[0][i] = uz[i][off + 0];
            T[lane].Z[1][i] = uz[i][off + 1];
            line[lane][0][0][i] = ul0[i][off + 0];
            line[lane][0][1][i] = ul0[i][off + 1];
            line[lane][1][0][i] = ul1[i][off + 0];
            line[lane][1][1][i] = ul1[i][off + 1];
            line[lane][2][0][i] = ul2[i][off + 0];
            line[lane][2][1][i] = ul2[i][off + 1];
        }
    }
}

void line_add_4x(vec384fp6 line[4], POINTonE23 T[4], const POINTonE23 R[4],
                 const POINTonE23_affine Q[4])
{
    point_e2_jac_4x2x1w_local Tv, Rv;
    point_e2_affine_4x2x1w_local Qv;
    __m512i tx[SWORDS], ty[SWORDS], tz[SWORDS], rx[SWORDS], ry[SWORDS], rz[SWORDS];
    __m512i qx[SWORDS], qy[SWORDS], tl0[SWORDS], tl1[SWORDS], tl2[SWORDS];
    uint64_t ux[SWORDS][8], uy[SWORDS][8], uz[SWORDS][8];
    uint64_t ul0[SWORDS][8], ul1[SWORDS][8], ul2[SWORDS][8];

    for (int i = 0; i < SWORDS; i++)
    {
        tx[i] = VSET(T[3].X[1][i], T[3].X[0][i], T[2].X[1][i], T[2].X[0][i],
                     T[1].X[1][i], T[1].X[0][i], T[0].X[1][i], T[0].X[0][i]);
        ty[i] = VSET(T[3].Y[1][i], T[3].Y[0][i], T[2].Y[1][i], T[2].Y[0][i],
                     T[1].Y[1][i], T[1].Y[0][i], T[0].Y[1][i], T[0].Y[0][i]);
        tz[i] = VSET(T[3].Z[1][i], T[3].Z[0][i], T[2].Z[1][i], T[2].Z[0][i],
                     T[1].Z[1][i], T[1].Z[0][i], T[0].Z[1][i], T[0].Z[0][i]);
        rx[i] = VSET(R[3].X[1][i], R[3].X[0][i], R[2].X[1][i], R[2].X[0][i],
                     R[1].X[1][i], R[1].X[0][i], R[0].X[1][i], R[0].X[0][i]);
        ry[i] = VSET(R[3].Y[1][i], R[3].Y[0][i], R[2].Y[1][i], R[2].Y[0][i],
                     R[1].Y[1][i], R[1].Y[0][i], R[0].Y[1][i], R[0].Y[0][i]);
        rz[i] = VSET(R[3].Z[1][i], R[3].Z[0][i], R[2].Z[1][i], R[2].Z[0][i],
                     R[1].Z[1][i], R[1].Z[0][i], R[0].Z[1][i], R[0].Z[0][i]);
        qx[i] = VSET(Q[3].X[1][i], Q[3].X[0][i], Q[2].X[1][i], Q[2].X[0][i],
                     Q[1].X[1][i], Q[1].X[0][i], Q[0].X[1][i], Q[0].X[0][i]);
        qy[i] = VSET(Q[3].Y[1][i], Q[3].Y[0][i], Q[2].Y[1][i], Q[2].Y[0][i],
                     Q[1].Y[1][i], Q[1].Y[0][i], Q[0].Y[1][i], Q[0].Y[0][i]);
    }
    conv_64to48_fp_8x1w(Tv.X, tx);
    conv_64to48_fp_8x1w(Tv.Y, ty);
    conv_64to48_fp_8x1w(Tv.Z, tz);
    conv_64to48_fp_8x1w(Rv.X, rx);
    conv_64to48_fp_8x1w(Rv.Y, ry);
    conv_64to48_fp_8x1w(Rv.Z, rz);
    conv_64to48_fp_8x1w(Qv.X, qx);
    conv_64to48_fp_8x1w(Qv.Y, qy);
    {
        fp2_4x2x1w l0, l1, l2;
        line_add_4x2x1w_local(l0, l1, l2, &Tv, &Rv, &Qv);
        conv_48to64_fp_8x1w(tx, Tv.X);
        conv_48to64_fp_8x1w(ty, Tv.Y);
        conv_48to64_fp_8x1w(tz, Tv.Z);
        conv_48to64_fp_8x1w(tl0, l0);
        conv_48to64_fp_8x1w(tl1, l1);
        conv_48to64_fp_8x1w(tl2, l2);
        for (int i = 0; i < SWORDS; i++)
        {
            _mm512_storeu_si512((void *)ux[i], tx[i]);
            _mm512_storeu_si512((void *)uy[i], ty[i]);
            _mm512_storeu_si512((void *)uz[i], tz[i]);
            _mm512_storeu_si512((void *)ul0[i], tl0[i]);
            _mm512_storeu_si512((void *)ul1[i], tl1[i]);
            _mm512_storeu_si512((void *)ul2[i], tl2[i]);
        }
        for (int lane = 0; lane < 4; lane++)
        {
            for (int i = 0; i < SWORDS; i++)
            {
                const int off = 2 * lane;

                T[lane].X[0][i] = ux[i][off + 0];
                T[lane].X[1][i] = ux[i][off + 1];
                T[lane].Y[0][i] = uy[i][off + 0];
                T[lane].Y[1][i] = uy[i][off + 1];
                T[lane].Z[0][i] = uz[i][off + 0];
                T[lane].Z[1][i] = uz[i][off + 1];
                line[lane][0][0][i] = ul0[i][off + 0];
                line[lane][0][1][i] = ul0[i][off + 1];
                line[lane][1][0][i] = ul1[i][off + 0];
                line[lane][1][1][i] = ul1[i][off + 1];
                line[lane][2][0][i] = ul2[i][off + 0];
                line[lane][2][1][i] = ul2[i][off + 1];
            }
        }
    }
}

static void line_by_px2_4x2_local(fp2_4x2x1w l1, fp2_4x2x1w l2,
                                  const point_e1_affine_4x2w_local *Px2)
{
    fp2_mul_fp_4x2x1w_local(l1, l1, Px2->X);
    fp2_mul_fp_4x2x1w_local(l2, l2, Px2->Y);
}

static void line_dbl_4x2x1w_local(fp2_4x2x1w l0, fp2_4x2x1w l1, fp2_4x2x1w l2,
                                  point_e2_jac_4x2x1w_local *T,
                                  const point_e2_jac_4x2x1w_local *Q)
{
    fp2_4x2x1w ZZ, A, B, C, D, E, F;

    sqr_fp2_4x2x1w(A, Q->X);
    sqr_fp2_4x2x1w(B, Q->Y);
    sqr_fp2_4x2x1w(ZZ, Q->Z);
    sqr_fp2_4x2x1w(C, B);

    add_fp2_4x2x1w(D, Q->X, B);
    sqr_fp2_4x2x1w(D, D);
    sub_fp2_4x2x1w(D, D, A);
    sub_fp2_4x2x1w(D, D, C);
    add_fp2_4x2x1w(D, D, D);

    fp2_mul_by_3_4x2x1w_local(E, A);
    sqr_fp2_4x2x1w(F, E);

    add_fp2_4x2x1w(l0, E, Q->X);

    sub_fp2_4x2x1w(T->X, F, D);
    sub_fp2_4x2x1w(T->X, T->X, D);

    add_fp2_4x2x1w(T->Z, Q->Y, Q->Z);
    sqr_fp2_4x2x1w(T->Z, T->Z);
    sub_fp2_4x2x1w(T->Z, T->Z, B);
    sub_fp2_4x2x1w(T->Z, T->Z, ZZ);

    fp2_mul_by_8_4x2x1w_local(C, C);
    sblr_fp2_4x2x1w(T->Y, D, T->X);
    mul_fp2_4x2x1w(T->Y, T->Y, E);
    sub_fp2_4x2x1w(T->Y, T->Y, C);

    sqr_fp2_4x2x1w(l0, l0);
    sub_fp2_4x2x1w(l0, l0, A);
    sub_fp2_4x2x1w(l0, l0, F);
    fp2_lshift2_4x2x1w_local(B, B);
    sub_fp2_4x2x1w(l0, l0, B);

    mul_fp2_4x2x1w(l1, E, ZZ);
    mul_fp2_4x2x1w(l2, T->Z, ZZ);
}

static void line_add_4x2x1w_local(fp2_4x2x1w l0, fp2_4x2x1w l1, fp2_4x2x1w l2,
                                  point_e2_jac_4x2x1w_local *T,
                                  const point_e2_jac_4x2x1w_local *R,
                                  const point_e2_affine_4x2x1w_local *Q)
{
    fp2_4x2x1w Z1Z1, U2, S2, H, HH, I, J, V, rr;

    sqr_fp2_4x2x1w(Z1Z1, R->Z);
    mul_fp2_4x2x1w(U2, Q->X, Z1Z1);

    mul_fp2_4x2x1w(S2, Q->Y, R->Z);
    mul_fp2_4x2x1w(S2, S2, Z1Z1);

    sub_fp2_4x2x1w(H, U2, R->X);

    sqr_fp2_4x2x1w(HH, H);
    add_fp2_4x2x1w(I, HH, HH);
    adlr_fp2_4x2x1w(I, I, I);

    mul_fp2_4x2x1w(J, H, I);

    sub_fp2_4x2x1w(rr, S2, R->Y);
    add_fp2_4x2x1w(rr, rr, rr);

    mul_fp2_4x2x1w(V, R->X, I);

    sqr_fp2_4x2x1w(T->X, rr);
    sub_fp2_4x2x1w(T->X, T->X, J);
    sub_fp2_4x2x1w(T->X, T->X, V);
    sub_fp2_4x2x1w(T->X, T->X, V);

    mul_fp2_4x2x1w(J, J, R->Y);
    sblr_fp2_4x2x1w(T->Y, V, T->X);
    mul_fp2_4x2x1w(T->Y, T->Y, rr);
    sub_fp2_4x2x1w(T->Y, T->Y, J);
    sub_fp2_4x2x1w(T->Y, T->Y, J);

    add_fp2_4x2x1w(T->Z, R->Z, H);
    sqr_fp2_4x2x1w(T->Z, T->Z);
    sub_fp2_4x2x1w(T->Z, T->Z, Z1Z1);
    sub_fp2_4x2x1w(T->Z, T->Z, HH);

    mul_fp2_4x2x1w(I, rr, Q->X);
    mul_fp2_4x2x1w(J, Q->Y, T->Z);
    sub_fp2_4x2x1w(I, I, J);
    add_fp2_4x2x1w(l0, I, I);
    fp2_copy_4x2x1w_local(l1, rr);
    fp2_copy_4x2x1w_local(l2, T->Z);
}

static void miller_loop_batch4_terms_local(fp12_4x2x1w_local *out,
                                           const POINTonE23_affine Qv[4],
                                           const POINTonE13_affine Pv[4])
{
    point_e2_jac_4x2x1w_local T;
    point_e2_affine_4x2x1w_local Q;
    point_e1_affine_4x2w_local Px2;
    fp12_4x2x1w_local acc;
    fp2_4x2x1w l0, l1, l2;
    fp_4x2w zero;
    int i, n, k;
    static const int ks[5] = {2, 3, 9, 32, 16};

    load_q_p_pair4_local(&Q, &Px2, Qv, Pv);

    fp2_copy_4x2x1w_local(T.X, Q.X);
    fp2_copy_4x2x1w_local(T.Y, Q.Y);
    fp2_set_one_alllanes_4x2x1w_local(T.Z);

    add_fp_4x2w(Px2.X, Px2.X, Px2.X);
    fp_zero_4x2w_local(zero);
    sub_fp_4x2w(Px2.X, zero, Px2.X);
    add_fp_4x2w(Px2.Y, Px2.Y, Px2.Y);

    line_dbl_4x2x1w_local(l0, l1, l2, &T, &T);
    line_by_px2_4x2_local(l1, l2, &Px2);
    fp12_zero_4x2x1w_local(&acc);
    fp2_copy_4x2x1w_local(acc.c0.c[0], l0);
    fp2_copy_4x2x1w_local(acc.c0.c[1], l1);
    fp2_copy_4x2x1w_local(acc.c1.c[1], l2);

    for (n = 0; n < 5; n++)
    {
        line_add_4x2x1w_local(l0, l1, l2, &T, &T, &Q);
        line_by_px2_4x2_local(l1, l2, &Px2);
        fp12_mul_by_line_4x2x1w_local(&acc, &acc, l0, l1, l2);

        for (k = 0; k < ks[n]; k++)
        {
            fp12_sqr_mont_4x2x1w_local(&acc, &acc);
            line_dbl_4x2x1w_local(l0, l1, l2, &T, &T);
            line_by_px2_4x2_local(l1, l2, &Px2);
            fp12_mul_by_line_4x2x1w_local(&acc, &acc, l0, l1, l2);
        }
    }

    fp12_conjugate_4x2x1w_local(&acc);
    *out = acc;
}

typedef struct
{
    point_e2_jac_4x2x1w_local T;
    point_e2_affine_4x2x1w_local Q;
    point_e1_affine_4x2w_local Px2;
    uint8_t active_mask;
} miller_batch4_state;

static uint8_t miller_active_mask4_from_count(size_t active)
{
    if (active >= 4)
        return 0x0F;
    return (uint8_t)((1u << active) - 1u);
}

static __mmask8 fp2_4x2_physical_mask_from_lanes(uint8_t lane_mask)
{
    __mmask8 mask = 0;
    int lane;

    for (lane = 0; lane < 4; lane++)
        if (lane_mask & (uint8_t)(1u << lane))
            mask |= (__mmask8)(0x3u << (2 * lane));
    return mask;
}

static __mmask8 fp2_4x2_real_mask_from_lanes(uint8_t lane_mask)
{
    __mmask8 mask = 0;
    int lane;

    for (lane = 0; lane < 4; lane++)
        if (lane_mask & (uint8_t)(1u << lane))
            mask |= (__mmask8)(1u << (2 * lane));
    return mask;
}

static void miller_blend_line_identity_4x2(fp2_4x2x1w l0,
                                           fp2_4x2x1w l1,
                                           fp2_4x2x1w l2,
                                           uint8_t active_mask)
{
    static const uint64_t one48[NWORDS] = {ONE_MONT_P_R48};
    uint8_t inactive_lanes = (uint8_t)((~active_mask) & 0x0F);
    __mmask8 inactive = fp2_4x2_physical_mask_from_lanes(inactive_lanes);
    __mmask8 inactive_re = fp2_4x2_real_mask_from_lanes(inactive_lanes);
    int i;

    if (inactive_lanes == 0)
        return;

    for (i = 0; i < NWORDS; i++)
    {
        __m512i one = _mm512_set1_epi64((long long)one48[i]);
        __m512i zero = _mm512_setzero_si512();

        l0[i] = _mm512_mask_blend_epi64(inactive, l0[i], zero);
        l0[i] = _mm512_mask_blend_epi64(inactive_re, l0[i], one);
        l1[i] = _mm512_mask_blend_epi64(inactive, l1[i], zero);
        l2[i] = _mm512_mask_blend_epi64(inactive, l2[i], zero);
    }
}

static void miller_batch4_state_init(miller_batch4_state *st,
                                     const POINTonE23_affine Qv[4],
                                     const POINTonE13_affine Pv[4])
{
    fp_4x2w zero;

    load_q_p_pair4_local(&st->Q, &st->Px2, Qv, Pv);

    fp2_copy_4x2x1w_local(st->T.X, st->Q.X);
    fp2_copy_4x2x1w_local(st->T.Y, st->Q.Y);
    fp2_set_one_alllanes_4x2x1w_local(st->T.Z);

    add_fp_4x2w(st->Px2.X, st->Px2.X, st->Px2.X);
    fp_zero_4x2w_local(zero);
    sub_fp_4x2w(st->Px2.X, zero, st->Px2.X);
    add_fp_4x2w(st->Px2.Y, st->Px2.Y, st->Px2.Y);
    st->active_mask = 0x0F;
}

static void miller_batch4_initial_line_mul(fp12_4x2x1w_local *acc,
                                           miller_batch4_state *st,
                                           int first)
{
    fp2_4x2x1w l0, l1, l2;

    line_dbl_4x2x1w_local(l0, l1, l2, &st->T, &st->T);
    line_by_px2_4x2_local(l1, l2, &st->Px2);
    miller_blend_line_identity_4x2(l0, l1, l2, st->active_mask);
    if (first)
    {
        fp12_zero_4x2x1w_local(acc);
        fp2_copy_4x2x1w_local(acc->c0.c[0], l0);
        fp2_copy_4x2x1w_local(acc->c0.c[1], l1);
        fp2_copy_4x2x1w_local(acc->c1.c[1], l2);
    }
    else
        fp12_mul_by_line_4x2x1w_local(acc, acc, l0, l1, l2);
}

static void miller_batch4_line_dbl_mul(fp12_4x2x1w_local *acc,
                                       miller_batch4_state *st)
{
    fp2_4x2x1w l0, l1, l2;

    line_dbl_4x2x1w_local(l0, l1, l2, &st->T, &st->T);
    line_by_px2_4x2_local(l1, l2, &st->Px2);
    miller_blend_line_identity_4x2(l0, l1, l2, st->active_mask);
    fp12_mul_by_line_4x2x1w_local(acc, acc, l0, l1, l2);
}

static void miller_batch4_line_add_mul(fp12_4x2x1w_local *acc,
                                       miller_batch4_state *st)
{
    fp2_4x2x1w l0, l1, l2;

    line_add_4x2x1w_local(l0, l1, l2, &st->T, &st->T, &st->Q);
    line_by_px2_4x2_local(l1, l2, &st->Px2);
    miller_blend_line_identity_4x2(l0, l1, l2, st->active_mask);
    fp12_mul_by_line_4x2x1w_local(acc, acc, l0, l1, l2);
}

void miller_loop_batch4xn_vec(vec384fp12 ret, const POINTonE23_affine Q[],
                              const POINTonE13_affine P[], size_t groups)
{
    miller_batch4_state st[4];
    fp12_4x2x1w_local acc_v;
    vec384fp12 block_prod, out;
    size_t g0 = 0;
    int n, k;
    int out_set = 0;
    static const int ks[5] = {2, 3, 9, 32, 16};

    while (g0 < groups)
    {
        size_t m = groups - g0;
        size_t g;

        if (m > 4)
            m = 4;

        for (g = 0; g < m; g++)
            miller_batch4_state_init(&st[g], Q + (g0 + g) * 4, P + (g0 + g) * 4);

        for (g = 0; g < m; g++)
            miller_batch4_initial_line_mul(&acc_v, &st[g], g == 0);

        for (n = 0; n < 5; n++)
        {
            for (g = 0; g < m; g++)
                miller_batch4_line_add_mul(&acc_v, &st[g]);

            for (k = 0; k < ks[n]; k++)
            {
                fp12_sqr_mont_4x2x1w_local(&acc_v, &acc_v);
                for (g = 0; g < m; g++)
                    miller_batch4_line_dbl_mul(&acc_v, &st[g]);
            }
        }

        fp12_conjugate_4x2x1w_local(&acc_v);
        fp12_reduce_lanes_prod_4x2x1w_local(block_prod, &acc_v);

        if (!out_set)
        {
            vec_copy(out, block_prod, sizeof(out));
            out_set = 1;
        }
        else
            mul_fp12_vector(out, out, block_prod);

        g0 += m;
    }

    if (!out_set)
        vec_copy(ret, BLS12_381_Rx.p12, sizeof(vec384fp12));
    else
        vec_copy(ret, out, sizeof(out));
}

static void miller_loop_batch4xn_padded_vec(vec384fp12 ret,
                                            const POINTonE23_affine Q[],
                                            const POINTonE13_affine P[],
                                            size_t n_pairs)
{
    miller_batch4_state st[4];
    fp12_4x2x1w_local acc_v;
    vec384fp12 block_prod, out;
    size_t groups = (n_pairs + 3u) / 4u;
    size_t g0 = 0;
    int n, k;
    int out_set = 0;
    static const int ks[5] = {2, 3, 9, 32, 16};

    while (g0 < groups)
    {
        size_t m = groups - g0;
        size_t g;

        if (m > 4)
            m = 4;

        for (g = 0; g < m; g++)
        {
            size_t base = (g0 + g) * 4u;
            size_t remaining = n_pairs - base;
            size_t active = remaining >= 4u ? 4u : remaining;

            if (active < 4u)
            {
                POINTonE23_affine q_pad[4];
                POINTonE13_affine p_pad[4];
                size_t lane;

                for (lane = 0; lane < 4u; lane++)
                {
                    size_t src = lane < active ? base + lane : base;
                    q_pad[lane] = Q[src];
                    p_pad[lane] = P[src];
                }
                miller_batch4_state_init(&st[g], q_pad, p_pad);
            }
            else
                miller_batch4_state_init(&st[g], Q + base, P + base);

            st[g].active_mask = miller_active_mask4_from_count(active);
        }

        for (g = 0; g < m; g++)
            miller_batch4_initial_line_mul(&acc_v, &st[g], g == 0);

        for (n = 0; n < 5; n++)
        {
            for (g = 0; g < m; g++)
                miller_batch4_line_add_mul(&acc_v, &st[g]);

            for (k = 0; k < ks[n]; k++)
            {
                fp12_sqr_mont_4x2x1w_local(&acc_v, &acc_v);
                for (g = 0; g < m; g++)
                    miller_batch4_line_dbl_mul(&acc_v, &st[g]);
            }
        }

        fp12_conjugate_4x2x1w_local(&acc_v);
        fp12_reduce_lanes_prod_4x2x1w_local(block_prod, &acc_v);

        if (!out_set)
        {
            vec_copy(out, block_prod, sizeof(out));
            out_set = 1;
        }
        else
            mul_fp12_vector(out, out, block_prod);

        g0 += m;
    }

    if (!out_set)
        vec_copy(ret, BLS12_381_Rx.p12, sizeof(vec384fp12));
    else
        vec_copy(ret, out, sizeof(out));
}

void miller_loop_n_4x(vec384fp12 ret, const POINTonE23_affine Q[4],
                      const POINTonE13_affine P[4])
{
    fp12_4x2x1w_local terms;
    vec384fp12 lanes[4], p01, p23;

    miller_loop_batch4_terms_local(&terms, Q, P);
    fp12_store_terms_4x2x1w_local(lanes, &terms);

    mul_fp12_vector(p01, lanes[0], lanes[1]);
    mul_fp12_vector(p23, lanes[2], lanes[3]);
    mul_fp12_vector(ret, p01, p23);
}

void miller_loop_4xn_4x_padded(vec384fp12 ret, const POINTonE23_affine Q[],
                               const POINTonE13_affine P[], size_t n)
{
    if (n == 0)
    {
        vec_copy(ret, BLS12_381_Rx.p12, sizeof(vec384fp12));
        return;
    }

    if ((n & 3u) == 0)
    {
        if (n == 4)
            miller_loop_n_4x(ret, Q, P);
        else
            miller_loop_batch4xn_vec(ret, Q, P, n / 4u);
        return;
    }

    miller_loop_batch4xn_padded_vec(ret, Q, P, n);
}
