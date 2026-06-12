#include "fp12_avx.h"
#include "batch_avx.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern uint64_t read_tsc();
extern void map_to_isogenous_E2(POINTonE23 *p, const vec384x u);
extern void isogeny_map_to_E2(POINTonE23 *out, const POINTonE23 *p);
extern void blst_line_add_scalar(vec384fp6 line, POINTonE23 *T, const POINTonE23 *R,
                                 const POINTonE23_affine *Q);
extern void blst_line_dbl_scalar(vec384fp6 line, POINTonE23 *T, const POINTonE23 *Q);

static volatile uint64_t bench_sink;

#define LOAD_CACHE(X, ITER)             \
    do                                  \
    {                                   \
        int _i;                         \
        for (_i = 0; _i < (ITER); _i++) \
            X;                          \
    } while (0)

#define MEASURE_CYCLES(X, ITER, OUT)          \
    do                                        \
    {                                         \
        int _i;                               \
        uint64_t _s = read_tsc();             \
        for (_i = 0; _i < (ITER); _i++)       \
            X;                                \
        uint64_t _e = read_tsc();             \
        (OUT) = (_e - _s) / (uint64_t)(ITER); \
    } while (0)

#define PRINT_BENCH(TAG, WIDTH, CVEC, CSCALAR)                                                 \
    do                                                                                         \
    {                                                                                          \
        printf("[bench] %-22s: %10llu cycles/batch%-1d  (%8.1f cycles/lane)\n", TAG,           \
               (unsigned long long)(CVEC), WIDTH, (double)(CVEC) / (double)(WIDTH));           \
        printf("[bench] %-22s: %10llu cycles/batch%-1d  (%8.1f cycles/lane)\n", "scalar",      \
               (unsigned long long)(CSCALAR), WIDTH, (double)(CSCALAR) / (double)(WIDTH));     \
        printf("[bench] %-22s: %10.3fx faster\n", "gain", (double)(CSCALAR) / (double)(CVEC)); \
    } while (0)

static int get_iter_env(const char *name, int defval)
{
    const char *s = getenv(name);
    char *end = NULL;
    long v;

    if (s == NULL || *s == '\0')
        return defval;
    v = strtol(s, &end, 10);
    if (end == s || v <= 0)
        return defval;
    return (int)v;
}

static int warmup_from_iter(int iter)
{
    if (iter < 200)
        return 200;
    return iter / 10;
}

static void seed_bytes(unsigned char out[32], uint64_t seed)
{
    uint64_t x = seed ^ 0x9e3779b97f4a7c15ULL;
    int i;

    for (i = 0; i < 32; i++)
    {
        x = x * 6364136223846793005ULL + 1442695040888963407ULL + (uint64_t)i;
        out[i] = (unsigned char)(x >> 56);
    }
}

static void make_g1_points(blst_p1 *out, int n, uint64_t seed0)
{
    int i;
    for (i = 0; i < n; i++)
    {
        blst_scalar sk;
        unsigned char ikm[32];
        seed_bytes(ikm, seed0 + (uint64_t)i);
        blst_keygen(&sk, ikm, sizeof(ikm), NULL, 0);
        blst_sk_to_pk_in_g1(&out[i], &sk);
    }
}

static void make_g2_points(blst_p2 *out, int n, uint64_t seed0)
{
    int i;
    for (i = 0; i < n; i++)
    {
        blst_scalar sk;
        unsigned char ikm[32];
        seed_bytes(ikm, seed0 + (uint64_t)i);
        blst_keygen(&sk, ikm, sizeof(ikm), NULL, 0);
        blst_sk_to_pk_in_g2(&out[i], &sk);
    }
}

static void make_g1_affines(blst_p1_affine *out, const blst_p1 *in, int n)
{
    int i;
    for (i = 0; i < n; i++)
        blst_p1_to_affine(&out[i], &in[i]);
}

static void make_g2_affines(blst_p2_affine *out, const blst_p2 *in, int n)
{
    int i;
    for (i = 0; i < n; i++)
        blst_p2_to_affine(&out[i], &in[i]);
}

static void p1_pair_to_2x_local(pointe1_2x *out, const blst_p1 in[2])
{
    uint64_t active[NWORDS];
    pointe1_2x2w tmp;
    int lane;

    memset(out, 0, sizeof(*out));
    for (lane = 0; lane < 2; lane++)
    {
        const int xch = 4 + 2 * lane;
        const int ych = 0 + 2 * lane;

        memset(&tmp, 0, sizeof(tmp));
        p1_to_vec2x2(tmp.xy, tmp.zz, &in[lane]);

        get_channel_2x2w(active, tmp.xy, 2);
        set_channel_4x2w(out->xy, active, xch);
        get_channel_2x2w(active, tmp.xy, 0);
        set_channel_4x2w(out->xy, active, ych);
        get_channel_2x2w(active, tmp.zz, 2);
        set_channel_4x2w(out->zz, active, xch);
        get_channel_2x2w(active, tmp.zz, 0);
        set_channel_4x2w(out->zz, active, ych);
    }
}

static void p2_pair_to_2x_local(pointe2_2x *out, const blst_p2 in[2])
{
    uint64_t active[NWORDS];
    int lane;

    memset(out, 0, sizeof(*out));
    for (lane = 0; lane < 2; lane++)
    {
        conv_u64_mont48_to_active_mpi(active, in[lane].x.fp[0].l);
        set_channel_8x1w(out->xy, active, 4 + 2 * lane);
        conv_u64_mont48_to_active_mpi(active, in[lane].x.fp[1].l);
        set_channel_8x1w(out->xy, active, 5 + 2 * lane);

        conv_u64_mont48_to_active_mpi(active, in[lane].y.fp[0].l);
        set_channel_8x1w(out->xy, active, 0 + 2 * lane);
        conv_u64_mont48_to_active_mpi(active, in[lane].y.fp[1].l);
        set_channel_8x1w(out->xy, active, 1 + 2 * lane);

        conv_u64_mont48_to_active_mpi(active, in[lane].z.fp[0].l);
        set_channel_8x1w(out->zz, active, 4 + 2 * lane);
        set_channel_8x1w(out->zz, active, 0 + 2 * lane);
        conv_u64_mont48_to_active_mpi(active, in[lane].z.fp[1].l);
        set_channel_8x1w(out->zz, active, 5 + 2 * lane);
        set_channel_8x1w(out->zz, active, 1 + 2 * lane);
    }
}

static uint64_t sink_fp8_lane0(const fp_8x1w a)
{
    uint64_t active[NWORDS];
    get_channel_8x1w(active, a, 0);
    return active[0];
}

static uint64_t sink_fp4_lane0(const fp_4x2w a)
{
    uint64_t active[NWORDS];
    get_channel_4x2w(active, a, 0);
    return active[0];
}

