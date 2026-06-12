#include "fp12_avx.h"
#include "batch_avx.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern uint64_t read_tsc();

static volatile uint64_t bench_sink;
static void bench_scalar_to_le32(unsigned char out[32], uint64_t seed);
static const vec384 Aprime_E11_bench = {
    TO_LIMB_T(0x2f65aa0e9af5aa51), TO_LIMB_T(0x86464c2d1e8416c3),
    TO_LIMB_T(0xb85ce591b7bd31e2), TO_LIMB_T(0x27e11c91b5f24e7c),
    TO_LIMB_T(0x28376eda6bfc1835), TO_LIMB_T(0x155455c3e5071d85)};

#define LOAD_CACHE(X, ITER)             \
    do                                  \
    {                                   \
        int _i;                         \
        for (_i = 0; _i < (ITER); _i++) \
        {                               \
            X;                          \
        }                               \
    } while (0)

#define MEASURE_CYCLES(X, ITER, OUT)          \
    do                                        \
    {                                         \
        int _i;                               \
        uint64_t _s = read_tsc();             \
        for (_i = 0; _i < (ITER); _i++)       \
        {                                     \
            X;                                \
        }                                     \
        uint64_t _e = read_tsc();             \
        (OUT) = (_e - _s) / (uint64_t)(ITER); \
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

static void make_eth2_signing_roots_8(unsigned char roots[8][32],
                                      const unsigned char *msgs[8],
                                      size_t lens[8])
{
    int lane;
    for (lane = 0; lane < 8; lane++)
    {
        bench_scalar_to_le32(roots[lane], (uint64_t)(0x12340000u + lane));
        msgs[lane] = roots[lane];
        lens[lane] = 32;
    }
}

static void bench_scalar_to_le32(unsigned char out[32], uint64_t seed)
{
    uint64_t x = seed ^ 0x9e3779b97f4a7c15ULL;
    int i;

    for (i = 0; i < 32; i++)
    {
        x = x * 6364136223846793005ULL + 1442695040888963407ULL + (uint64_t)i;
        out[i] = (unsigned char)(x >> 56);
    }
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
        set_channel_4x2w(out->zz, active, ych);
    }
}