static void fp12_sparsemul_scalar_wrap(blst_fp12 *ret, const blst_fp12 *a, const vec384fp6 line)
{
    vec384fp12 av, rv;
    memcpy(av, a, sizeof(av));
    mul_by_xy00z0_fp12_scalar(rv, av, line);
    memcpy(ret, rv, sizeof(*ret));
}

static void fp12_sqr_vector_wrap(blst_fp12 *ret, const blst_fp12 *a)
{
    vec384fp12 av, rv;
    memcpy(av, a, sizeof(av));
    sqr_fp12_vector(rv, av);
    memcpy(ret, rv, sizeof(*ret));
}

static void fp12_sparsemul_vector_wrap(blst_fp12 *ret, const blst_fp12 *a, const vec384fp6 line)
{
    vec384fp12 av, rv;
    memcpy(av, a, sizeof(av));
    mul_by_xy00z0_fp12_vector(rv, av, line);
    memcpy(ret, rv, sizeof(*ret));
}

static void bench_e1_point_ops(int iter)
{
    blst_p1 p8[8], q8[8], s8[8];
    blst_p1_4x p4, q4, s4;
    blst_p1_2x p2, q2, s2;
    blst_p1 p1, q1, s1;
    blst_p1_affine qa8[8];
    pointe1_8x vp8, vq8, vs8;
    pointe1_4x vp4, vq4, vs4;
    pointe1_2x vp2, vq2, vs2;
    pointe1_2x2w vp1, vq1, vs1;
    pointe1_affine_8x vqa8;
    uint64_t c, r;
    int i;
    int warm = warmup_from_iter(iter);

    make_g1_points(p8, 8, 0x1000u);
    make_g1_points(q8, 8, 0x2000u);
    make_g1_affines(qa8, q8, 8);

    memcpy(p4, p8, sizeof(p4));
    memcpy(q4, q8, sizeof(q4));
    memcpy(p2, p8, sizeof(p2));
    memcpy(q2, q8, sizeof(q2));
    p1 = p8[0];
    q1 = q8[0];

    blstp1_8x_to_vec8x(&vp8, (const blst_p1_8x *)p8);
    blstp1_8x_to_vec8x(&vq8, (const blst_p1_8x *)q8);
    p1_4x_to_vec8x1(vp4.xy, vp4.zz, &p4);
    p1_4x_to_vec8x1(vq4.xy, vq4.zz, &q4);
    p1_pair_to_2x_local(&vp2, p2);
    p1_pair_to_2x_local(&vq2, q2);
    p1_to_vec2x2(vp1.xy, vp1.zz, &p1);
    p1_to_vec2x2(vq1.xy, vq1.zz, &q1);
    blstp1_affines_to_vec8x_n(&vqa8, qa8, 8);

    LOAD_CACHE(pointe1_v8x_add(&vs8, &vp8, &vq8), warm);
    MEASURE_CYCLES(do { pointe1_v8x_add(&vs8, &vp8, &vq8); bench_sink ^= sink_fp8_lane0(vs8.x); } while (0), iter, c);
    LOAD_CACHE(for (i = 0; i < 8; i++) blst_p1_add(&s8[i], &p8[i], &q8[i]), warm);
    MEASURE_CYCLES(do { for (i = 0; i < 8; i++) blst_p1_add(&s8[i], &p8[i], &q8[i]); bench_sink ^= s8[0].x.l[0]; } while (0), iter, r);
    PRINT_BENCH("e1_add_8x", 8, c, r);

    LOAD_CACHE(pointe1_add_4x(&vs4, &vp4, &vq4), warm);
    MEASURE_CYCLES(do { pointe1_add_4x(&vs4, &vp4, &vq4); bench_sink ^= sink_fp8_lane0(vs4.xy); } while (0), iter, c);
    LOAD_CACHE(for (i = 0; i < 4; i++) blst_p1_add(&s4[i], &p4[i], &q4[i]), warm);
    MEASURE_CYCLES(do { for (i = 0; i < 4; i++) blst_p1_add(&s4[i], &p4[i], &q4[i]); bench_sink ^= s4[0].x.l[0]; } while (0), iter, r);
    PRINT_BENCH("e1_add_4x", 4, c, r);

    LOAD_CACHE(pointe1_add_2x(&vs2, &vp2, &vq2), warm);
    MEASURE_CYCLES(do { pointe1_add_2x(&vs2, &vp2, &vq2); bench_sink ^= sink_fp4_lane0(vs2.xy); } while (0), iter, c);
    LOAD_CACHE(for (i = 0; i < 2; i++) blst_p1_add(&s2[i], &p2[i], &q2[i]), warm);
    MEASURE_CYCLES(do { for (i = 0; i < 2; i++) blst_p1_add(&s2[i], &p2[i], &q2[i]); bench_sink ^= s2[0].x.l[0]; } while (0), iter, r);
    PRINT_BENCH("e1_add_2x", 2, c, r);

    LOAD_CACHE(pointe1_add_v1(&vs1, &vp1, &vq1), warm);
    MEASURE_CYCLES(do { pointe1_add_v1(&vs1, &vp1, &vq1); bench_sink ^= sink_fp4_lane0(vs1.xy); } while (0), iter, c);
    LOAD_CACHE(blst_p1_add(&s1, &p1, &q1), warm);
    MEASURE_CYCLES(do { blst_p1_add(&s1, &p1, &q1); bench_sink ^= s1.x.l[0]; } while (0), iter, r);
    PRINT_BENCH("e1_add_1x", 1, c, r);

    LOAD_CACHE(pointe1_v8x_double(&vs8, &vp8), warm);
    MEASURE_CYCLES(do { pointe1_v8x_double(&vs8, &vp8); bench_sink ^= sink_fp8_lane0(vs8.x); } while (0), iter, c);
    LOAD_CACHE(for (i = 0; i < 8; i++) blst_p1_double(&s8[i], &p8[i]), warm);
    MEASURE_CYCLES(do { for (i = 0; i < 8; i++) blst_p1_double(&s8[i], &p8[i]); bench_sink ^= s8[0].x.l[0]; } while (0), iter, r);
    PRINT_BENCH("e1_dbl_8x", 8, c, r);

    LOAD_CACHE(pointe1_double_4x(&vs4, &vp4), warm);
    MEASURE_CYCLES(do { pointe1_double_4x(&vs4, &vp4); bench_sink ^= sink_fp8_lane0(vs4.xy); } while (0), iter, c);
    LOAD_CACHE(for (i = 0; i < 4; i++) blst_p1_double(&s4[i], &p4[i]), warm);
    MEASURE_CYCLES(do { for (i = 0; i < 4; i++) blst_p1_double(&s4[i], &p4[i]); bench_sink ^= s4[0].x.l[0]; } while (0), iter, r);
    PRINT_BENCH("e1_dbl_4x", 4, c, r);

    LOAD_CACHE(pointe1_double_2x(&vs2, &vp2), warm);
    MEASURE_CYCLES(do { pointe1_double_2x(&vs2, &vp2); bench_sink ^= sink_fp4_lane0(vs2.xy); } while (0), iter, c);
    LOAD_CACHE(for (i = 0; i < 2; i++) blst_p1_double(&s2[i], &p2[i]), warm);
    MEASURE_CYCLES(do { for (i = 0; i < 2; i++) blst_p1_double(&s2[i], &p2[i]); bench_sink ^= s2[0].x.l[0]; } while (0), iter, r);
    PRINT_BENCH("e1_dbl_2x", 2, c, r);

    LOAD_CACHE(pointe1_double_v1(&vs1, &vp1), warm);
    MEASURE_CYCLES(do { pointe1_double_v1(&vs1, &vp1); bench_sink ^= sink_fp4_lane0(vs1.xy); } while (0), iter, c);
    LOAD_CACHE(blst_p1_double(&s1, &p1), warm);
    MEASURE_CYCLES(do { blst_p1_double(&s1, &p1); bench_sink ^= s1.x.l[0]; } while (0), iter, r);
    PRINT_BENCH("e1_dbl_1x", 1, c, r);

    LOAD_CACHE(pointe1_v8x_dadd(&vs8, &vp8, &vq8), warm);
    MEASURE_CYCLES(do { pointe1_v8x_dadd(&vs8, &vp8, &vq8); bench_sink ^= sink_fp8_lane0(vs8.x); } while (0), iter, c);
    LOAD_CACHE(for (i = 0; i < 8; i++) blst_p1_add_or_double(&s8[i], &p8[i], &q8[i], NULL), warm);
    MEASURE_CYCLES(do { for (i = 0; i < 8; i++) blst_p1_add_or_double(&s8[i], &p8[i], &q8[i], NULL); bench_sink ^= s8[0].x.l[0]; } while (0), iter, r);
    PRINT_BENCH("e1_dadd_8x", 8, c, r);

    LOAD_CACHE(pointe1_dadd_4x(&vs4, &vp4, &vq4), warm);
    MEASURE_CYCLES(do { pointe1_dadd_4x(&vs4, &vp4, &vq4); bench_sink ^= sink_fp8_lane0(vs4.xy); } while (0), iter, c);
    LOAD_CACHE(for (i = 0; i < 4; i++) blst_p1_add_or_double(&s4[i], &p4[i], &q4[i], NULL), warm);
    MEASURE_CYCLES(do { for (i = 0; i < 4; i++) blst_p1_add_or_double(&s4[i], &p4[i], &q4[i], NULL); bench_sink ^= s4[0].x.l[0]; } while (0), iter, r);
    PRINT_BENCH("e1_dadd_4x", 4, c, r);

    LOAD_CACHE(pointe1_dadd_2x(&vs2, &vp2, &vq2), warm);
    MEASURE_CYCLES(do { pointe1_dadd_2x(&vs2, &vp2, &vq2); bench_sink ^= sink_fp4_lane0(vs2.xy); } while (0), iter, c);
    LOAD_CACHE(for (i = 0; i < 2; i++) blst_p1_add_or_double(&s2[i], &p2[i], &q2[i], NULL), warm);
    MEASURE_CYCLES(do { for (i = 0; i < 2; i++) blst_p1_add_or_double(&s2[i], &p2[i], &q2[i], NULL); bench_sink ^= s2[0].x.l[0]; } while (0), iter, r);
    PRINT_BENCH("e1_dadd_2x", 2, c, r);

    LOAD_CACHE(pointe1_dadd_v1(&vs1, &vp1, &vq1), warm);
    MEASURE_CYCLES(do { pointe1_dadd_v1(&vs1, &vp1, &vq1); bench_sink ^= sink_fp4_lane0(vs1.xy); } while (0), iter, c);
    LOAD_CACHE(blst_p1_add_or_double(&s1, &p1, &q1, NULL), warm);
    MEASURE_CYCLES(do { blst_p1_add_or_double(&s1, &p1, &q1, NULL); bench_sink ^= s1.x.l[0]; } while (0), iter, r);
    PRINT_BENCH("e1_dadd_1x", 1, c, r);

    LOAD_CACHE(pointe1_v8x_dadd_affine(&vs8, &vp8, &vqa8), warm);
    MEASURE_CYCLES(do { pointe1_v8x_dadd_affine(&vs8, &vp8, &vqa8); bench_sink ^= sink_fp8_lane0(vs8.x); } while (0), iter, c);
    LOAD_CACHE(for (i = 0; i < 8; i++) blst_p1_add_or_double_affine(&s8[i], &p8[i], &qa8[i]), warm);
    MEASURE_CYCLES(do { for (i = 0; i < 8; i++) blst_p1_add_or_double_affine(&s8[i], &p8[i], &qa8[i]); bench_sink ^= s8[0].x.l[0]; } while (0), iter, r);
    PRINT_BENCH("e1_mixdadd_8x", 8, c, r);
}

static void bench_e2_point_ops(int iter)
{
    blst_p2 p8[8], q8[8], s8[8];
    blst_p2_4x p4, q4, s4;
    blst_p2_2x p2, q2, s2;
    blst_p2 p1, q1, s1;
    blst_p2_affine qa8[8];
    pointe2_8x vp8, vq8, vs8;
    pointe2_4x vp4, vq4, vs4;
    pointe2_2x vp2, vq2, vs2;
    pointe2_2x2x2w vp1, vq1, vs1;
    pointe2_affine_8x vqa8;
    uint64_t c, r;
    int i;
    int warm = warmup_from_iter(iter);

    make_g2_points(p8, 8, 0x3000u);
    make_g2_points(q8, 8, 0x4000u);
    make_g2_affines(qa8, q8, 8);

    memcpy(p4, p8, sizeof(p4));
    memcpy(q4, q8, sizeof(q4));
    memcpy(p2, p8, sizeof(p2));
    memcpy(q2, q8, sizeof(q2));
    p1 = p8[0];
    q1 = q8[0];

    blstp2_8x_to_vec8x(&vp8, (const blst_p2_8x *)p8);
    blstp2_8x_to_vec8x(&vq8, (const blst_p2_8x *)q8);
    p2_4x_to_vec4x2x1(vp4.x, vp4.y, vp4.z, &p4);
    p2_4x_to_vec4x2x1(vq4.x, vq4.y, vq4.z, &q4);
    p2_pair_to_2x_local(&vp2, p2);
    p2_pair_to_2x_local(&vq2, q2);
    p2_to_vec2x2x2(vp1.xy, vp1.zz, &p1);
    p2_to_vec2x2x2(vq1.xy, vq1.zz, &q1);
    blstp2_affines_to_vec8x_n(&vqa8, qa8, 8);

    LOAD_CACHE(pointe2_v8x_add(&vs8, &vp8, &vq8), warm);
    MEASURE_CYCLES(do { pointe2_v8x_add(&vs8, &vp8, &vq8); bench_sink ^= sink_fp8_lane0(&vs8.x[0]); } while (0), iter, c);
    LOAD_CACHE(for (i = 0; i < 8; i++) blst_p2_add(&s8[i], &p8[i], &q8[i]), warm);
    MEASURE_CYCLES(do { for (i = 0; i < 8; i++) blst_p2_add(&s8[i], &p8[i], &q8[i]); bench_sink ^= s8[0].x.fp[0].l[0]; } while (0), iter, r);
    PRINT_BENCH("e2_add_8x", 8, c, r);

    LOAD_CACHE(pointe2_add_4x(&vs4, &vp4, &vq4), warm);
    MEASURE_CYCLES(do { pointe2_add_4x(&vs4, &vp4, &vq4); bench_sink ^= sink_fp8_lane0(&vs4.x[0]); } while (0), iter, c);
    LOAD_CACHE(for (i = 0; i < 4; i++) blst_p2_add(&s4[i], &p4[i], &q4[i]), warm);
    MEASURE_CYCLES(do { for (i = 0; i < 4; i++) blst_p2_add(&s4[i], &p4[i], &q4[i]); bench_sink ^= s4[0].x.fp[0].l[0]; } while (0), iter, r);
    PRINT_BENCH("e2_add_4x", 4, c, r);

    LOAD_CACHE(pointe2_add_2x(&vs2, &vp2, &vq2), warm);
    MEASURE_CYCLES(do { pointe2_add_2x(&vs2, &vp2, &vq2); bench_sink ^= sink_fp8_lane0(vs2.xy); } while (0), iter, c);
    LOAD_CACHE(for (i = 0; i < 2; i++) blst_p2_add(&s2[i], &p2[i], &q2[i]), warm);
    MEASURE_CYCLES(do { for (i = 0; i < 2; i++) blst_p2_add(&s2[i], &p2[i], &q2[i]); bench_sink ^= s2[0].x.fp[0].l[0]; } while (0), iter, r);
    PRINT_BENCH("e2_add_2x", 2, c, r);

    LOAD_CACHE(pointe2_add_v3(&vs1, &vp1, &vq1), warm);
    MEASURE_CYCLES(do { pointe2_add_v3(&vs1, &vp1, &vq1); bench_sink ^= sink_fp8_lane0(vs1.xy); } while (0), iter, c);
    LOAD_CACHE(blst_p2_add(&s1, &p1, &q1), warm);
    MEASURE_CYCLES(do { blst_p2_add(&s1, &p1, &q1); bench_sink ^= s1.x.fp[0].l[0]; } while (0), iter, r);
    PRINT_BENCH("e2_add_1x", 1, c, r);

    LOAD_CACHE(pointe2_v8x_double(&vs8, &vp8), warm);
    MEASURE_CYCLES(do { pointe2_v8x_double(&vs8, &vp8); bench_sink ^= sink_fp8_lane0(&vs8.x[0]); } while (0), iter, c);
    LOAD_CACHE(for (i = 0; i < 8; i++) blst_p2_double(&s8[i], &p8[i]), warm);
    MEASURE_CYCLES(do { for (i = 0; i < 8; i++) blst_p2_double(&s8[i], &p8[i]); bench_sink ^= s8[0].x.fp[0].l[0]; } while (0), iter, r);
    PRINT_BENCH("e2_dbl_8x", 8, c, r);

    LOAD_CACHE(pointe2_double_4x(&vs4, &vp4), warm);
    MEASURE_CYCLES(do { pointe2_double_4x(&vs4, &vp4); bench_sink ^= sink_fp8_lane0(&vs4.x[0]); } while (0), iter, c);
    LOAD_CACHE(for (i = 0; i < 4; i++) blst_p2_double(&s4[i], &p4[i]), warm);
    MEASURE_CYCLES(do { for (i = 0; i < 4; i++) blst_p2_double(&s4[i], &p4[i]); bench_sink ^= s4[0].x.fp[0].l[0]; } while (0), iter, r);
    PRINT_BENCH("e2_dbl_4x", 4, c, r);

    LOAD_CACHE(pointe2_double_2x(&vs2, &vp2), warm);
    MEASURE_CYCLES(do { pointe2_double_2x(&vs2, &vp2); bench_sink ^= sink_fp8_lane0(vs2.xy); } while (0), iter, c);
    LOAD_CACHE(for (i = 0; i < 2; i++) blst_p2_double(&s2[i], &p2[i]), warm);
    MEASURE_CYCLES(do { for (i = 0; i < 2; i++) blst_p2_double(&s2[i], &p2[i]); bench_sink ^= s2[0].x.fp[0].l[0]; } while (0), iter, r);
    PRINT_BENCH("e2_dbl_2x", 2, c, r);

    LOAD_CACHE(pointe2_double_v3(&vs1, &vp1), warm);
    MEASURE_CYCLES(do { pointe2_double_v3(&vs1, &vp1); bench_sink ^= sink_fp8_lane0(vs1.xy); } while (0), iter, c);
    LOAD_CACHE(blst_p2_double(&s1, &p1), warm);
    MEASURE_CYCLES(do { blst_p2_double(&s1, &p1); bench_sink ^= s1.x.fp[0].l[0]; } while (0), iter, r);
    PRINT_BENCH("e2_dbl_1x", 1, c, r);

    LOAD_CACHE(pointe2_v8x_dadd(&vs8, &vp8, &vq8), warm);
    MEASURE_CYCLES(do { pointe2_v8x_dadd(&vs8, &vp8, &vq8); bench_sink ^= sink_fp8_lane0(&vs8.x[0]); } while (0), iter, c);
    LOAD_CACHE(for (i = 0; i < 8; i++) blst_p2_add_or_double(&s8[i], &p8[i], &q8[i], NULL), warm);
    MEASURE_CYCLES(do { for (i = 0; i < 8; i++) blst_p2_add_or_double(&s8[i], &p8[i], &q8[i], NULL); bench_sink ^= s8[0].x.fp[0].l[0]; } while (0), iter, r);
    PRINT_BENCH("e2_dadd_8x", 8, c, r);

    LOAD_CACHE(pointe2_dadd_4x(&vs4, &vp4, &vq4), warm);
    MEASURE_CYCLES(do { pointe2_dadd_4x(&vs4, &vp4, &vq4); bench_sink ^= sink_fp8_lane0(&vs4.x[0]); } while (0), iter, c);
    LOAD_CACHE(for (i = 0; i < 4; i++) blst_p2_add_or_double(&s4[i], &p4[i], &q4[i], NULL), warm);
    MEASURE_CYCLES(do { for (i = 0; i < 4; i++) blst_p2_add_or_double(&s4[i], &p4[i], &q4[i], NULL); bench_sink ^= s4[0].x.fp[0].l[0]; } while (0), iter, r);
    PRINT_BENCH("e2_dadd_4x", 4, c, r);

    LOAD_CACHE(pointe2_dadd_2x(&vs2, &vp2, &vq2), warm);
    MEASURE_CYCLES(do { pointe2_dadd_2x(&vs2, &vp2, &vq2); bench_sink ^= sink_fp8_lane0(vs2.xy); } while (0), iter, c);
    LOAD_CACHE(for (i = 0; i < 2; i++) blst_p2_add_or_double(&s2[i], &p2[i], &q2[i], NULL), warm);
    MEASURE_CYCLES(do { for (i = 0; i < 2; i++) blst_p2_add_or_double(&s2[i], &p2[i], &q2[i], NULL); bench_sink ^= s2[0].x.fp[0].l[0]; } while (0), iter, r);
    PRINT_BENCH("e2_dadd_2x", 2, c, r);

    LOAD_CACHE(pointe2_dadd_v3(&vs1, &vp1, &vq1), warm);
    MEASURE_CYCLES(do { pointe2_dadd_v3(&vs1, &vp1, &vq1); bench_sink ^= sink_fp8_lane0(vs1.xy); } while (0), iter, c);
    LOAD_CACHE(blst_p2_add_or_double(&s1, &p1, &q1, NULL), warm);
    MEASURE_CYCLES(do { blst_p2_add_or_double(&s1, &p1, &q1, NULL); bench_sink ^= s1.x.fp[0].l[0]; } while (0), iter, r);
    PRINT_BENCH("e2_dadd_1x", 1, c, r);

    LOAD_CACHE(pointe2_v8x_dadd_affine(&vs8, &vp8, &vqa8), warm);
    MEASURE_CYCLES(do { pointe2_v8x_dadd_affine(&vs8, &vp8, &vqa8); bench_sink ^= sink_fp8_lane0(&vs8.x[0]); } while (0), iter, c);
    LOAD_CACHE(for (i = 0; i < 8; i++) blst_p2_add_or_double_affine(&s8[i], &p8[i], &qa8[i]), warm);
    MEASURE_CYCLES(do { for (i = 0; i < 8; i++) blst_p2_add_or_double_affine(&s8[i], &p8[i], &qa8[i]); bench_sink ^= s8[0].x.fp[0].l[0]; } while (0), iter, r);
    PRINT_BENCH("e2_mixdadd_8x", 8, c, r);
}