static void p1_quad_to_4x_local(pointe1_4x *out, const blst_p1 in[4])
{
    blst_p1_4x tmp;

    memcpy(tmp, in, sizeof(tmp));
    memset(out, 0, sizeof(*out));
    p1_4x_to_vec8x1(out->xy, out->zz, &tmp);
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

static void p2_quad_to_4x_local(pointe2_4x *out, const blst_p2 in[4])
{
    blst_p2_4x tmp;

    memcpy(tmp, in, sizeof(tmp));
    memset(out, 0, sizeof(*out));
    p2_4x_to_vec4x2x1(out->x, out->y, out->z, &tmp);
}

static void p2_2x2x2_to_pair_local(blst_p2 out[2], const pointe2_2x2x2 *in)
{
    uint64_t active[NWORDS];
    int lane;

    memset(out, 0, 2 * sizeof(*out));
    for (lane = 0; lane < 2; lane++)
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

static void make_g1_u_inputs(vec384 u0[8], vec384 u1[8])
{
    static const char *msgs[8] = {
        "u0-msg", "u1-msg", "u2-msg", "u3-msg",
        "u4-msg", "u5-msg", "u6-msg", "u7-msg"};
    static const size_t lens[8] = {6, 6, 6, 6, 6, 6, 6, 6};
    static const char dst[] = "AVX8_BENCH_U_G1";
    int i;

    for (i = 0; i < 8; i++)
    {
        vec384 u[2];
        hash_to_field(u, 2, NULL, 0,
                      (const unsigned char *)msgs[i], lens[i],
                      (const unsigned char *)dst, sizeof(dst) - 1);
        memcpy(u0[i], u[0], sizeof(vec384));
        memcpy(u1[i], u[1], sizeof(vec384));
    }
}

static void bench_hash_to_g2_8x(int iter)
{
    static const unsigned char dst[] = "BLS_SIG_BLS12381G2_XMD:SHA-256_SSWU_RO_POP_";
    unsigned char roots[8][32];
    const unsigned char *msg_ptrs[8];
    size_t msg_lens[8];
    blst_p2 out8[8];
    blst_p2 scalar_out[8];
    uint64_t c8, c1x8;
    int warm = warmup_from_iter(iter);

    make_eth2_signing_roots_8(roots, msg_ptrs, msg_lens);

    LOAD_CACHE(hash_to_g2_8x(out8, msg_ptrs, msg_lens, dst, sizeof(dst) - 1, NULL, NULL), warm);
    MEASURE_CYCLES(
        do {
            hash_to_g2_8x(out8, msg_ptrs, msg_lens, dst, sizeof(dst) - 1, NULL, NULL);
            bench_sink ^= out8[0].x.fp[0].l[0];
        } while (0),
        iter, c8);

    LOAD_CACHE(
        do {
            int lane;
            for (lane = 0; lane < 8; lane++)
                blst_hash_to_g2(&scalar_out[lane], msg_ptrs[lane], msg_lens[lane],
                                dst, sizeof(dst) - 1, NULL, 0);
        } while (0),
        warm);
    MEASURE_CYCLES(
        do {
            int lane;
            for (lane = 0; lane < 8; lane++)
                blst_hash_to_g2(&scalar_out[lane], msg_ptrs[lane], msg_lens[lane],
                                dst, sizeof(dst) - 1, NULL, 0);
            bench_sink ^= scalar_out[0].x.fp[0].l[0];
        } while (0),
        iter, c1x8);

    printf("[bench] hash_to_g2_8x       : %10llu cycles/batch8  (%8.1f cycles/lane)\n",
           (unsigned long long)c8, (double)c8 / 8.0);
    printf("[bench] blst_hash_to_g2 x8  : %10llu cycles/batch8  (%8.1f cycles/lane)\n",
           (unsigned long long)c1x8, (double)c1x8 / 8.0);
    // printf("[bench] hash_to_g2_8x gain  : %10.3fx faster\n",
    //        (double)c1x8 / (double)c8);
}

static void bench_hash_to_g2_4x(int iter)
{
    static const unsigned char m1[] = "m0";
    static const unsigned char m2[] = "lane-1-message";
    static const unsigned char m3[] = {0x11, 0x22, 0x00, 0x44, 0x55, 0x66, 0x77};
    static const unsigned char m4[] = "lane-3-message-with-more-bytes";
    static const unsigned char a1[] = "A";
    static const unsigned char a3[] = "aug-3";
    unsigned char dst[300];
    const unsigned char *msg_ptrs[4];
    const unsigned char *aug_ptrs[4];
    size_t msg_lens[4];
    size_t aug_lens[4];
    blst_p2 out4[4];
    blst_p2 scalar_out[4];
    uint64_t c4, c1x4;
    int i;
    int warm = warmup_from_iter(iter);

    msg_ptrs[0] = m1;
    msg_ptrs[1] = m2;
    msg_ptrs[2] = m3;
    msg_ptrs[3] = m4;

    msg_lens[0] = sizeof(m1) - 1;
    msg_lens[1] = sizeof(m2) - 1;
    msg_lens[2] = sizeof(m3);
    msg_lens[3] = sizeof(m4) - 1;

    aug_ptrs[0] = NULL;
    aug_ptrs[1] = a1;
    aug_ptrs[2] = NULL;
    aug_ptrs[3] = a3;

    aug_lens[0] = 0;
    aug_lens[1] = sizeof(a1) - 1;
    aug_lens[2] = 0;
    aug_lens[3] = sizeof(a3) - 1;

    for (i = 0; i < (int)sizeof(dst); i++)
        dst[i] = (unsigned char)('A' + (i % 26));

    LOAD_CACHE(hash_to_g2_4x(out4, msg_ptrs, msg_lens, dst, sizeof(dst), aug_ptrs, aug_lens), warm);
    MEASURE_CYCLES(
        do {
            hash_to_g2_4x(out4, msg_ptrs, msg_lens, dst, sizeof(dst), aug_ptrs, aug_lens);
            bench_sink ^= out4[0].x.fp[0].l[0];
        } while (0),
        iter, c4);

    LOAD_CACHE(
        do {
            int lane;
            for (lane = 0; lane < 4; lane++)
                blst_hash_to_g2(&scalar_out[lane], msg_ptrs[lane], msg_lens[lane],
                                dst, sizeof(dst), aug_ptrs[lane], aug_lens[lane]);
        } while (0),
        warm);
    MEASURE_CYCLES(
        do {
            int lane;
            for (lane = 0; lane < 4; lane++)
                blst_hash_to_g2(&scalar_out[lane], msg_ptrs[lane], msg_lens[lane],
                                dst, sizeof(dst), aug_ptrs[lane], aug_lens[lane]);
            bench_sink ^= scalar_out[0].x.fp[0].l[0];
        } while (0),
        iter, c1x4);

    printf("[bench] hash_to_g2_4x       : %10llu cycles/batch4  (%8.1f cycles/lane)\n",
           (unsigned long long)c4, (double)c4 / 4.0);
    printf("[bench] blst_hash_to_g2 x4  : %10llu cycles/batch4  (%8.1f cycles/lane)\n",
           (unsigned long long)c1x4, (double)c1x4 / 4.0);
}

static void bench_hash_to_g2_2x(int iter)
{
    static const unsigned char m1[] = "m0";
    static const unsigned char m2[] = "lane-1-message";
    static const unsigned char a1[] = "A";
    unsigned char dst[300];
    const unsigned char *msg_ptrs[2];
    const unsigned char *aug_ptrs[2];
    size_t msg_lens[2];
    size_t aug_lens[2];
    blst_p2 out2[2];
    blst_p2 scalar_out[2];
    uint64_t c2, c1x2;
    int i;
    int warm = warmup_from_iter(iter);

    msg_ptrs[0] = m1;
    msg_ptrs[1] = m2;

    msg_lens[0] = sizeof(m1) - 1;
    msg_lens[1] = sizeof(m2) - 1;

    aug_ptrs[0] = NULL;
    aug_ptrs[1] = a1;

    aug_lens[0] = 0;
    aug_lens[1] = sizeof(a1) - 1;

    for (i = 0; i < (int)sizeof(dst); i++)
        dst[i] = (unsigned char)('A' + (i % 26));

    LOAD_CACHE(hash_to_g2_2x(out2, msg_ptrs, msg_lens, dst, sizeof(dst), aug_ptrs, aug_lens), warm);
    MEASURE_CYCLES(
        do {
            hash_to_g2_2x(out2, msg_ptrs, msg_lens, dst, sizeof(dst), aug_ptrs, aug_lens);
            bench_sink ^= out2[0].x.fp[0].l[0];
        } while (0),
        iter, c2);

    LOAD_CACHE(
        do {
            int lane;
            for (lane = 0; lane < 2; lane++)
                blst_hash_to_g2(&scalar_out[lane], msg_ptrs[lane], msg_lens[lane],
                                dst, sizeof(dst), aug_ptrs[lane], aug_lens[lane]);
        } while (0),
        warm);
    MEASURE_CYCLES(
        do {
            int lane;
            for (lane = 0; lane < 2; lane++)
                blst_hash_to_g2(&scalar_out[lane], msg_ptrs[lane], msg_lens[lane],
                                dst, sizeof(dst), aug_ptrs[lane], aug_lens[lane]);
            bench_sink ^= scalar_out[0].x.fp[0].l[0];
        } while (0),
        iter, c1x2);

    printf("[bench] hash_to_g2_2x       : %10llu cycles/batch2  (%8.1f cycles/lane)\n",
           (unsigned long long)c2, (double)c2 / 2.0);
    printf("[bench] blst_hash_to_g2 x2  : %10llu cycles/batch2  (%8.1f cycles/lane)\n",
           (unsigned long long)c1x2, (double)c1x2 / 2.0);
}

static void bench_hash_to_g2_1x(int iter)
{
    static const unsigned char msg[] = "midlevel-hash-to-g2-1x";
    static const unsigned char aug[] = "A";
    unsigned char dst[300];
    blst_p2 out1;
    blst_p2 scalar_out;
    uint64_t c1v, c1s;
    int i;
    int warm = warmup_from_iter(iter);

    for (i = 0; i < (int)sizeof(dst); i++)
        dst[i] = (unsigned char)('A' + (i % 26));

    LOAD_CACHE(hash_to_g2_vec(&out1, msg, sizeof(msg) - 1, dst, sizeof(dst), aug, sizeof(aug) - 1), warm);
    MEASURE_CYCLES(
        do {
            hash_to_g2_vec(&out1, msg, sizeof(msg) - 1, dst, sizeof(dst), aug, sizeof(aug) - 1);
            bench_sink ^= out1.x.fp[0].l[0];
        } while (0),
        iter, c1v);

    LOAD_CACHE(blst_hash_to_g2(&scalar_out, msg, sizeof(msg) - 1, dst, sizeof(dst), aug, sizeof(aug) - 1), warm);
    MEASURE_CYCLES(
        do {
            blst_hash_to_g2(&scalar_out, msg, sizeof(msg) - 1, dst, sizeof(dst), aug, sizeof(aug) - 1);
            bench_sink ^= scalar_out.x.fp[0].l[0];
        } while (0),
        iter, c1s);

    printf("[bench] hash_to_g2_1x       : %10llu cycles/batch1  (%8.1f cycles/lane)\n",
           (unsigned long long)c1v, (double)c1v);
    printf("[bench] blst_hash_to_g2 x1  : %10llu cycles/batch1  (%8.1f cycles/lane)\n",
           (unsigned long long)c1s, (double)c1s);
}

static void bench_hash_to_g1_8x(int iter)
{
    static const unsigned char dst[] = "BLS_SIG_BLS12381G1_XMD:SHA-256_SSWU_RO_POP_";
    unsigned char roots[8][32];
    const unsigned char *msg_ptrs[8];
    size_t msg_lens[8];
    blst_p1 out8[8];
    blst_p1 scalar_out[8];
    uint64_t c8, c1x8;
    int warm = warmup_from_iter(iter);

    make_eth2_signing_roots_8(roots, msg_ptrs, msg_lens);

    LOAD_CACHE(hash_to_g1_8x(out8, msg_ptrs, msg_lens, dst, sizeof(dst) - 1, NULL, NULL), warm);
    MEASURE_CYCLES(
        do {
            hash_to_g1_8x(out8, msg_ptrs, msg_lens, dst, sizeof(dst) - 1, NULL, NULL);
            bench_sink ^= out8[0].x.l[0];
        } while (0),
        iter, c8);

    LOAD_CACHE(
        do {
            int lane;
            for (lane = 0; lane < 8; lane++)
                blst_hash_to_g1(&scalar_out[lane], msg_ptrs[lane], msg_lens[lane],
                                dst, sizeof(dst) - 1, NULL, 0);
        } while (0),
        warm);
    MEASURE_CYCLES(
        do {
            int lane;
            for (lane = 0; lane < 8; lane++)
                blst_hash_to_g1(&scalar_out[lane], msg_ptrs[lane], msg_lens[lane],
                                dst, sizeof(dst) - 1, NULL, 0);
            bench_sink ^= scalar_out[0].x.l[0];
        } while (0),
        iter, c1x8);

    printf("[bench] hash_to_g1_8x       : %10llu cycles/batch8  (%8.1f cycles/lane)\n",
           (unsigned long long)c8, (double)c8 / 8.0);
    printf("[bench] blst_hash_to_g1 x8  : %10llu cycles/batch8  (%8.1f cycles/lane)\n",
           (unsigned long long)c1x8, (double)c1x8 / 8.0);
    printf("[bench] hash_to_g1_8x gain  : %10.3fx faster\n",
           (double)c1x8 / (double)c8);
}

static void bench_hash_to_field_g1_8x(int iter)
{
    static const unsigned char dst[] = "BLS_SIG_BLS12381G1_XMD:SHA-256_SSWU_RO_POP_";
    unsigned char roots[8][32];
    const unsigned char *msg_ptrs[8];
    size_t msg_lens[8];
    vec384 out8[8][2];
    vec384 scalar_out[8][2];
    uint64_t c8, c1x8;
    int warm = warmup_from_iter(iter);

    make_eth2_signing_roots_8(roots, msg_ptrs, msg_lens);

    LOAD_CACHE(bench_hash_to_field2_8x(out8, msg_ptrs, msg_lens, dst, sizeof(dst) - 1, NULL, NULL), warm);
    MEASURE_CYCLES(
        do {
            bench_hash_to_field2_8x(out8, msg_ptrs, msg_lens, dst, sizeof(dst) - 1, NULL, NULL);
            bench_sink ^= out8[0][0][0];
        } while (0),
        iter, c8);

    LOAD_CACHE(
        do {
            int lane;
            for (lane = 0; lane < 8; lane++)
                hash_to_field(scalar_out[lane], 2, NULL, 0,
                              msg_ptrs[lane], msg_lens[lane], dst, sizeof(dst) - 1);
        } while (0),
        warm);
    MEASURE_CYCLES(
        do {
            int lane;
            for (lane = 0; lane < 8; lane++)
                hash_to_field(scalar_out[lane], 2, NULL, 0,
                              msg_ptrs[lane], msg_lens[lane], dst, sizeof(dst) - 1);
            bench_sink ^= scalar_out[0][0][0];
        } while (0),
        iter, c1x8);

    printf("[bench] hash_to_field_g1_8x : %10llu cycles/batch8  (%8.1f cycles/lane)\n",
           (unsigned long long)c8, (double)c8 / 8.0);
    printf("[bench] hash_to_field g1 x8 : %10llu cycles/batch8  (%8.1f cycles/lane)\n",
           (unsigned long long)c1x8, (double)c1x8 / 8.0);
    printf("[bench] hash_to_field_g1 gain: %9.3fx faster\n",
           (double)c1x8 / (double)c8);
}

static void bench_hash_to_field_g2_8x(int iter)
{
    static const unsigned char dst[] = "BLS_SIG_BLS12381G2_XMD:SHA-256_SSWU_RO_POP_";
    unsigned char roots[8][32];
    const unsigned char *msg_ptrs[8];
    size_t msg_lens[8];
    vec384x u0[8], u1[8];
    vec384 scalar_out[8][4];
    uint64_t c8, c1x8;
    int warm = warmup_from_iter(iter);

    make_eth2_signing_roots_8(roots, msg_ptrs, msg_lens);

    LOAD_CACHE(bench_hash_to_field4_8x(u0, u1, msg_ptrs, msg_lens, dst, sizeof(dst) - 1, NULL, NULL), warm);
    MEASURE_CYCLES(
        do {
            bench_hash_to_field4_8x(u0, u1, msg_ptrs, msg_lens, dst, sizeof(dst) - 1, NULL, NULL);
            bench_sink ^= u0[0][0][0] ^ u1[0][1][0];
        } while (0),
        iter, c8);

    LOAD_CACHE(
        do {
            int lane;
            for (lane = 0; lane < 8; lane++)
                hash_to_field(scalar_out[lane], 4, NULL, 0,
                              msg_ptrs[lane], msg_lens[lane], dst, sizeof(dst) - 1);
        } while (0),
        warm);
    MEASURE_CYCLES(
        do {
            int lane;
            for (lane = 0; lane < 8; lane++)
                hash_to_field(scalar_out[lane], 4, NULL, 0,
                              msg_ptrs[lane], msg_lens[lane], dst, sizeof(dst) - 1);
            bench_sink ^= scalar_out[0][0][0] ^ scalar_out[0][2][0];
        } while (0),
        iter, c1x8);

    printf("[bench] hash_to_field_g2_8x : %10llu cycles/batch8  (%8.1f cycles/lane)\n",
           (unsigned long long)c8, (double)c8 / 8.0);
    printf("[bench] hash_to_field g2 x8 : %10llu cycles/batch8  (%8.1f cycles/lane)\n",
           (unsigned long long)c1x8, (double)c1x8 / 8.0);
    printf("[bench] hash_to_field_g2 gain: %9.3fx faster\n",
           (double)c1x8 / (double)c8);
}

static void bench_expand_message_xmd_8x_only(int iter)
{
    enum
    {
        G1_NELEMS = 2,
        G2_NELEMS = 4,
        L = sizeof(vec384) + 128 / 8,
        G1_LEN = L * G1_NELEMS,
        G2_LEN = L * G2_NELEMS
    };
    static const unsigned char *dst = (const unsigned char *)"BLS_SIG_BLS12381G2_XMD:SHA-256_SSWU_RO_NUL_";
    static const size_t dst_len = 43;
    unsigned char out_g1[8][G1_LEN];
    unsigned char out_g2[8][G2_LEN];
    const unsigned char *msgs[8];
    size_t msg_lens[8];
    unsigned char roots[8][32];
    uint64_t c_g1, c_g2;
    int warm = warmup_from_iter(iter);

    make_eth2_signing_roots_8(roots, msgs, msg_lens);

    LOAD_CACHE(bench_expand_message_xmd_8x(G1_LEN, out_g1, NULL, NULL, msgs, msg_lens, dst, dst_len), warm);
    MEASURE_CYCLES(
        do {
            bench_expand_message_xmd_8x(G1_LEN, out_g1, NULL, NULL, msgs, msg_lens, dst, dst_len);
            bench_sink ^= out_g1[0][0];
        } while (0),
        iter, c_g1);
    printf("[bench] expand_xmd_g1_8x   : %10llu cycles/batch8  (%8.1f cycles/lane)\n",
           (unsigned long long)c_g1, (double)c_g1 / 8.0);

    LOAD_CACHE(bench_expand_message_xmd_8x(G2_LEN, out_g2, NULL, NULL, msgs, msg_lens, dst, dst_len), warm);
    MEASURE_CYCLES(
        do {
            bench_expand_message_xmd_8x(G2_LEN, out_g2, NULL, NULL, msgs, msg_lens, dst, dst_len);
            bench_sink ^= out_g2[0][0];
        } while (0),
        iter, c_g2);
    printf("[bench] expand_xmd_g2_8x   : %10llu cycles/batch8  (%8.1f cycles/lane)\n",
           (unsigned long long)c_g2, (double)c_g2 / 8.0);
}

static void bench_map_to_isogenous_e1_8x(int iter)
{
    vec384 u0[8], u1[8];
    pointe1_8x out8;
    blst_p1 scalar_out[8];
    uint64_t c8, c1x8;
    int warm = warmup_from_iter(iter);

    make_g1_u_inputs(u0, u1);
    (void)u1;

    LOAD_CACHE(map_to_isogenous_e1_pointe1_v8x(&out8, u0), warm);
    MEASURE_CYCLES(
        do {
            map_to_isogenous_e1_pointe1_v8x(&out8, u0);
            bench_sink ^= (uint64_t)_mm_cvtsi128_si64(_mm512_castsi512_si128(out8.x[0]));
        } while (0),
        iter, c8);

    LOAD_CACHE(
        do {
            int lane;
            for (lane = 0; lane < 8; lane++)
                map_to_isogenous_E1((POINTonE13 *)&scalar_out[lane], u0[lane]);
        } while (0),
        warm);
    MEASURE_CYCLES(
        do {
            int lane;
            for (lane = 0; lane < 8; lane++)
                map_to_isogenous_E1((POINTonE13 *)&scalar_out[lane], u0[lane]);
            bench_sink ^= scalar_out[0].x.l[0];
        } while (0),
        iter, c1x8);

    printf("[bench] map_to_isog_e1_8x   : %10llu cycles/batch8  (%8.1f cycles/lane)\n",
           (unsigned long long)c8, (double)c8 / 8.0);
    printf("[bench] map_to_isog_e1 x8   : %10llu cycles/batch8  (%8.1f cycles/lane)\n",
           (unsigned long long)c1x8, (double)c1x8 / 8.0);
}

static void bench_map_to_isogenous_e2_2x(int iter)
{
    vec384 u0[8], u1[8];
    vec384x lane_u[2];
    pointe2_2x2x2 out2;
    blst_p2 scalar_out[2], vec_out[2];
    uint64_t c2, c1x2;
    int warm = warmup_from_iter(iter);

    make_g1_u_inputs(u0, u1);
    for (int lane = 0; lane < 2; lane++)
    {
        memcpy(lane_u[lane][0], u0[lane], sizeof(vec384));
        memcpy(lane_u[lane][1], u1[lane], sizeof(vec384));
    }

    LOAD_CACHE(map_to_isogenous_e2_pointe2_2x(&out2, lane_u), warm);
    MEASURE_CYCLES(
        do {
            map_to_isogenous_e2_pointe2_2x(&out2, lane_u);
            p2_2x2x2_to_pair_local(vec_out, &out2);
            bench_sink ^= vec_out[0].x.fp[0].l[0];
        } while (0),
        iter, c2);

    LOAD_CACHE(
        do {
            int lane;
            for (lane = 0; lane < 2; lane++)
                map_to_isogenous_E2((POINTonE23 *)&scalar_out[lane], lane_u[lane]);
        } while (0),
        warm);
    MEASURE_CYCLES(
        do {
            int lane;
            for (lane = 0; lane < 2; lane++)
                map_to_isogenous_E2((POINTonE23 *)&scalar_out[lane], lane_u[lane]);
            bench_sink ^= scalar_out[0].x.fp[0].l[0];
        } while (0),
        iter, c1x2);

    printf("[bench] map_to_isog_e2_2x   : %10llu cycles/batch2  (%8.1f cycles/lane)\n",
           (unsigned long long)c2, (double)c2 / 2.0);
    printf("[bench] map_to_isog_e2 x2   : %10llu cycles/batch2  (%8.1f cycles/lane)\n",
           (unsigned long long)c1x2, (double)c1x2 / 2.0);
}

static void bench_isogeny_map_to_e1_8x(int iter)
{
    vec384 u0[8], u1[8];
    blst_p1 in_points[8];
    pointe1_8x vin, vout;
    blst_p1 scalar_out[8];
    uint64_t c8, c1x8;
    int i;
    int warm = warmup_from_iter(iter);

    make_g1_u_inputs(u0, u1);
    (void)u1;
    for (i = 0; i < 8; i++)
        map_to_isogenous_E1((POINTonE13 *)&in_points[i], u0[i]);
    blstp1_8x_to_vec8x(&vin, (const blst_p1_8x *)in_points);

    LOAD_CACHE(isogeny_map_to_e1_pointe1_v8x(&vout, &vin), warm);
    MEASURE_CYCLES(
        do {
            isogeny_map_to_e1_pointe1_v8x(&vout, &vin);
            bench_sink ^= (uint64_t)_mm_cvtsi128_si64(_mm512_castsi512_si128(vout.x[0]));
        } while (0),
        iter, c8);

    LOAD_CACHE(
        do {
            int lane;
            for (lane = 0; lane < 8; lane++)
            {
                pointe1_2x2w t;
                isogeny_map_to_e1_vec_v1(&t, &in_points[lane]);
                vec2x2_to_p1(&scalar_out[lane], t.xy, t.zz);
            }
        } while (0),
        warm);
    MEASURE_CYCLES(
        do {
            int lane;
            for (lane = 0; lane < 8; lane++)
            {
                pointe1_2x2w t;
                isogeny_map_to_e1_vec_v1(&t, &in_points[lane]);
                vec2x2_to_p1(&scalar_out[lane], t.xy, t.zz);
            }
            bench_sink ^= scalar_out[0].x.l[0];
        } while (0),
        iter, c1x8);

    printf("[bench] isogeny_map_e1_8x   : %10llu cycles/batch8  (%8.1f cycles/lane)\n",
           (unsigned long long)c8, (double)c8 / 8.0);
    printf("[bench] isogeny_map_e1 x8   : %10llu cycles/batch8  (%8.1f cycles/lane)\n",
           (unsigned long long)c1x8, (double)c1x8 / 8.0);
}

static void bench_isogeny_map_to_e2_2x(int iter)
{
    vec384 u0[8], u1[8];
    blst_p2 in_points[2];
    pointe2_2x2x2 out2;
    blst_p2 scalar_out[2], vec_out[2];
    uint64_t c2, c1x2;
    int i;
    int warm = warmup_from_iter(iter);

    make_g1_u_inputs(u0, u1);
    for (i = 0; i < 2; i++)
    {
        vec384x lane_u;
        memcpy(lane_u[0], u0[i], sizeof(vec384));
        memcpy(lane_u[1], u1[i], sizeof(vec384));
        map_to_isogenous_E2((POINTonE23 *)&in_points[i], lane_u);
    }

    LOAD_CACHE(isogeny_map_to_e2_pointe2_2x(&out2, in_points), warm);
    MEASURE_CYCLES(
        do {
            isogeny_map_to_e2_pointe2_2x(&out2, in_points);
            p2_2x2x2_to_pair_local(vec_out, &out2);
            bench_sink ^= vec_out[0].x.fp[0].l[0];
        } while (0),
        iter, c2);

    LOAD_CACHE(
        do {
            int lane;
            for (lane = 0; lane < 2; lane++)
                isogeny_map_to_E2((POINTonE23 *)&scalar_out[lane], (POINTonE23 *)&in_points[lane]);
        } while (0),
        warm);
    MEASURE_CYCLES(
        do {
            int lane;
            for (lane = 0; lane < 2; lane++)
                isogeny_map_to_E2((POINTonE23 *)&scalar_out[lane], (POINTonE23 *)&in_points[lane]);
            bench_sink ^= scalar_out[0].x.fp[0].l[0];
        } while (0),
        iter, c1x2);

    printf("[bench] isogeny_map_e2_2x   : %10llu cycles/batch2  (%8.1f cycles/lane)\n",
           (unsigned long long)c2, (double)c2 / 2.0);
    printf("[bench] isogeny_map_e2 x2   : %10llu cycles/batch2  (%8.1f cycles/lane)\n",
           (unsigned long long)c1x2, (double)c1x2 / 2.0);
}

static void bench_clear_cofactor_g1_8x(int iter)
{
    vec384 u0[8], u1[8];
    blst_p1 q0, q1, sum;
    blst_p1 in_points[8], scalar_out[8];
    pointe1_2x2w iso, p0, t;
    pointe1_8x vin, vout;
    uint64_t c8, c1x8;
    int i;
    int warm = warmup_from_iter(iter);

    make_g1_u_inputs(u0, u1);
    for (i = 0; i < 8; i++)
    {
        map_to_isogenous_E1((POINTonE13 *)&q0, u0[i]);
        map_to_isogenous_E1((POINTonE13 *)&q1, u1[i]);
        sum = q0;
        blst_p1_add_or_double(&sum, &sum, &q1, Aprime_E11_bench);
        isogeny_map_to_e1_vec_v1(&iso, &sum);
        vec2x2_to_p1(&in_points[i], iso.xy, iso.zz);
    }
    blstp1_8x_to_vec8x(&vin, (const blst_p1_8x *)in_points);

    LOAD_CACHE(clear_cofactor_g1_pointe1_v8x(&vout, &vin), warm);
    MEASURE_CYCLES(
        do {
            clear_cofactor_g1_pointe1_v8x(&vout, &vin);
            bench_sink ^= (uint64_t)_mm_cvtsi128_si64(_mm512_castsi512_si128(vout.x[0]));
        } while (0),
        iter, c8);

    LOAD_CACHE(
        do {
            int lane;
            for (lane = 0; lane < 8; lane++)
            {
                p1_to_vec2x2(p0.xy, p0.zz, &in_points[lane]);
                pointe1_times_minus_z_vec(&t, &p0);
                pointe1_dadd_v1(&t, &t, &p0);
                vec2x2_to_p1(&scalar_out[lane], t.xy, t.zz);
            }
        } while (0),
        warm);
    MEASURE_CYCLES(
        do {
            int lane;
            for (lane = 0; lane < 8; lane++)
            {
                p1_to_vec2x2(p0.xy, p0.zz, &in_points[lane]);
                pointe1_times_minus_z_vec(&t, &p0);
                pointe1_dadd_v1(&t, &t, &p0);
                vec2x2_to_p1(&scalar_out[lane], t.xy, t.zz);
            }
            bench_sink ^= scalar_out[0].x.l[0];
        } while (0),
        iter, c1x8);

    printf("[bench] clear_cofactor_g1_8x: %10llu cycles/batch8  (%8.1f cycles/lane)\n",
           (unsigned long long)c8, (double)c8 / 8.0);
    printf("[bench] clear_cofactor_g1x8 : %10llu cycles/batch8  (%8.1f cycles/lane)\n",
           (unsigned long long)c1x8, (double)c1x8 / 8.0);
}

static void bench_groupcheck_g1_8x(int iter)
{
    static const unsigned char dst[] = "AVX8_BENCH_DST_GRP_G1";
    static const unsigned char *msg_ptrs[8] = {
        (const unsigned char *)"h0", (const unsigned char *)"h1",
        (const unsigned char *)"h2", (const unsigned char *)"h3",
        (const unsigned char *)"h4", (const unsigned char *)"h5",
        (const unsigned char *)"h6", (const unsigned char *)"h7"};
    static const size_t msg_lens[8] = {2, 2, 2, 2, 2, 2, 2, 2};
    blst_p1 points[8];
    uint8_t mask[8];
    uint64_t c8, c1x8;
    int warm = warmup_from_iter(iter);

    hash_to_g1_8x(points, msg_ptrs, msg_lens, dst, sizeof(dst) - 1, NULL, NULL);

    LOAD_CACHE(groupcheck_g1_8x(points, mask), warm);
    MEASURE_CYCLES(
        do {
            groupcheck_g1_8x(points, mask);
            bench_sink ^= (uint64_t)mask[0];
        } while (0),
        iter, c8);

    LOAD_CACHE(
        do {
            int lane;
            for (lane = 0; lane < 8; lane++)
                bench_sink ^= (uint64_t)blst_p1_in_g1(&points[lane]);
        } while (0),
        warm);
    MEASURE_CYCLES(
        do {
            int lane;
            uint8_t acc = 0;
            for (lane = 0; lane < 8; lane++)
                acc ^= (uint8_t)blst_p1_in_g1(&points[lane]);
            bench_sink ^= (uint64_t)acc;
        } while (0),
        iter, c1x8);

    printf("[bench] groupcheck_g1_8x    : %10llu cycles/batch8  (%8.1f cycles/lane)\n",
           (unsigned long long)c8, (double)c8 / 8.0);
    printf("[bench] blst_p1_in_g1 x8     : %10llu cycles/batch8  (%8.1f cycles/lane)\n",
           (unsigned long long)c1x8, (double)c1x8 / 8.0);
}

static void bench_groupcheck_g1_2x(int iter)
{
    static const unsigned char dst[] = "AVX8_BENCH_DST_GRP_G1";
    static const unsigned char *msg_ptrs[8] = {
        (const unsigned char *)"h0", (const unsigned char *)"h1",
        (const unsigned char *)"h2", (const unsigned char *)"h3",
        (const unsigned char *)"h4", (const unsigned char *)"h5",
        (const unsigned char *)"h6", (const unsigned char *)"h7"};
    static const size_t msg_lens[8] = {2, 2, 2, 2, 2, 2, 2, 2};
    blst_p1 points[8];
    uint8_t mask[2];
    uint64_t c2, c1x2;
    int warm = warmup_from_iter(iter);

    hash_to_g1_8x(points, msg_ptrs, msg_lens, dst, sizeof(dst) - 1, NULL, NULL);

    LOAD_CACHE(groupcheck_g1_2x(points, mask), warm);
    MEASURE_CYCLES(
        do {
            groupcheck_g1_2x(points, mask);
            bench_sink ^= (uint64_t)mask[0];
        } while (0),
        iter, c2);

    LOAD_CACHE(
        do {
            int lane;
            for (lane = 0; lane < 2; lane++)
                bench_sink ^= (uint64_t)blst_p1_in_g1(&points[lane]);
        } while (0),
        warm);
    MEASURE_CYCLES(
        do {
            int lane;
            uint8_t acc = 0;
            for (lane = 0; lane < 2; lane++)
                acc ^= (uint8_t)blst_p1_in_g1(&points[lane]);
            bench_sink ^= (uint64_t)acc;
        } while (0),
        iter, c1x2);

    printf("[bench] groupcheck_g1_2x    : %10llu cycles/batch2  (%8.1f cycles/lane)\n",
           (unsigned long long)c2, (double)c2 / 2.0);
    printf("[bench] blst_p1_in_g1 x2     : %10llu cycles/batch2  (%8.1f cycles/lane)\n",
           (unsigned long long)c1x2, (double)c1x2 / 2.0);
}

static void bench_groupcheck_g1_1x(int iter)
{
    static const unsigned char dst[] = "AVX8_BENCH_DST_GRP_G1";
    static const unsigned char *msg = (const unsigned char *)"h0";
    blst_p1 point;
    uint64_t c1v, c1s;
    int warm = warmup_from_iter(iter);

    hash_to_g1_vec(&point, msg, 2, dst, sizeof(dst) - 1, NULL, 0);

    LOAD_CACHE(bench_sink ^= (uint64_t)groupcheck_g1_vec(&point), warm);
    MEASURE_CYCLES(
        do {
            bench_sink ^= (uint64_t)groupcheck_g1_vec(&point);
        } while (0),
        iter, c1v);

    LOAD_CACHE(bench_sink ^= (uint64_t)blst_p1_in_g1(&point), warm);
    MEASURE_CYCLES(
        do {
            bench_sink ^= (uint64_t)blst_p1_in_g1(&point);
        } while (0),
        iter, c1s);

    printf("[bench] groupcheck_g1_1x    : %10llu cycles/batch1  (%8.1f cycles/lane)\n",
           (unsigned long long)c1v, (double)c1v);
    printf("[bench] blst_p1_in_g1 x1     : %10llu cycles/batch1  (%8.1f cycles/lane)\n",
           (unsigned long long)c1s, (double)c1s);
}

static void bench_groupcheck_g1_4x(int iter)
{
    static const unsigned char dst[] = "AVX8_BENCH_DST_GRP_G1";
    static const unsigned char *msg_ptrs[8] = {
        (const unsigned char *)"h0", (const unsigned char *)"h1",
        (const unsigned char *)"h2", (const unsigned char *)"h3",
        (const unsigned char *)"h4", (const unsigned char *)"h5",
        (const unsigned char *)"h6", (const unsigned char *)"h7"};
    static const size_t msg_lens[8] = {2, 2, 2, 2, 2, 2, 2, 2};
    blst_p1 points[8];
    uint8_t mask[4];
    uint64_t c4, c1x4;
    int warm = warmup_from_iter(iter);

    hash_to_g1_8x(points, msg_ptrs, msg_lens, dst, sizeof(dst) - 1, NULL, NULL);

    LOAD_CACHE(groupcheck_g1_4x(points, mask), warm);
    MEASURE_CYCLES(
        do {
            groupcheck_g1_4x(points, mask);
            bench_sink ^= (uint64_t)mask[0];
        } while (0),
        iter, c4);

    LOAD_CACHE(
        do {
            int lane;
            for (lane = 0; lane < 4; lane++)
                bench_sink ^= (uint64_t)blst_p1_in_g1(&points[lane]);
        } while (0),
        warm);
    MEASURE_CYCLES(
        do {
            int lane;
            uint8_t acc = 0;
            for (lane = 0; lane < 4; lane++)
                acc ^= (uint8_t)blst_p1_in_g1(&points[lane]);
            bench_sink ^= (uint64_t)acc;
        } while (0),
        iter, c1x4);

    printf("[bench] groupcheck_g1_4x    : %10llu cycles/batch4  (%8.1f cycles/lane)\n",
           (unsigned long long)c4, (double)c4 / 4.0);
    printf("[bench] blst_p1_in_g1 x4     : %10llu cycles/batch4  (%8.1f cycles/lane)\n",
           (unsigned long long)c1x4, (double)c1x4 / 4.0);
}

static void bench_groupcheck_g2_8x(int iter)
{
    static const unsigned char dst[] = "AVX8_BENCH_DST_GRP";
    static const unsigned char *msg_ptrs[8] = {
        (const unsigned char *)"g0", (const unsigned char *)"g1",
        (const unsigned char *)"g2", (const unsigned char *)"g3",
        (const unsigned char *)"g4", (const unsigned char *)"g5",
        (const unsigned char *)"g6", (const unsigned char *)"g7"};
    static const size_t msg_lens[8] = {2, 2, 2, 2, 2, 2, 2, 2};
    blst_p2 points[8];
    uint8_t mask[8];
    uint64_t c8, c1x8;
    int i;
    int warm = warmup_from_iter(iter);

    hash_to_g2_8x(points, msg_ptrs, msg_lens, dst, sizeof(dst) - 1, NULL, NULL);

    LOAD_CACHE(groupcheck_g2_8x(points, mask), warm);
    MEASURE_CYCLES(
        do {
            groupcheck_g2_8x(points, mask);
            bench_sink ^= (uint64_t)mask[0];
        } while (0),
        iter, c8);

    LOAD_CACHE(
        do {
            int lane;
            for (lane = 0; lane < 8; lane++)
                bench_sink ^= (uint64_t)blst_p2_in_g2(&points[lane]);
        } while (0),
        warm);
    MEASURE_CYCLES(
        do {
            int lane;
            uint8_t acc = 0;
            for (lane = 0; lane < 8; lane++)
                acc ^= (uint8_t)blst_p2_in_g2(&points[lane]);
            bench_sink ^= (uint64_t)acc;
        } while (0),
        iter, c1x8);

    printf("[bench] groupcheck_g2_8x    : %10llu cycles/batch8  (%8.1f cycles/lane)\n",
           (unsigned long long)c8, (double)c8 / 8.0);
    printf("[bench] blst_p2_in_g2 x8     : %10llu cycles/batch8  (%8.1f cycles/lane)\n",
           (unsigned long long)c1x8, (double)c1x8 / 8.0);
}

static void bench_groupcheck_g2_2x(int iter)
{
    static const unsigned char dst[] = "AVX8_BENCH_DST_GRP";
    static const unsigned char *msg_ptrs[8] = {
        (const unsigned char *)"g0", (const unsigned char *)"g1",
        (const unsigned char *)"g2", (const unsigned char *)"g3",
        (const unsigned char *)"g4", (const unsigned char *)"g5",
        (const unsigned char *)"g6", (const unsigned char *)"g7"};
    static const size_t msg_lens[8] = {2, 2, 2, 2, 2, 2, 2, 2};
    blst_p2 points[8];
    uint8_t mask[2];
    uint64_t c2, c1x2;
    int warm = warmup_from_iter(iter);

    hash_to_g2_8x(points, msg_ptrs, msg_lens, dst, sizeof(dst) - 1, NULL, NULL);

    LOAD_CACHE(groupcheck_g2_2x(points, mask), warm);
    MEASURE_CYCLES(
        do {
            groupcheck_g2_2x(points, mask);
            bench_sink ^= (uint64_t)mask[0];
        } while (0),
        iter, c2);

    LOAD_CACHE(
        do {
            int lane;
            for (lane = 0; lane < 2; lane++)
                bench_sink ^= (uint64_t)blst_p2_in_g2(&points[lane]);
        } while (0),
        warm);
    MEASURE_CYCLES(
        do {
            int lane;
            uint8_t acc = 0;
            for (lane = 0; lane < 2; lane++)
                acc ^= (uint8_t)blst_p2_in_g2(&points[lane]);
            bench_sink ^= (uint64_t)acc;
        } while (0),
        iter, c1x2);

    printf("[bench] groupcheck_g2_2x    : %10llu cycles/batch2  (%8.1f cycles/lane)\n",
           (unsigned long long)c2, (double)c2 / 2.0);
    printf("[bench] blst_p2_in_g2 x2     : %10llu cycles/batch2  (%8.1f cycles/lane)\n",
           (unsigned long long)c1x2, (double)c1x2 / 2.0);
}

static void bench_groupcheck_g2_1x(int iter)
{
    static const unsigned char dst[] = "AVX8_BENCH_DST_GRP";
    static const unsigned char *msg = (const unsigned char *)"g0";
    blst_p2 point;
    uint64_t c1v, c1s;
    int warm = warmup_from_iter(iter);

    hash_to_g2_vec(&point, msg, 2, dst, sizeof(dst) - 1, NULL, 0);

    LOAD_CACHE(bench_sink ^= (uint64_t)groupcheck_g2_vec(&point), warm);
    MEASURE_CYCLES(
        do {
            bench_sink ^= (uint64_t)groupcheck_g2_vec(&point);
        } while (0),
        iter, c1v);

    LOAD_CACHE(bench_sink ^= (uint64_t)blst_p2_in_g2(&point), warm);
    MEASURE_CYCLES(
        do {
            bench_sink ^= (uint64_t)blst_p2_in_g2(&point);
        } while (0),
        iter, c1s);

    printf("[bench] groupcheck_g2_1x    : %10llu cycles/batch1  (%8.1f cycles/lane)\n",
           (unsigned long long)c1v, (double)c1v);
    printf("[bench] blst_p2_in_g2 x1     : %10llu cycles/batch1  (%8.1f cycles/lane)\n",
           (unsigned long long)c1s, (double)c1s);
}

static void bench_groupcheck_g2_4x(int iter)
{
    static const unsigned char dst[] = "AVX8_BENCH_DST_GRP";
    static const unsigned char *msg_ptrs[8] = {
        (const unsigned char *)"g0", (const unsigned char *)"g1",
        (const unsigned char *)"g2", (const unsigned char *)"g3",
        (const unsigned char *)"g4", (const unsigned char *)"g5",
        (const unsigned char *)"g6", (const unsigned char *)"g7"};
    static const size_t msg_lens[8] = {2, 2, 2, 2, 2, 2, 2, 2};
    blst_p2 points[8];
    uint8_t mask[4];
    uint64_t c4, c1x4;
    int warm = warmup_from_iter(iter);

    hash_to_g2_8x(points, msg_ptrs, msg_lens, dst, sizeof(dst) - 1, NULL, NULL);

    LOAD_CACHE(groupcheck_g2_4x(points, mask), warm);
    MEASURE_CYCLES(
        do {
            groupcheck_g2_4x(points, mask);
            bench_sink ^= (uint64_t)mask[0];
        } while (0),
        iter, c4);

    LOAD_CACHE(
        do {
            int lane;
            for (lane = 0; lane < 4; lane++)
                bench_sink ^= (uint64_t)blst_p2_in_g2(&points[lane]);
        } while (0),
        warm);
    MEASURE_CYCLES(
        do {
            int lane;
            uint8_t acc = 0;
            for (lane = 0; lane < 4; lane++)
                acc ^= (uint8_t)blst_p2_in_g2(&points[lane]);
            bench_sink ^= (uint64_t)acc;
        } while (0),
        iter, c1x4);

    printf("[bench] groupcheck_g2_4x    : %10llu cycles/batch4  (%8.1f cycles/lane)\n",
           (unsigned long long)c4, (double)c4 / 4.0);
    printf("[bench] blst_p2_in_g2 x4     : %10llu cycles/batch4  (%8.1f cycles/lane)\n",
           (unsigned long long)c1x4, (double)c1x4 / 4.0);
}

static void bench_scalar_mul_g1_2x(int iter)
{
    static const unsigned char dst[] = "AVX8_BENCH_DST_MUL_G1";
    static const unsigned char *msg_ptrs[8] = {
        (const unsigned char *)"m0", (const unsigned char *)"m1",
        (const unsigned char *)"m2", (const unsigned char *)"m3",
        (const unsigned char *)"m4", (const unsigned char *)"m5",
        (const unsigned char *)"m6", (const unsigned char *)"m7"};
    static const size_t msg_lens[8] = {2, 2, 2, 2, 2, 2, 2, 2};
    blst_p1 points[8];
    byte scalar_bytes[8][32];
    const byte *scalar_ptrs[8];
    pointe1_2x vin, vout;
    blst_p1 scalar_out[2];
    uint64_t c2, c1x2;
    int lane;
    int warm = warmup_from_iter(iter);

    hash_to_g1_8x(points, msg_ptrs, msg_lens, dst, sizeof(dst) - 1, NULL, NULL);
    for (lane = 0; lane < 8; lane++)
    {
        bench_scalar_to_le32(scalar_bytes[lane], (uint64_t)(0x1100 + lane));
        scalar_ptrs[lane] = scalar_bytes[lane];
    }
    p1_pair_to_2x_local(&vin, points);

    LOAD_CACHE(pointe1_2x_mult_w5(&vout, &vin, scalar_ptrs, 64), warm);
    MEASURE_CYCLES(
        do {
            pointe1_2x_mult_w5(&vout, &vin, scalar_ptrs, 64);
            bench_sink ^= (uint64_t)_mm_cvtsi128_si64(_mm512_castsi512_si128(vout.xy[0]));
        } while (0),
        iter, c2);

    LOAD_CACHE(
        do {
            for (lane = 0; lane < 2; lane++)
                blst_p1_mult(&scalar_out[lane], &points[lane], scalar_ptrs[lane], 64);
        } while (0),
        warm);
    MEASURE_CYCLES(
        do {
            for (lane = 0; lane < 2; lane++)
                blst_p1_mult(&scalar_out[lane], &points[lane], scalar_ptrs[lane], 64);
            bench_sink ^= scalar_out[0].x.l[0];
        } while (0),
        iter, c1x2);

    printf("[bench] scalar_mul_g1_2x    : %10llu cycles/batch2  (%8.1f cycles/lane)\n",
           (unsigned long long)c2, (double)c2 / 2.0);
    printf("[bench] blst_p1_mult x2     : %10llu cycles/batch2  (%8.1f cycles/lane)\n",
           (unsigned long long)c1x2, (double)c1x2 / 2.0);
}

static void bench_scalar_mul_g1_1x(int iter)
{
    static const unsigned char dst[] = "AVX8_BENCH_DST_MUL_G1";
    static const unsigned char *msg = (const unsigned char *)"m0";
    blst_p1 point;
    byte scalar_bytes[32];
    blst_p1 scalar_out;
    pointe1_2x2w vin, vout;
    uint64_t c1v, c1s;
    int warm = warmup_from_iter(iter);

    hash_to_g1_vec(&point, msg, 2, dst, sizeof(dst) - 1, NULL, 0);
    bench_scalar_to_le32(scalar_bytes, 0x1001);
    p1_to_vec2x2(vin.xy, vin.zz, &point);

    LOAD_CACHE(pointe1_mult_w5_vec(&vout, &vin, scalar_bytes, 64), warm);
    MEASURE_CYCLES(
        do {
            pointe1_mult_w5_vec(&vout, &vin, scalar_bytes, 64);
            bench_sink ^= sink_fp4_lane0(vout.xy);
        } while (0),
        iter, c1v);

    LOAD_CACHE(blst_p1_mult(&scalar_out, &point, scalar_bytes, 64), warm);
    MEASURE_CYCLES(
        do {
            blst_p1_mult(&scalar_out, &point, scalar_bytes, 64);
            bench_sink ^= scalar_out.x.l[0];
        } while (0),
        iter, c1s);

    printf("[bench] scalar_mul_g1_1x    : %10llu cycles/batch1  (%8.1f cycles/lane)\n",
           (unsigned long long)c1v, (double)c1v);
    printf("[bench] blst_p1_mult x1     : %10llu cycles/batch1  (%8.1f cycles/lane)\n",
           (unsigned long long)c1s, (double)c1s);
}

static void bench_scalar_mul_g1_4x(int iter)
{
    static const unsigned char dst[] = "AVX8_BENCH_DST_MUL_G1";
    static const unsigned char *msg_ptrs[8] = {
        (const unsigned char *)"m0", (const unsigned char *)"m1",
        (const unsigned char *)"m2", (const unsigned char *)"m3",
        (const unsigned char *)"m4", (const unsigned char *)"m5",
        (const unsigned char *)"m6", (const unsigned char *)"m7"};
    static const size_t msg_lens[8] = {2, 2, 2, 2, 2, 2, 2, 2};
    blst_p1 points[8];
    byte scalar_bytes[8][32];
    const byte *scalar_ptrs[8];
    pointe1_4x vin, vout;
    blst_p1 scalar_out[4];
    uint64_t c4, c1x4;
    int lane;
    int warm = warmup_from_iter(iter);

    hash_to_g1_8x(points, msg_ptrs, msg_lens, dst, sizeof(dst) - 1, NULL, NULL);
    for (lane = 0; lane < 8; lane++)
    {
        bench_scalar_to_le32(scalar_bytes[lane], (uint64_t)(0x1200 + lane));
        scalar_ptrs[lane] = scalar_bytes[lane];
    }
    p1_quad_to_4x_local(&vin, points);

    LOAD_CACHE(pointe1_4x_mult_w5(&vout, &vin, scalar_ptrs, 64), warm);
    MEASURE_CYCLES(
        do {
            pointe1_4x_mult_w5(&vout, &vin, scalar_ptrs, 64);
            bench_sink ^= (uint64_t)_mm_cvtsi128_si64(_mm512_castsi512_si128(vout.xy[0]));
        } while (0),
        iter, c4);

    LOAD_CACHE(
        do {
            for (lane = 0; lane < 4; lane++)
                blst_p1_mult(&scalar_out[lane], &points[lane], scalar_ptrs[lane], 64);
        } while (0),
        warm);
    MEASURE_CYCLES(
        do {
            for (lane = 0; lane < 4; lane++)
                blst_p1_mult(&scalar_out[lane], &points[lane], scalar_ptrs[lane], 64);
            bench_sink ^= scalar_out[0].x.l[0];
        } while (0),
        iter, c1x4);

    printf("[bench] scalar_mul_g1_4x    : %10llu cycles/batch4  (%8.1f cycles/lane)\n",
           (unsigned long long)c4, (double)c4 / 4.0);
    printf("[bench] blst_p1_mult x4     : %10llu cycles/batch4  (%8.1f cycles/lane)\n",
           (unsigned long long)c1x4, (double)c1x4 / 4.0);
}

static void bench_scalar_mul_g1_8x(int iter)
{
    static const unsigned char dst[] = "AVX8_BENCH_DST_MUL_G1";
    static const unsigned char *msg_ptrs[8] = {
        (const unsigned char *)"m0", (const unsigned char *)"m1",
        (const unsigned char *)"m2", (const unsigned char *)"m3",
        (const unsigned char *)"m4", (const unsigned char *)"m5",
        (const unsigned char *)"m6", (const unsigned char *)"m7"};
    static const size_t msg_lens[8] = {2, 2, 2, 2, 2, 2, 2, 2};
    blst_p1 points[8];
    byte scalar_bytes[8][32];
    const byte *scalar_ptrs[8];
    pointe1_8x vin, vout;
    blst_p1 scalar_out[8];
    uint64_t c8, c1x8;
    int lane;
    int warm = warmup_from_iter(iter);

    hash_to_g1_8x(points, msg_ptrs, msg_lens, dst, sizeof(dst) - 1, NULL, NULL);
    for (lane = 0; lane < 8; lane++)
    {
        bench_scalar_to_le32(scalar_bytes[lane], (uint64_t)(0x1300 + lane));
        scalar_ptrs[lane] = scalar_bytes[lane];
    }
    blstp1_8x_to_vec8x(&vin, (const blst_p1_8x *)points);

    LOAD_CACHE(pointe1_v8x_mult_w5(&vout, &vin, scalar_ptrs, 64), warm);
    MEASURE_CYCLES(
        do {
            pointe1_v8x_mult_w5(&vout, &vin, scalar_ptrs, 64);
            bench_sink ^= (uint64_t)_mm_cvtsi128_si64(_mm512_castsi512_si128(vout.x[0]));
        } while (0),
        iter, c8);

    LOAD_CACHE(
        do {
            for (lane = 0; lane < 8; lane++)
                blst_p1_mult(&scalar_out[lane], &points[lane], scalar_ptrs[lane], 64);
        } while (0),
        warm);
    MEASURE_CYCLES(
        do {
            for (lane = 0; lane < 8; lane++)
                blst_p1_mult(&scalar_out[lane], &points[lane], scalar_ptrs[lane], 64);
            bench_sink ^= scalar_out[0].x.l[0];
        } while (0),
        iter, c1x8);

    printf("[bench] scalar_mul_g1_8x    : %10llu cycles/batch8  (%8.1f cycles/lane)\n",
           (unsigned long long)c8, (double)c8 / 8.0);
    printf("[bench] blst_p1_mult x8     : %10llu cycles/batch8  (%8.1f cycles/lane)\n",
           (unsigned long long)c1x8, (double)c1x8 / 8.0);
}

static void bench_scalar_mul_g2_2x(int iter)
{
    static const unsigned char dst[] = "AVX8_BENCH_DST_MUL_G2";
    static const unsigned char *msg_ptrs[8] = {
        (const unsigned char *)"n0", (const unsigned char *)"n1",
        (const unsigned char *)"n2", (const unsigned char *)"n3",
        (const unsigned char *)"n4", (const unsigned char *)"n5",
        (const unsigned char *)"n6", (const unsigned char *)"n7"};
    static const size_t msg_lens[8] = {2, 2, 2, 2, 2, 2, 2, 2};
    blst_p2 points[8];
    byte scalar_bytes[8][32];
    const byte *scalar_ptrs[8];
    pointe2_2x vin, vout;
    blst_p2 scalar_out[2];
    uint64_t c2, c1x2;
    int lane;
    int warm = warmup_from_iter(iter);

    hash_to_g2_8x(points, msg_ptrs, msg_lens, dst, sizeof(dst) - 1, NULL, NULL);
    for (lane = 0; lane < 8; lane++)
    {
        bench_scalar_to_le32(scalar_bytes[lane], (uint64_t)(0x2100 + lane));
        scalar_ptrs[lane] = scalar_bytes[lane];
    }
    p2_pair_to_2x_local(&vin, points);

    LOAD_CACHE(pointe2_2x_mult_w5(&vout, &vin, scalar_ptrs, 64), warm);
    MEASURE_CYCLES(
        do {
            pointe2_2x_mult_w5(&vout, &vin, scalar_ptrs, 64);
            bench_sink ^= (uint64_t)_mm_cvtsi128_si64(_mm512_castsi512_si128(vout.xy[0]));
        } while (0),
        iter, c2);

    LOAD_CACHE(
        do {
            for (lane = 0; lane < 2; lane++)
                blst_p2_mult(&scalar_out[lane], &points[lane], scalar_ptrs[lane], 64);
        } while (0),
        warm);
    MEASURE_CYCLES(
        do {
            for (lane = 0; lane < 2; lane++)
                blst_p2_mult(&scalar_out[lane], &points[lane], scalar_ptrs[lane], 64);
            bench_sink ^= scalar_out[0].x.fp[0].l[0];
        } while (0),
        iter, c1x2);

    printf("[bench] scalar_mul_g2_2x    : %10llu cycles/batch2  (%8.1f cycles/lane)\n",
           (unsigned long long)c2, (double)c2 / 2.0);
    printf("[bench] blst_p2_mult x2     : %10llu cycles/batch2  (%8.1f cycles/lane)\n",
           (unsigned long long)c1x2, (double)c1x2 / 2.0);
}

static void bench_scalar_mul_g2_1x(int iter)
{
    static const unsigned char dst[] = "AVX8_BENCH_DST_MUL_G2";
    static const unsigned char *msg = (const unsigned char *)"n0";
    blst_p2 point;
    byte scalar_bytes[32];
    blst_p2 scalar_out;
    pointe2_2x2x2w vin, vout;
    uint64_t c1v, c1s;
    int warm = warmup_from_iter(iter);

    hash_to_g2_vec(&point, msg, 2, dst, sizeof(dst) - 1, NULL, 0);
    bench_scalar_to_le32(scalar_bytes, 0x2001);
    p2_to_vec2x2x2(vin.xy, vin.zz, &point);

    LOAD_CACHE(pointe2_mult_w5_vec(&vout, &vin, scalar_bytes, 64), warm);
    MEASURE_CYCLES(
        do {
            pointe2_mult_w5_vec(&vout, &vin, scalar_bytes, 64);
            bench_sink ^= sink_fp8_lane0(vout.xy);
        } while (0),
        iter, c1v);

    LOAD_CACHE(blst_p2_mult(&scalar_out, &point, scalar_bytes, 64), warm);
    MEASURE_CYCLES(
        do {
            blst_p2_mult(&scalar_out, &point, scalar_bytes, 64);
            bench_sink ^= scalar_out.x.fp[0].l[0];
        } while (0),
        iter, c1s);

    printf("[bench] scalar_mul_g2_1x    : %10llu cycles/batch1  (%8.1f cycles/lane)\n",
           (unsigned long long)c1v, (double)c1v);
    printf("[bench] blst_p2_mult x1     : %10llu cycles/batch1  (%8.1f cycles/lane)\n",
           (unsigned long long)c1s, (double)c1s);
}

static void bench_scalar_mul_g2_4x(int iter)
{
    static const unsigned char dst[] = "AVX8_BENCH_DST_MUL_G2";
    static const unsigned char *msg_ptrs[8] = {
        (const unsigned char *)"n0", (const unsigned char *)"n1",
        (const unsigned char *)"n2", (const unsigned char *)"n3",
        (const unsigned char *)"n4", (const unsigned char *)"n5",
        (const unsigned char *)"n6", (const unsigned char *)"n7"};
    static const size_t msg_lens[8] = {2, 2, 2, 2, 2, 2, 2, 2};
    blst_p2 points[8];
    byte scalar_bytes[8][32];
    const byte *scalar_ptrs[8];
    pointe2_4x vin, vout;
    blst_p2 scalar_out[4];
    uint64_t c4, c1x4;
    int lane;
    int warm = warmup_from_iter(iter);

    hash_to_g2_8x(points, msg_ptrs, msg_lens, dst, sizeof(dst) - 1, NULL, NULL);
    for (lane = 0; lane < 8; lane++)
    {
        bench_scalar_to_le32(scalar_bytes[lane], (uint64_t)(0x2200 + lane));
        scalar_ptrs[lane] = scalar_bytes[lane];
    }
    p2_quad_to_4x_local(&vin, points);

    LOAD_CACHE(pointe2_4x_mult_w5(&vout, &vin, scalar_ptrs, 64), warm);
    MEASURE_CYCLES(
        do {
            pointe2_4x_mult_w5(&vout, &vin, scalar_ptrs, 64);
            bench_sink ^= (uint64_t)_mm_cvtsi128_si64(_mm512_castsi512_si128(vout.x[0]));
        } while (0),
        iter, c4);

    LOAD_CACHE(
        do {
            for (lane = 0; lane < 4; lane++)
                blst_p2_mult(&scalar_out[lane], &points[lane], scalar_ptrs[lane], 64);
        } while (0),
        warm);
    MEASURE_CYCLES(
        do {
            for (lane = 0; lane < 4; lane++)
                blst_p2_mult(&scalar_out[lane], &points[lane], scalar_ptrs[lane], 64);
            bench_sink ^= scalar_out[0].x.fp[0].l[0];
        } while (0),
        iter, c1x4);

    printf("[bench] scalar_mul_g2_4x    : %10llu cycles/batch4  (%8.1f cycles/lane)\n",
           (unsigned long long)c4, (double)c4 / 4.0);
    printf("[bench] blst_p2_mult x4     : %10llu cycles/batch4  (%8.1f cycles/lane)\n",
           (unsigned long long)c1x4, (double)c1x4 / 4.0);
}

static void bench_scalar_mul_g2_8x(int iter)
{
    static const unsigned char dst[] = "AVX8_BENCH_DST_MUL_G2";
    static const unsigned char *msg_ptrs[8] = {
        (const unsigned char *)"n0", (const unsigned char *)"n1",
        (const unsigned char *)"n2", (const unsigned char *)"n3",
        (const unsigned char *)"n4", (const unsigned char *)"n5",
        (const unsigned char *)"n6", (const unsigned char *)"n7"};
    static const size_t msg_lens[8] = {2, 2, 2, 2, 2, 2, 2, 2};
    blst_p2 points[8];
    byte scalar_bytes[8][32];
    const byte *scalar_ptrs[8];
    pointe2_8x vin, vout;
    blst_p2 scalar_out[8];
    uint64_t c8, c1x8;
    int lane;
    int warm = warmup_from_iter(iter);

    hash_to_g2_8x(points, msg_ptrs, msg_lens, dst, sizeof(dst) - 1, NULL, NULL);
    for (lane = 0; lane < 8; lane++)
    {
        bench_scalar_to_le32(scalar_bytes[lane], (uint64_t)(0x2300 + lane));
        scalar_ptrs[lane] = scalar_bytes[lane];
    }
    blstp2_8x_to_vec8x(&vin, (const blst_p2_8x *)points);

    LOAD_CACHE(pointe2_v8x_mult_w5(&vout, &vin, scalar_ptrs, 64), warm);
    MEASURE_CYCLES(
        do {
            pointe2_v8x_mult_w5(&vout, &vin, scalar_ptrs, 64);
            bench_sink ^= (uint64_t)_mm_cvtsi128_si64(_mm512_castsi512_si128(vout.x[0][0]));
        } while (0),
        iter, c8);

    LOAD_CACHE(
        do {
            for (lane = 0; lane < 8; lane++)
                blst_p2_mult(&scalar_out[lane], &points[lane], scalar_ptrs[lane], 64);
        } while (0),
        warm);
    MEASURE_CYCLES(
        do {
            for (lane = 0; lane < 8; lane++)
                blst_p2_mult(&scalar_out[lane], &points[lane], scalar_ptrs[lane], 64);
            bench_sink ^= scalar_out[0].x.fp[0].l[0];
        } while (0),
        iter, c1x8);

    printf("[bench] scalar_mul_g2_8x    : %10llu cycles/batch8  (%8.1f cycles/lane)\n",
           (unsigned long long)c8, (double)c8 / 8.0);
    printf("[bench] blst_p2_mult x8     : %10llu cycles/batch8  (%8.1f cycles/lane)\n",
           (unsigned long long)c1x8, (double)c1x8 / 8.0);
}

static void bench_uncompress_g1_8x(int iter)
{
    static const unsigned char dst[] = "AVX8_BENCH_DST_UNCOMP_G1";
    static const unsigned char *msg_ptrs[8] = {
        (const unsigned char *)"u0", (const unsigned char *)"u1",
        (const unsigned char *)"u2", (const unsigned char *)"u3",
        (const unsigned char *)"u4", (const unsigned char *)"u5",
        (const unsigned char *)"u6", (const unsigned char *)"u7"};
    static const size_t msg_lens[8] = {2, 2, 2, 2, 2, 2, 2, 2};
    blst_p1 points[8];
    blst_p1_affine out8[8];
    blst_p1_affine scalar_out[8];
    byte enc[8][48];
    uint64_t c8, c1x8;
    int lane;
    int warm = warmup_from_iter(iter);

    hash_to_g1_8x(points, msg_ptrs, msg_lens, dst, sizeof(dst) - 1, NULL, NULL);
    for (lane = 0; lane < 8; lane++)
        blst_p1_compress(enc[lane], &points[lane]);

    LOAD_CACHE(blst_p1s_uncompress_batch8_v8x(out8, &enc[0][0], 8), warm);
    MEASURE_CYCLES(
        do {
            blst_p1s_uncompress_batch8_v8x(out8, &enc[0][0], 8);
            bench_sink ^= out8[0].x.l[0];
        } while (0),
        iter, c8);

    LOAD_CACHE(
        do {
            for (lane = 0; lane < 8; lane++)
                blst_p1_uncompress(&scalar_out[lane], enc[lane]);
        } while (0),
        warm);
    MEASURE_CYCLES(
        do {
            for (lane = 0; lane < 8; lane++)
                blst_p1_uncompress(&scalar_out[lane], enc[lane]);
            bench_sink ^= scalar_out[0].x.l[0];
        } while (0),
        iter, c1x8);

    printf("[bench] uncompress_g1_8x    : %10llu cycles/batch8  (%8.1f cycles/lane)\n",
           (unsigned long long)c8, (double)c8 / 8.0);
    printf("[bench] blst_p1_uncomp x8    : %10llu cycles/batch8  (%8.1f cycles/lane)\n",
           (unsigned long long)c1x8, (double)c1x8 / 8.0);
}

static void bench_uncompress_g1_4x(int iter)
{
    static const unsigned char dst[] = "AVX8_BENCH_DST_UNCOMP_G1";
    static const unsigned char *msg_ptrs[4] = {
        (const unsigned char *)"u0", (const unsigned char *)"u1",
        (const unsigned char *)"u2", (const unsigned char *)"u3"};
    static const size_t msg_lens[4] = {2, 2, 2, 2};
    blst_p1 points[4];
    blst_p1_affine out4[4];
    blst_p1_affine scalar_out[4];
    byte enc[4][48];
    uint64_t c4, c1x4;
    int lane;
    int warm = warmup_from_iter(iter);

    for (lane = 0; lane < 4; lane++)
        hash_to_g1_vec(&points[lane], msg_ptrs[lane], msg_lens[lane], dst, sizeof(dst) - 1, NULL, 0);
    for (lane = 0; lane < 4; lane++)
        blst_p1_compress(enc[lane], &points[lane]);

    LOAD_CACHE(blst_p1s_uncompress_batch4_v4x(out4, &enc[0][0], 4), warm);
    MEASURE_CYCLES(
        do {
            blst_p1s_uncompress_batch4_v4x(out4, &enc[0][0], 4);
            bench_sink ^= out4[0].x.l[0];
        } while (0),
        iter, c4);

    LOAD_CACHE(
        do {
            for (lane = 0; lane < 4; lane++)
                blst_p1_uncompress(&scalar_out[lane], enc[lane]);
        } while (0),
        warm);
    MEASURE_CYCLES(
        do {
            for (lane = 0; lane < 4; lane++)
                blst_p1_uncompress(&scalar_out[lane], enc[lane]);
            bench_sink ^= scalar_out[0].x.l[0];
        } while (0),
        iter, c1x4);

    printf("[bench] uncompress_g1_4x    : %10llu cycles/batch4  (%8.1f cycles/lane)\n",
           (unsigned long long)c4, (double)c4 / 4.0);
    printf("[bench] blst_p1_uncomp x4    : %10llu cycles/batch4  (%8.1f cycles/lane)\n",
           (unsigned long long)c1x4, (double)c1x4 / 4.0);
}

static void bench_uncompress_g2_8x(int iter)
{
    static const unsigned char dst[] = "AVX8_BENCH_DST_UNCOMP_G2";
    static const unsigned char *msg_ptrs[8] = {
        (const unsigned char *)"v0", (const unsigned char *)"v1",
        (const unsigned char *)"v2", (const unsigned char *)"v3",
        (const unsigned char *)"v4", (const unsigned char *)"v5",
        (const unsigned char *)"v6", (const unsigned char *)"v7"};
    static const size_t msg_lens[8] = {2, 2, 2, 2, 2, 2, 2, 2};
    blst_p2 points[8];
    blst_p2_affine out8[8];
    blst_p2_affine scalar_out[8];
    byte enc[8][96];
    uint64_t c8, c1x8;
    int lane;
    int warm = warmup_from_iter(iter);

    hash_to_g2_8x(points, msg_ptrs, msg_lens, dst, sizeof(dst) - 1, NULL, NULL);
    for (lane = 0; lane < 8; lane++)
        blst_p2_compress(enc[lane], &points[lane]);

    LOAD_CACHE(blst_p2s_uncompress_batch8_v8x(out8, &enc[0][0], 8), warm);
    MEASURE_CYCLES(
        do {
            blst_p2s_uncompress_batch8_v8x(out8, &enc[0][0], 8);
            bench_sink ^= out8[0].x.fp[0].l[0];
        } while (0),
        iter, c8);

    LOAD_CACHE(
        do {
            for (lane = 0; lane < 8; lane++)
                blst_p2_uncompress(&scalar_out[lane], enc[lane]);
        } while (0),
        warm);
    MEASURE_CYCLES(
        do {
            for (lane = 0; lane < 8; lane++)
                blst_p2_uncompress(&scalar_out[lane], enc[lane]);
            bench_sink ^= scalar_out[0].x.fp[0].l[0];
        } while (0),
        iter, c1x8);

    printf("[bench] uncompress_g2_8x    : %10llu cycles/batch8  (%8.1f cycles/lane)\n",
           (unsigned long long)c8, (double)c8 / 8.0);
    printf("[bench] blst_p2_uncomp x8    : %10llu cycles/batch8  (%8.1f cycles/lane)\n",
           (unsigned long long)c1x8, (double)c1x8 / 8.0);
}

static void bench_uncompress_g2_4x(int iter)
{
    static const unsigned char dst[] = "AVX8_BENCH_DST_UNCOMP_G2";
    static const unsigned char *msg_ptrs[4] = {
        (const unsigned char *)"v0", (const unsigned char *)"v1",
        (const unsigned char *)"v2", (const unsigned char *)"v3"};
    static const size_t msg_lens[4] = {2, 2, 2, 2};
    blst_p2 points[4];
    blst_p2_affine out4[4];
    blst_p2_affine scalar_out[4];
    byte enc[4][96];
    uint64_t c4, c1x4;
    int lane;
    int warm = warmup_from_iter(iter);

    for (lane = 0; lane < 4; lane++)
        hash_to_g2_vec(&points[lane], msg_ptrs[lane], msg_lens[lane], dst, sizeof(dst) - 1, NULL, 0);
    for (lane = 0; lane < 4; lane++)
        blst_p2_compress(enc[lane], &points[lane]);

    LOAD_CACHE(blst_p2s_uncompress_batch4_v4x(out4, &enc[0][0], 4), warm);
    MEASURE_CYCLES(
        do {
            blst_p2s_uncompress_batch4_v4x(out4, &enc[0][0], 4);
            bench_sink ^= out4[0].x.fp[0].l[0];
        } while (0),
        iter, c4);

    LOAD_CACHE(
        do {
            for (lane = 0; lane < 4; lane++)
                blst_p2_uncompress(&scalar_out[lane], enc[lane]);
        } while (0),
        warm);
    MEASURE_CYCLES(
        do {
            for (lane = 0; lane < 4; lane++)
                blst_p2_uncompress(&scalar_out[lane], enc[lane]);
            bench_sink ^= scalar_out[0].x.fp[0].l[0];
        } while (0),
        iter, c1x4);

    printf("[bench] uncompress_g2_4x    : %10llu cycles/batch4  (%8.1f cycles/lane)\n",
           (unsigned long long)c4, (double)c4 / 4.0);
    printf("[bench] blst_p2_uncomp x4    : %10llu cycles/batch4  (%8.1f cycles/lane)\n",
           (unsigned long long)c1x4, (double)c1x4 / 4.0);
}

static void bench_miller_loop_n_8x(int iter)
{
    blst_p2_affine q_aff[8];
    blst_p1_affine p_aff[8];
    POINTonE23_affine q_vec[8];
    POINTonE13_affine p_vec[8];
    const blst_p2_affine *q_ptrs[8];
    const blst_p1_affine *p_ptrs[8];
    vec384fp12 out8;
    blst_fp12 ref;
    uint64_t c8, c1;
    int i;
    int warm = warmup_from_iter(iter);

    for (i = 0; i < 8; i++)
    {
        blst_scalar sk;
        unsigned char ikm[32];
        blst_p2 pk2;
        blst_p1 pk1;

        memset(ikm, i + 1, sizeof(ikm));
        blst_keygen(&sk, ikm, sizeof(ikm), NULL, 0);
        blst_sk_to_pk_in_g2(&pk2, &sk);
        blst_sk_to_pk_in_g1(&pk1, &sk);
        blst_p2_to_affine(&q_aff[i], &pk2);
        blst_p1_to_affine(&p_aff[i], &pk1);

        memcpy(&q_vec[i], &q_aff[i], sizeof(q_vec[i]));
        memcpy(&p_vec[i], &p_aff[i], sizeof(p_vec[i]));
        q_ptrs[i] = &q_aff[i];
        p_ptrs[i] = &p_aff[i];
    }

    LOAD_CACHE(miller_loop_n_8x(out8, q_vec, p_vec), warm);
    MEASURE_CYCLES(
        do {
            miller_loop_n_8x(out8, q_vec, p_vec);
            bench_sink ^= out8[0][0][0][0];
        } while (0),
        iter, c8);

    LOAD_CACHE(blst_miller_loop(&ref, q_ptrs, p_ptrs), warm);
    MEASURE_CYCLES(
        do {
            blst_miller_loop(&ref, q_ptrs, p_ptrs);
            bench_sink ^= ref.fp6[0].fp2[0].fp[0].l[0];
        } while (0),
        iter, c1);

    printf("[bench] miller_loop_n_8x    : %10llu cycles/batch8  (%8.1f cycles/lane)\n",
           (unsigned long long)c8, (double)c8 / 8.0);
    printf("[bench] blst_miller_loop  : %10llu cycles/batch8  (%8.1f cycles/lane)\n",
           (unsigned long long)c1, (double)c1);
}

static void bench_miller_loop_n_4x(int iter)
{
    blst_p2_affine q_aff[4];
    blst_p1_affine p_aff[4];
    POINTonE23_affine q_vec[4];
    POINTonE13_affine p_vec[4];
    const blst_p2_affine *q_ptrs[4];
    const blst_p1_affine *p_ptrs[4];
    vec384fp12 out4;
    blst_fp12 ref;
    uint64_t c4, c1;
    int i;
    int warm = warmup_from_iter(iter);

    for (i = 0; i < 4; i++)
    {
        blst_scalar sk;
        unsigned char ikm[32];
        blst_p2 pk2;
        blst_p1 pk1;

        memset(ikm, i + 17, sizeof(ikm));
        blst_keygen(&sk, ikm, sizeof(ikm), NULL, 0);
        blst_sk_to_pk_in_g2(&pk2, &sk);
        blst_sk_to_pk_in_g1(&pk1, &sk);
        blst_p2_to_affine(&q_aff[i], &pk2);
        blst_p1_to_affine(&p_aff[i], &pk1);

        memcpy(&q_vec[i], &q_aff[i], sizeof(q_vec[i]));
        memcpy(&p_vec[i], &p_aff[i], sizeof(p_vec[i]));
        q_ptrs[i] = &q_aff[i];
        p_ptrs[i] = &p_aff[i];
    }

    LOAD_CACHE(miller_loop_n_4x(out4, q_vec, p_vec), warm);
    MEASURE_CYCLES(
        do {
            miller_loop_n_4x(out4, q_vec, p_vec);
            bench_sink ^= out4[0][0][0][0];
        } while (0),
        iter, c4);

    LOAD_CACHE(blst_miller_loop(&ref, q_ptrs, p_ptrs), warm);
    MEASURE_CYCLES(
        do {
            blst_miller_loop(&ref, q_ptrs, p_ptrs);
            bench_sink ^= ref.fp6[0].fp2[0].fp[0].l[0];
        } while (0),
        iter, c1);

    printf("[bench] miller_loop_n_4x    : %10llu cycles/batch4  (%8.1f cycles/lane)\n",
           (unsigned long long)c4, (double)c4 / 4.0);
    printf("[bench] blst_miller_loop  : %10llu cycles/batch4  (%8.1f cycles/lane)\n",
           (unsigned long long)c1, (double)c1);
}

static void bench_miller_loop_2x(int iter)
{
    blst_p2_affine q_aff[2];
    blst_p1_affine p_aff[2];
    POINTonE23_affine q_vec[2];
    POINTonE13_affine p_vec[2];
    const blst_p2_affine *q_ptrs[2];
    const blst_p1_affine *p_ptrs[2];
    vec384fp12 out2;
    blst_fp12 ref;
    uint64_t c2, c1;
    int i;
    int warm = warmup_from_iter(iter);

    for (i = 0; i < 2; i++)
    {
        blst_scalar sk;
        unsigned char ikm[32];
        blst_p2 pk2;
        blst_p1 pk1;

        memset(ikm, i + 33, sizeof(ikm));
        blst_keygen(&sk, ikm, sizeof(ikm), NULL, 0);
        blst_sk_to_pk_in_g2(&pk2, &sk);
        blst_sk_to_pk_in_g1(&pk1, &sk);
        blst_p2_to_affine(&q_aff[i], &pk2);
        blst_p1_to_affine(&p_aff[i], &pk1);

        memcpy(&q_vec[i], &q_aff[i], sizeof(q_vec[i]));
        memcpy(&p_vec[i], &p_aff[i], sizeof(p_vec[i]));
        q_ptrs[i] = &q_aff[i];
        p_ptrs[i] = &p_aff[i];
    }

    LOAD_CACHE(miller_loop_2x(out2, q_vec, p_vec), warm);
    MEASURE_CYCLES(
        do {
            miller_loop_2x(out2, q_vec, p_vec);
            bench_sink ^= out2[0][0][0][0];
        } while (0),
        iter, c2);

    LOAD_CACHE(blst_miller_loop(&ref, q_ptrs, p_ptrs), warm);
    MEASURE_CYCLES(
        do {
            blst_miller_loop(&ref, q_ptrs, p_ptrs);
            bench_sink ^= ref.fp6[0].fp2[0].fp[0].l[0];
        } while (0),
        iter, c1);

    printf("[bench] miller_loop_2x      : %10llu cycles/batch2  (%8.1f cycles/lane)\n",
           (unsigned long long)c2, (double)c2 / 2.0);
    printf("[bench] blst_miller_loop  : %10llu cycles/batch2  (%8.1f cycles/lane)\n",
           (unsigned long long)c1, (double)c1);
}

static void bench_miller_loop_1x(int iter)
{
    blst_p2_affine q_aff;
    blst_p1_affine p_aff;
    POINTonE23_affine q_vec;
    POINTonE13_affine p_vec;
    vec384fp12 out1;
    blst_fp12 ref;
    uint64_t c1v, c1s;
    int warm = warmup_from_iter(iter);
    blst_scalar sk;
    unsigned char ikm[32];
    blst_p2 pk2;
    blst_p1 pk1;

    memset(ikm, 77, sizeof(ikm));
    blst_keygen(&sk, ikm, sizeof(ikm), NULL, 0);
    blst_sk_to_pk_in_g2(&pk2, &sk);
    blst_sk_to_pk_in_g1(&pk1, &sk);
    blst_p2_to_affine(&q_aff, &pk2);
    blst_p1_to_affine(&p_aff, &pk1);
    memcpy(&q_vec, &q_aff, sizeof(q_vec));
    memcpy(&p_vec, &p_aff, sizeof(p_vec));

    LOAD_CACHE(miller_loop_vec(out1, &q_vec, &p_vec, 1), warm);
    MEASURE_CYCLES(
        do {
            miller_loop_vec(out1, &q_vec, &p_vec, 1);
            bench_sink ^= out1[0][0][0][0];
        } while (0),
        iter, c1v);

    LOAD_CACHE(blst_miller_loop(&ref, &q_aff, &p_aff), warm);
    MEASURE_CYCLES(
        do {
            blst_miller_loop(&ref, &q_aff, &p_aff);
            bench_sink ^= ref.fp6[0].fp2[0].fp[0].l[0];
        } while (0),
        iter, c1s);

    printf("[bench] miller_loop_1x      : %10llu cycles/batch1  (%8.1f cycles/lane)\n",
           (unsigned long long)c1v, (double)c1v);
    printf("[bench] blst_miller_loop x1 : %10llu cycles/batch1  (%8.1f cycles/lane)\n",
           (unsigned long long)c1s, (double)c1s);
}

int main(void)
{
    int hash_iter = get_iter_env("BENCH_HASH_ITER", 10000);
    int g1_iter = get_iter_env("BENCH_G1_ITER", 2000);
    int grp_iter = get_iter_env("BENCH_GRP_ITER", 20000);
    int mul_iter = get_iter_env("BENCH_MUL_ITER", 20000);
    int uncomp_iter = get_iter_env("BENCH_UNCOMP_ITER", 20000);
    int miller_iter = get_iter_env("BENCH_MILLER_ITER", 1000);

    printf("== Midlevel benchmark (cycles) ==\n");
    printf("iters: hash=%d, g1=%d, group=%d, mul=%d, uncomp=%d, miller=%d\n",
           hash_iter, g1_iter, grp_iter, mul_iter, uncomp_iter, miller_iter);

    // bench_hash_to_field_g2_8x(hash_iter);
    bench_hash_to_g2_1x(hash_iter);
    bench_hash_to_g2_2x(hash_iter);
    bench_hash_to_g2_4x(hash_iter);
    bench_hash_to_g2_8x(hash_iter);
    // bench_hash_to_field_g1_8x(g1_iter);
    // bench_hash_to_g1_8x(g1_iter);
    // bench_expand_message_xmd_8x_only(hash_iter);
    //  bench_map_to_isogenous_e2_2x(g1_iter);
    //   bench_map_to_isogenous_e1_8x(g1_iter);
    //  bench_isogeny_map_to_e2_2x(g1_iter);
    //    bench_isogeny_map_to_e1_8x(g1_iter);
    //    bench_clear_cofactor_g1_8x(g1_iter);
    bench_groupcheck_g1_1x(grp_iter);
    bench_groupcheck_g1_2x(grp_iter);
    bench_groupcheck_g1_4x(grp_iter);
    bench_groupcheck_g1_8x(grp_iter);

    bench_groupcheck_g2_1x(grp_iter);
    bench_groupcheck_g2_2x(grp_iter);
    bench_groupcheck_g2_4x(grp_iter);
    bench_groupcheck_g2_8x(grp_iter);

    bench_scalar_mul_g1_1x(mul_iter);
    bench_scalar_mul_g1_2x(mul_iter);
    bench_scalar_mul_g1_4x(mul_iter);
    bench_scalar_mul_g1_8x(mul_iter);

    bench_scalar_mul_g2_1x(mul_iter);
    bench_scalar_mul_g2_2x(mul_iter);
    bench_scalar_mul_g2_4x(mul_iter);
    bench_scalar_mul_g2_8x(mul_iter);

    bench_uncompress_g1_4x(uncomp_iter);
    bench_uncompress_g1_8x(uncomp_iter);
    bench_uncompress_g2_4x(uncomp_iter);
    bench_uncompress_g2_8x(uncomp_iter);

    bench_miller_loop_1x(miller_iter);
    bench_miller_loop_2x(miller_iter);
    bench_miller_loop_n_4x(miller_iter);
    bench_miller_loop_n_8x(miller_iter);

    printf("bench_sink=%llu\n", (unsigned long long)bench_sink);
    return 0;
}