static void bench_line_ops(int iter)
{
    blst_p2 t8[8], q8[8], r8[8], tout8[8];
    blst_p2_affine qa8[8];
    vec384fp6 line8[8], sline8[8];
    blst_p2 t4[4], q4[4], r4[4], tout4[4];
    blst_p2_affine qa4[4];
    vec384fp6 line4[4], sline4[4];
    blst_p2 t2[2], q2[2], r2[2], tout2[2];
    blst_p2_affine qa2[2];
    vec384fp6 line2[2], sline2[2];
    blst_p2 t1, q1, r1, tout1;
    blst_p2_affine qa1;
    vec384fp6 line1, sline1;
    uint64_t c, r;
    int i;
    int warm = warmup_from_iter(iter);

    make_g2_points(t8, 8, 0x7000u);
    make_g2_points(q8, 8, 0x7100u);
    make_g2_points(r8, 8, 0x7200u);
    make_g2_affines(qa8, q8, 8);
    memcpy(t4, t8, sizeof(t4));
    memcpy(q4, q8, sizeof(q4));
    memcpy(r4, r8, sizeof(r4));
    memcpy(qa4, qa8, sizeof(qa4));
    memcpy(t2, t8, sizeof(t2));
    memcpy(q2, q8, sizeof(q2));
    memcpy(r2, r8, sizeof(r2));
    memcpy(qa2, qa8, sizeof(qa2));
    t1 = t8[0];
    q1 = q8[0];
    r1 = r8[0];
    qa1 = qa8[0];

    LOAD_CACHE(line_dbl_8x(line8, t8, q8), warm);
    MEASURE_CYCLES(do { memcpy(tout8, t8, sizeof(t8)); line_dbl_8x(line8, tout8, q8); bench_sink ^= line8[0][0][0][0]; } while (0), iter, c);
    LOAD_CACHE(for (i = 0; i < 8; i++) { tout8[i] = t8[i]; blst_line_dbl_scalar(sline8[i], &tout8[i], &q8[i]); }, warm);
    MEASURE_CYCLES(do { for (i = 0; i < 8; i++) { tout8[i] = t8[i]; blst_line_dbl_scalar(sline8[i], &tout8[i], &q8[i]); } bench_sink ^= sline8[0][0][0][0]; } while (0), iter, r);
    PRINT_BENCH("line_dbl_8x", 8, c, r);

    LOAD_CACHE(line_add_8x(line8, t8, r8, qa8), warm);
    MEASURE_CYCLES(do { memcpy(tout8, t8, sizeof(t8)); line_add_8x(line8, tout8, r8, qa8); bench_sink ^= line8[0][0][0][0]; } while (0), iter, c);
    LOAD_CACHE(for (i = 0; i < 8; i++) { tout8[i] = t8[i]; blst_line_add_scalar(sline8[i], &tout8[i], &r8[i], &qa8[i]); }, warm);
    MEASURE_CYCLES(do { for (i = 0; i < 8; i++) { tout8[i] = t8[i]; blst_line_add_scalar(sline8[i], &tout8[i], &r8[i], &qa8[i]); } bench_sink ^= sline8[0][0][0][0]; } while (0), iter, r);
    PRINT_BENCH("line_add_8x", 8, c, r);

    LOAD_CACHE(line_dbl_4x(line4, t4, q4), warm);
    MEASURE_CYCLES(do { memcpy(tout4, t4, sizeof(t4)); line_dbl_4x(line4, tout4, q4); bench_sink ^= line4[0][0][0][0]; } while (0), iter, c);
    LOAD_CACHE(for (i = 0; i < 4; i++) { tout4[i] = t4[i]; blst_line_dbl_scalar(sline4[i], &tout4[i], &q4[i]); }, warm);
    MEASURE_CYCLES(do { for (i = 0; i < 4; i++) { tout4[i] = t4[i]; blst_line_dbl_scalar(sline4[i], &tout4[i], &q4[i]); } bench_sink ^= sline4[0][0][0][0]; } while (0), iter, r);
    PRINT_BENCH("line_dbl_4x", 4, c, r);

    LOAD_CACHE(line_add_4x(line4, t4, r4, qa4), warm);
    MEASURE_CYCLES(do { memcpy(tout4, t4, sizeof(t4)); line_add_4x(line4, tout4, r4, qa4); bench_sink ^= line4[0][0][0][0]; } while (0), iter, c);
    LOAD_CACHE(for (i = 0; i < 4; i++) { tout4[i] = t4[i]; blst_line_add_scalar(sline4[i], &tout4[i], &r4[i], &qa4[i]); }, warm);
    MEASURE_CYCLES(do { for (i = 0; i < 4; i++) { tout4[i] = t4[i]; blst_line_add_scalar(sline4[i], &tout4[i], &r4[i], &qa4[i]); } bench_sink ^= sline4[0][0][0][0]; } while (0), iter, r);
    PRINT_BENCH("line_add_4x", 4, c, r);

    LOAD_CACHE(line_dbl_2x(line2, t2, q2), warm);
    MEASURE_CYCLES(do { memcpy(tout2, t2, sizeof(t2)); line_dbl_2x(line2, tout2, q2); bench_sink ^= line2[0][0][0][0]; } while (0), iter, c);
    LOAD_CACHE(for (i = 0; i < 2; i++) { tout2[i] = t2[i]; blst_line_dbl_scalar(sline2[i], &tout2[i], &q2[i]); }, warm);
    MEASURE_CYCLES(do { for (i = 0; i < 2; i++) { tout2[i] = t2[i]; blst_line_dbl_scalar(sline2[i], &tout2[i], &q2[i]); } bench_sink ^= sline2[0][0][0][0]; } while (0), iter, r);
    PRINT_BENCH("line_dbl_2x", 2, c, r);

    LOAD_CACHE(line_add_2x(line2, t2, r2, qa2), warm);
    MEASURE_CYCLES(do { memcpy(tout2, t2, sizeof(t2)); line_add_2x(line2, tout2, r2, qa2); bench_sink ^= line2[0][0][0][0]; } while (0), iter, c);
    LOAD_CACHE(for (i = 0; i < 2; i++) { tout2[i] = t2[i]; blst_line_add_scalar(sline2[i], &tout2[i], &r2[i], &qa2[i]); }, warm);
    MEASURE_CYCLES(do { for (i = 0; i < 2; i++) { tout2[i] = t2[i]; blst_line_add_scalar(sline2[i], &tout2[i], &r2[i], &qa2[i]); } bench_sink ^= sline2[0][0][0][0]; } while (0), iter, r);
    PRINT_BENCH("line_add_2x", 2, c, r);

    LOAD_CACHE(line_dbl_vector(line1, &t1, &q1), warm);
    MEASURE_CYCLES(do { tout1 = t1; line_dbl_vector(line1, &tout1, &q1); bench_sink ^= line1[0][0][0]; } while (0), iter, c);
    LOAD_CACHE(blst_line_dbl_scalar(sline1, &t1, &q1), warm);
    MEASURE_CYCLES(do { tout1 = t1; blst_line_dbl_scalar(sline1, &tout1, &q1); bench_sink ^= sline1[0][0][0]; } while (0), iter, r);
    PRINT_BENCH("line_dbl_1x", 1, c, r);

    LOAD_CACHE(line_add_vector(line1, &t1, &r1, &qa1), warm);
    MEASURE_CYCLES(do { tout1 = t1; line_add_vector(line1, &tout1, &r1, &qa1); bench_sink ^= line1[0][0][0]; } while (0), iter, c);
    LOAD_CACHE(blst_line_add_scalar(sline1, &t1, &r1, &qa1), warm);
    MEASURE_CYCLES(do { tout1 = t1; blst_line_add_scalar(sline1, &tout1, &r1, &qa1); bench_sink ^= sline1[0][0][0]; } while (0), iter, r);
    PRINT_BENCH("line_add_1x", 1, c, r);
}

static void make_g2_u_inputs(vec384x *out, int n)
{
    int i;
    for (i = 0; i < n; i++)
    {
        unsigned char msg[32];
        vec384 u[4];
        static const unsigned char dst[] = "LOWLEVEL_BENCH_U_G2";
        seed_bytes(msg, 0xabc000u + (uint64_t)i);
        hash_to_field(u, 4, NULL, 0, msg, sizeof(msg), dst, sizeof(dst) - 1);
        memcpy(out[i][0], u[0], sizeof(vec384));
        memcpy(out[i][1], u[1], sizeof(vec384));
    }
}

static void make_fp_inputs(blst_fp *out, int n)
{
    blst_p1 p[8];
    int i;
    make_g1_points(p, n, 0x6600u);
    for (i = 0; i < n; i++)
        memcpy(out[i].l, p[i].x.l, sizeof(out[i].l));
}

static void make_fp12_inputs(blst_fp12 *a, vec384fp6 *line, int n)
{
    blst_p2 p[8];
    int i;
    make_g2_points(p, n, 0x5500u);
    memset(a, 0, (size_t)n * sizeof(*a));
    memset(line, 0, (size_t)n * sizeof(*line));
    for (i = 0; i < n; i++)
    {
        memcpy(a[i].fp6[0].fp2[0].fp[0].l, p[i].x.fp[0].l, sizeof(vec384));
        memcpy(a[i].fp6[0].fp2[0].fp[1].l, p[i].x.fp[1].l, sizeof(vec384));
        memcpy(a[i].fp6[0].fp2[1].fp[0].l, p[i].y.fp[0].l, sizeof(vec384));
        memcpy(a[i].fp6[0].fp2[1].fp[1].l, p[i].y.fp[1].l, sizeof(vec384));
        memcpy(a[i].fp6[0].fp2[2].fp[0].l, p[i].z.fp[0].l, sizeof(vec384));
        memcpy(a[i].fp6[0].fp2[2].fp[1].l, p[i].z.fp[1].l, sizeof(vec384));
        memcpy(&a[i].fp6[1], &a[i].fp6[0], sizeof(a[i].fp6[1]));

        memcpy(line[i][0][0], p[i].x.fp[0].l, sizeof(vec384));
        memcpy(line[i][0][1], p[i].x.fp[1].l, sizeof(vec384));
        memcpy(line[i][1][0], p[i].y.fp[0].l, sizeof(vec384));
        memcpy(line[i][1][1], p[i].y.fp[1].l, sizeof(vec384));
        memcpy(line[i][2][0], p[i].z.fp[0].l, sizeof(vec384));
        memcpy(line[i][2][1], p[i].z.fp[1].l, sizeof(vec384));
    }
}

static void bench_misc_ops(int iter)
{
    vec384x u8[8], u4[4], u2[2];
    pointe2_8x map8;
    pointe2_4x map4;
    pointe2_2x2x2 map2;
    blst_p2 sm8[8], sm4[4], sm2[2];
    blst_p2 iso8[8], iso4[4], iso2[2], iso1;
    pointe2_8x viso8;
    pointe2_4x viso4;
    pointe2_2x viso2;
    pointe2_2x2x2w viso1;
    blst_fp in8[8], out8[8], ref8[8], in4[4], out4[4], ref4[4];
    blst_fp12 a8[8], r8[8], s8[8], a4[4], r4[4], s4[4], a2b[2], r2b[2], s2b[2], a1b, r1b, s1b;
    vec384fp6 line8[8], line4[4], line2[2], line1;
    vec384fp12 a2v[2], r2v[2];
    uint64_t c, r;
    int i;
    int warm = warmup_from_iter(iter);

    make_g2_u_inputs(u8, 8);
    memcpy(u4, u8, sizeof(u4));
    memcpy(u2, u8, sizeof(u2));

    // LOAD_CACHE(map_to_isogenous_e2_pointe2_v8x(&map8, u8), warm);
    // MEASURE_CYCLES(do { map_to_isogenous_e2_pointe2_v8x(&map8, u8); bench_sink ^= sink_fp8_lane0(&map8.x[0]); } while (0), iter, c);
    // LOAD_CACHE(for (i = 0; i < 8; i++) map_to_isogenous_E2(&sm8[i], u8[i]), warm);
    // MEASURE_CYCLES(do { for (i = 0; i < 8; i++) map_to_isogenous_E2(&sm8[i], u8[i]); bench_sink ^= sm8[0].x.fp[0].l[0]; } while (0), iter, r);
    // PRINT_BENCH("map_to_isogenous_e2_8x", 8, c, r);

    // LOAD_CACHE(map_to_isogenous_e2_pointe2_4x(&map4, u4), warm);
    // MEASURE_CYCLES(do { map_to_isogenous_e2_pointe2_4x(&map4, u4); bench_sink ^= sink_fp8_lane0(&map4.x[0]); } while (0), iter, c);
    // LOAD_CACHE(for (i = 0; i < 4; i++) map_to_isogenous_E2(&sm4[i], u4[i]), warm);
    // MEASURE_CYCLES(do { for (i = 0; i < 4; i++) map_to_isogenous_E2(&sm4[i], u4[i]); bench_sink ^= sm4[0].x.fp[0].l[0]; } while (0), iter, r);
    // PRINT_BENCH("map_to_isogenous_e2_4x", 4, c, r);

    make_g2_points(iso8, 8, 0x8800u);
    memcpy(iso4, iso8, sizeof(iso4));
    memcpy(iso2, iso8, sizeof(iso2));
    iso1 = iso8[0];
    blstp2_8x_to_vec8x(&viso8, (const blst_p2_8x *)iso8);
    p2_4x_to_vec4x2x1(viso4.x, viso4.y, viso4.z, (const blst_p2_4x *)iso4);

    LOAD_CACHE(isogeny_map_to_e2_pointe2_v8x(&map8, &viso8), warm);
    MEASURE_CYCLES(do { isogeny_map_to_e2_pointe2_v8x(&map8, &viso8); bench_sink ^= sink_fp8_lane0(&map8.x[0]); } while (0), iter, c);
    LOAD_CACHE(for (i = 0; i < 8; i++) isogeny_map_to_E2(&sm8[i], &iso8[i]), warm);
    MEASURE_CYCLES(do { for (i = 0; i < 8; i++) isogeny_map_to_E2(&sm8[i], &iso8[i]); bench_sink ^= sm8[0].x.fp[0].l[0]; } while (0), iter, r);
    PRINT_BENCH("isogeny_map_e2_8x", 8, c, r);

    LOAD_CACHE(isogeny_map_to_e2_pointe2_4x(&viso4, &viso4), warm);
    MEASURE_CYCLES(do { isogeny_map_to_e2_pointe2_4x(&viso4, &viso4); bench_sink ^= sink_fp8_lane0(&viso4.x[0]); } while (0), iter, c);
    LOAD_CACHE(for (i = 0; i < 4; i++) isogeny_map_to_E2(&sm4[i], &iso4[i]), warm);
    MEASURE_CYCLES(do { for (i = 0; i < 4; i++) isogeny_map_to_E2(&sm4[i], &iso4[i]); bench_sink ^= sm4[0].x.fp[0].l[0]; } while (0), iter, r);
    PRINT_BENCH("isogeny_map_e2_4x", 4, c, r);

    LOAD_CACHE(isogeny_map_to_e2_pointe2_2x_2(&viso2, iso2), warm);
    MEASURE_CYCLES(do { isogeny_map_to_e2_pointe2_2x_2(&viso2, iso2); bench_sink ^= sink_fp8_lane0(&viso2.xy[0]); } while (0), iter, c);
    LOAD_CACHE(for (i = 0; i < 2; i++) isogeny_map_to_E2(&sm2[i], &iso2[i]), warm);
    MEASURE_CYCLES(do { for (i = 0; i < 2; i++) isogeny_map_to_E2(&sm2[i], &iso2[i]); bench_sink ^= sm2[0].x.fp[0].l[0]; } while (0), iter, r);
    PRINT_BENCH("isogeny_map_e2_2x", 2, c, r);

    LOAD_CACHE(isogeny_map_to_e2_vec_v1(&viso1, &iso1), warm);
    MEASURE_CYCLES(do { isogeny_map_to_e2_vec_v1(&viso1, &iso1); bench_sink ^= sink_fp8_lane0(&viso1.xy[0]); } while (0), iter, c);
    LOAD_CACHE(isogeny_map_to_E2(&sm8[0], &iso1), warm);
    MEASURE_CYCLES(do { isogeny_map_to_E2(&sm8[0], &iso1); bench_sink ^= sm8[0].x.fp[0].l[0]; } while (0), iter, r);
    PRINT_BENCH("isogeny_map_e2_1x", 1, c, r);

    make_fp_inputs(in8, 8);
    memcpy(in4, in8, sizeof(in4));

    LOAD_CACHE(blst_fp_sqrt_8x(out8, in8), warm);
    MEASURE_CYCLES(do { bench_sink ^= blst_fp_sqrt_8x(out8, in8); bench_sink ^= out8[0].l[0]; } while (0), iter, c);
    LOAD_CACHE(for (i = 0; i < 8; i++) blst_fp_sqrt(&ref8[i], &in8[i]), warm);
    MEASURE_CYCLES(do { for (i = 0; i < 8; i++) blst_fp_sqrt(&ref8[i], &in8[i]); bench_sink ^= ref8[0].l[0]; } while (0), iter, r);
    PRINT_BENCH("fp_sqrt_8x", 8, c, r);

    LOAD_CACHE(blst_fp_sqrt_4x(out4, in4), warm);
    MEASURE_CYCLES(do { bench_sink ^= blst_fp_sqrt_4x(out4, in4); bench_sink ^= out4[0].l[0]; } while (0), iter, c);
    LOAD_CACHE(for (i = 0; i < 4; i++) blst_fp_sqrt(&ref4[i], &in4[i]), warm);
    MEASURE_CYCLES(do { for (i = 0; i < 4; i++) blst_fp_sqrt(&ref4[i], &in4[i]); bench_sink ^= ref4[0].l[0]; } while (0), iter, r);
    PRINT_BENCH("fp_sqrt_4x", 4, c, r);

    make_fp12_inputs(a8, line8, 8);
    memcpy(a4, a8, sizeof(a4));
    memcpy(a2b, a8, sizeof(a2b));
    memcpy(&a1b, &a8[0], sizeof(a1b));
    memcpy(line4, line8, sizeof(line4));
    memcpy(line2, line8, sizeof(line2));
    memcpy(line1, line8[0], sizeof(line1));
    memcpy(a2v, a2b, sizeof(a2v));

    LOAD_CACHE(fp12_sqr_8x1(&r8[0], &a8[0]), warm);
    MEASURE_CYCLES(do { fp12_sqr_8x1(&r8[0], &a8[0]); bench_sink ^= r8[0].fp6[0].fp2[0].fp[0].l[0]; } while (0), iter, c);
    LOAD_CACHE(for (i = 0; i < 8; i++) blst_fp12_sqr(&s8[i], &a8[i]), warm);
    MEASURE_CYCLES(do { for (i = 0; i < 8; i++) blst_fp12_sqr(&s8[i], &a8[i]); bench_sink ^= s8[0].fp6[0].fp2[0].fp[0].l[0]; } while (0), iter, r);
    PRINT_BENCH("fp12_sqr_8x", 8, c, r);

    LOAD_CACHE(fp12_sqr_4x(r4, a4), warm);
    MEASURE_CYCLES(do { fp12_sqr_4x(r4, a4); bench_sink ^= r4[0].fp6[0].fp2[0].fp[0].l[0]; } while (0), iter, c);
    LOAD_CACHE(for (i = 0; i < 4; i++) blst_fp12_sqr(&s4[i], &a4[i]), warm);
    MEASURE_CYCLES(do { for (i = 0; i < 4; i++) blst_fp12_sqr(&s4[i], &a4[i]); bench_sink ^= s4[0].fp6[0].fp2[0].fp[0].l[0]; } while (0), iter, r);
    PRINT_BENCH("fp12_sqr_4x", 4, c, r);

    LOAD_CACHE(sqr_fp12_2x(r2v, a2v), warm);
    MEASURE_CYCLES(do { sqr_fp12_2x(r2v, a2v); bench_sink ^= r2v[0][0][0][0][0]; } while (0), iter, c);
    LOAD_CACHE(for (i = 0; i < 2; i++) blst_fp12_sqr(&s2b[i], &a2b[i]), warm);
    MEASURE_CYCLES(do { for (i = 0; i < 2; i++) blst_fp12_sqr(&s2b[i], &a2b[i]); bench_sink ^= s2b[0].fp6[0].fp2[0].fp[0].l[0]; } while (0), iter, r);
    PRINT_BENCH("fp12_sqr_2x", 2, c, r);

    LOAD_CACHE(fp12_sqr_vector_wrap(&r1b, &a1b), warm);
    MEASURE_CYCLES(do { fp12_sqr_vector_wrap(&r1b, &a1b); bench_sink ^= r1b.fp6[0].fp2[0].fp[0].l[0]; } while (0), iter, c);
    LOAD_CACHE(blst_fp12_sqr(&s1b, &a1b), warm);
    MEASURE_CYCLES(do { blst_fp12_sqr(&s1b, &a1b); bench_sink ^= s1b.fp6[0].fp2[0].fp[0].l[0]; } while (0), iter, r);
    PRINT_BENCH("fp12_sqr_1x", 1, c, r);

    LOAD_CACHE(fp12_mul_by_line_8x(r8, a8, line8), warm);
    MEASURE_CYCLES(do { fp12_mul_by_line_8x(r8, a8, line8); bench_sink ^= r8[0].fp6[0].fp2[0].fp[0].l[0]; } while (0), iter, c);
    LOAD_CACHE(for (i = 0; i < 8; i++) fp12_sparsemul_scalar_wrap(&s8[i], &a8[i], line8[i]), warm);
    MEASURE_CYCLES(do { for (i = 0; i < 8; i++) fp12_sparsemul_scalar_wrap(&s8[i], &a8[i], line8[i]); bench_sink ^= s8[0].fp6[0].fp2[0].fp[0].l[0]; } while (0), iter, r);
    PRINT_BENCH("fp12_sparsemul_8x", 8, c, r);

    LOAD_CACHE(fp12_mul_by_line_4x(r4, a4, line4), warm);
    MEASURE_CYCLES(do { fp12_mul_by_line_4x(r4, a4, line4); bench_sink ^= r4[0].fp6[0].fp2[0].fp[0].l[0]; } while (0), iter, c);
    LOAD_CACHE(for (i = 0; i < 4; i++) fp12_sparsemul_scalar_wrap(&s4[i], &a4[i], line4[i]), warm);
    MEASURE_CYCLES(do { for (i = 0; i < 4; i++) fp12_sparsemul_scalar_wrap(&s4[i], &a4[i], line4[i]); bench_sink ^= s4[0].fp6[0].fp2[0].fp[0].l[0]; } while (0), iter, r);
    PRINT_BENCH("fp12_sparsemul_4x", 4, c, r);

    LOAD_CACHE(fp12_mul_by_line_2x(r2b, a2b, line2), warm);
    MEASURE_CYCLES(do { fp12_mul_by_line_2x(r2b, a2b, line2); bench_sink ^= r2b[0].fp6[0].fp2[0].fp[0].l[0]; } while (0), iter, c);
    LOAD_CACHE(for (i = 0; i < 2; i++) fp12_sparsemul_scalar_wrap(&s2b[i], &a2b[i], line2[i]), warm);
    MEASURE_CYCLES(do { for (i = 0; i < 2; i++) fp12_sparsemul_scalar_wrap(&s2b[i], &a2b[i], line2[i]); bench_sink ^= s2b[0].fp6[0].fp2[0].fp[0].l[0]; } while (0), iter, r);
    PRINT_BENCH("fp12_sparsemul_2x", 2, c, r);

    LOAD_CACHE(fp12_sparsemul_vector_wrap(&r1b, &a1b, line1), warm);
    MEASURE_CYCLES(do { fp12_sparsemul_vector_wrap(&r1b, &a1b, line1); bench_sink ^= r1b.fp6[0].fp2[0].fp[0].l[0]; } while (0), iter, c);
    LOAD_CACHE(fp12_sparsemul_scalar_wrap(&s1b, &a1b, line1), warm);
    MEASURE_CYCLES(do { fp12_sparsemul_scalar_wrap(&s1b, &a1b, line1); bench_sink ^= s1b.fp6[0].fp2[0].fp[0].l[0]; } while (0), iter, r);
    PRINT_BENCH("fp12_sparsemul_1x", 1, c, r);
}

int main(void)
{
    int iter = get_iter_env("BENCH_LOWLEVEL_ITER", 200000);
    int line_iter = get_iter_env("BENCH_LOWLEVEL_LINE_ITER", iter / 2 > 0 ? iter / 2 : 1);

    printf("== lowlevel benchmark (cycles) ==\n");
    printf("iters: lowlevel=%d, line=%d\n", iter, line_iter);

    bench_e1_point_ops(iter);
    bench_e2_point_ops(iter);
    bench_line_ops(line_iter);
    bench_misc_ops(iter);

    printf("bench_sink=%llu\n", (unsigned long long)bench_sink);
    return 0;
}
