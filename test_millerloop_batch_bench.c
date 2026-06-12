#include "fp12_avx.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern uint64_t read_tsc();

static volatile uint64_t bench_sink;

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

static void make_miller_inputs(blst_p2_affine q_aff[16],
                               blst_p1_affine p_aff[16],
                               POINTonE23_affine q_vec[16],
                               POINTonE13_affine p_vec[16],
                               const blst_p2_affine *q_ptrs[16],
                               const blst_p1_affine *p_ptrs[16])
{
    int i;

    for (i = 0; i < 16; i++)
    {
        blst_scalar sk;
        unsigned char ikm[32];
        blst_p2 pk2;
        blst_p1 pk1;

        memset(ikm, i + 151, sizeof(ikm));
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
}

static uint64_t sink_vec_fp12(const vec384fp12 out)
{
    return out[0][0][0][0];
}

static uint64_t sink_blst_fp12(const blst_fp12 *out)
{
    return out->fp6[0].fp2[0].fp[0].l[0];
}

static int check_fp12(const char *name, int count, const vec384fp12 out,
                      const blst_fp12 *ref)
{
    if (memcmp(out, ref, sizeof(*ref)) == 0)
        return 0;

    printf("[FAIL] %s n=%d mismatch\n", name, count);
    return 1;
}

static int bench_vec_case(const POINTonE23_affine q_vec[16],
                          const POINTonE13_affine p_vec[16],
                          const blst_p2_affine *const q_ptrs[16],
                          const blst_p1_affine *const p_ptrs[16],
                          int count, int iter, int warm)
{
    vec384fp12 out;
    blst_fp12 ref;
    uint64_t cavx, cblst;

    miller_loop_n_vec(out, q_vec, p_vec, (size_t)count);
    blst_miller_loop_n(&ref, q_ptrs, p_ptrs, (size_t)count);
    if (check_fp12("miller_loop_n_vec", count, out, &ref) != 0)
        return 1;

    LOAD_CACHE(miller_loop_n_vec(out, q_vec, p_vec, (size_t)count), warm);
    MEASURE_CYCLES(
        do {
            miller_loop_n_vec(out, q_vec, p_vec, (size_t)count);
            bench_sink ^= sink_vec_fp12(out);
        } while (0),
        iter, cavx);

    LOAD_CACHE(blst_miller_loop_n(&ref, q_ptrs, p_ptrs, (size_t)count), warm);
    MEASURE_CYCLES(
        do {
            blst_miller_loop_n(&ref, q_ptrs, p_ptrs, (size_t)count);
            bench_sink ^= sink_blst_fp12(&ref);
        } while (0),
        iter, cblst);

    printf("[bench] %-28s n=%2d : %10llu cycles/batch  (%10.1f cycles/pair)\n",
           "miller_loop_n_vec", count,
           (unsigned long long)cavx, (double)cavx / (double)count);
    printf("[bench] %-28s n=%2d : %10llu cycles/batch  (%10.1f cycles/pair)\n",
           "blst_miller_loop_n", count,
           (unsigned long long)cblst, (double)cblst / (double)count);
    return 0;
}

static int bench_batch2_case(const POINTonE23_affine q_vec[16],
                             const POINTonE13_affine p_vec[16],
                             const blst_p2_affine *const q_ptrs[16],
                             const blst_p1_affine *const p_ptrs[16],
                             int count, int iter, int warm)
{
    vec384fp12 out;
    blst_fp12 ref;
    uint64_t cavx, cblst;
    size_t groups = (size_t)(count / 2);

    miller_loop_batch2xn_vec(out, q_vec, p_vec, groups);
    blst_miller_loop_n(&ref, q_ptrs, p_ptrs, (size_t)count);
    if (check_fp12("miller_loop_batch2xn_vec", count, out, &ref) != 0)
        return 1;

    LOAD_CACHE(miller_loop_batch2xn_vec(out, q_vec, p_vec, groups), warm);
    MEASURE_CYCLES(
        do {
            miller_loop_batch2xn_vec(out, q_vec, p_vec, groups);
            bench_sink ^= sink_vec_fp12(out);
        } while (0),
        iter, cavx);

    LOAD_CACHE(blst_miller_loop_n(&ref, q_ptrs, p_ptrs, (size_t)count), warm);
    MEASURE_CYCLES(
        do {
            blst_miller_loop_n(&ref, q_ptrs, p_ptrs, (size_t)count);
            bench_sink ^= sink_blst_fp12(&ref);
        } while (0),
        iter, cblst);

    printf("[bench] %-28s n=%2d : %10llu cycles/batch  (%10.1f cycles/pair)\n",
           "miller_loop_batch2xn_vec", count,
           (unsigned long long)cavx, (double)cavx / (double)count);
    printf("[bench] %-28s n=%2d : %10llu cycles/batch  (%10.1f cycles/pair)\n",
           "blst_miller_loop_n", count,
           (unsigned long long)cblst, (double)cblst / (double)count);
    return 0;
}

static int bench_batch4_case(const POINTonE23_affine q_vec[16],
                             const POINTonE13_affine p_vec[16],
                             const blst_p2_affine *const q_ptrs[16],
                             const blst_p1_affine *const p_ptrs[16],
                             int count, int iter, int warm)
{
    vec384fp12 out;
    blst_fp12 ref;
    uint64_t cavx, cblst;
    size_t groups = (size_t)(count / 4);

    miller_loop_batch4xn_vec(out, q_vec, p_vec, groups);
    blst_miller_loop_n(&ref, q_ptrs, p_ptrs, (size_t)count);
    if (check_fp12("miller_loop_batch4xn_vec", count, out, &ref) != 0)
        return 1;

    LOAD_CACHE(miller_loop_batch4xn_vec(out, q_vec, p_vec, groups), warm);
    MEASURE_CYCLES(
        do {
            miller_loop_batch4xn_vec(out, q_vec, p_vec, groups);
            bench_sink ^= sink_vec_fp12(out);
        } while (0),
        iter, cavx);

    LOAD_CACHE(blst_miller_loop_n(&ref, q_ptrs, p_ptrs, (size_t)count), warm);
    MEASURE_CYCLES(
        do {
            blst_miller_loop_n(&ref, q_ptrs, p_ptrs, (size_t)count);
            bench_sink ^= sink_blst_fp12(&ref);
        } while (0),
        iter, cblst);

    printf("[bench] %-28s n=%2d : %10llu cycles/batch  (%10.1f cycles/pair)\n",
           "miller_loop_batch4xn_vec", count,
           (unsigned long long)cavx, (double)cavx / (double)count);
    printf("[bench] %-28s n=%2d : %10llu cycles/batch  (%10.1f cycles/pair)\n",
           "blst_miller_loop_n", count,
           (unsigned long long)cblst, (double)cblst / (double)count);
    return 0;
}

static int bench_batch8_case(const POINTonE23_affine q_vec[16],
                             const POINTonE13_affine p_vec[16],
                             const blst_p2_affine *const q_ptrs[16],
                             const blst_p1_affine *const p_ptrs[16],
                             int count, int iter, int warm)
{
    vec384fp12 out;
    blst_fp12 ref;
    uint64_t cavx, cblst;

    miller_loop_8xn_8x(out, q_vec, p_vec, (size_t)count);
    blst_miller_loop_n(&ref, q_ptrs, p_ptrs, (size_t)count);
    if (check_fp12("miller_loop_8xn_8x", count, out, &ref) != 0)
        return 1;

    LOAD_CACHE(miller_loop_8xn_8x(out, q_vec, p_vec, (size_t)count), warm);
    MEASURE_CYCLES(
        do {
            miller_loop_8xn_8x(out, q_vec, p_vec, (size_t)count);
            bench_sink ^= sink_vec_fp12(out);
        } while (0),
        iter, cavx);

    LOAD_CACHE(blst_miller_loop_n(&ref, q_ptrs, p_ptrs, (size_t)count), warm);
    MEASURE_CYCLES(
        do {
            blst_miller_loop_n(&ref, q_ptrs, p_ptrs, (size_t)count);
            bench_sink ^= sink_blst_fp12(&ref);
        } while (0),
        iter, cblst);

    printf("[bench] %-28s n=%2d : %10llu cycles/batch  (%10.1f cycles/pair)\n",
           "miller_loop_8xn_8x", count,
           (unsigned long long)cavx, (double)cavx / (double)count);
    printf("[bench] %-28s n=%2d : %10llu cycles/batch  (%10.1f cycles/pair)\n",
           "blst_miller_loop_n", count,
           (unsigned long long)cblst, (double)cblst / (double)count);
    return 0;
}

#define MAV_BENCH_MAX_N 32

static void store_u64_le(unsigned char out[8], uint64_t v)
{
    int i;

    for (i = 0; i < 8; i++)
        out[i] = (unsigned char)(v >> (8 * i));
}

static void make_mav_compressed_inputs(blst_p1_affine pk_aff[MAV_BENCH_MAX_N],
                                       blst_p2_affine sig_aff[MAV_BENCH_MAX_N],
                                       unsigned char sigs96[MAV_BENCH_MAX_N][96],
                                       unsigned char msgs32[MAV_BENCH_MAX_N][32],
                                       unsigned char scalars64[MAV_BENCH_MAX_N][8],
                                       const unsigned char *dst,
                                       size_t dst_len)
{
    int i, j;

    for (i = 0; i < MAV_BENCH_MAX_N; i++)
    {
        blst_scalar sk;
        unsigned char ikm[32];
        blst_p1 pk_jac;
        blst_p2 hash;
        blst_p2 sig_jac;

        for (j = 0; j < (int)sizeof(ikm); j++)
            ikm[j] = (unsigned char)(0xa0 + i * 17 + j * 3);
        blst_keygen(&sk, ikm, sizeof(ikm), NULL, 0);
        blst_sk_to_pk_in_g1(&pk_jac, &sk);
        blst_p1_to_affine(&pk_aff[i], &pk_jac);

        for (j = 0; j < 32; j++)
            msgs32[i][j] = (unsigned char)(0x30 + ((i * 29 + j * 11) & 0xff));
        blst_hash_to_g2(&hash, msgs32[i], 32, dst, dst_len, NULL, 0);
        blst_sign_pk_in_g1(&sig_jac, &hash, &sk);
        blst_p2_to_affine(&sig_aff[i], &sig_jac);
        blst_p2_affine_compress(sigs96[i], &sig_aff[i]);

        store_u64_le(scalars64[i], 0x0102030405060709ULL + (uint64_t)i * 0x10101ULL);
    }
}

static int run_avx_compressed_mav_once(blst_pairing *ctx,
                                       const blst_p1_affine *pk_aff,
                                       const unsigned char *sigs96,
                                       const unsigned char *msgs32,
                                       const unsigned char *scalars64,
                                       size_t n,
                                       const unsigned char *dst,
                                       size_t dst_len)
{
    BLST_ERROR er;

    blst_pairing_init(ctx, 1, dst, dst_len);
    er = pairing_chk_n_mul_n_aggr_compressed_sig_pk_in_g1_mloop_n_msg32_scalar64_vec(
        ctx, pk_aff, 1, sigs96, 1, msgs32, scalars64, n);
    if (er != BLST_SUCCESS)
        return 0;
    return pairing_finalverify_vec(ctx, NULL) != 0;
}

static int run_blst_mav_once(blst_pairing *ctx,
                             const blst_p1_affine *pk_aff,
                             const unsigned char *sigs96,
                             const unsigned char *msgs32,
                             const unsigned char *scalars64,
                             size_t n,
                             const unsigned char *dst,
                             size_t dst_len)
{
    size_t i;

    blst_pairing_init(ctx, 1, dst, dst_len);
    for (i = 0; i < n; i++)
    {
        blst_p2_affine sig_aff;

        if (blst_p2_uncompress(&sig_aff, sigs96 + i * 96) != BLST_SUCCESS)
            return 0;
        BLST_ERROR er = blst_pairing_chk_n_mul_n_aggr_pk_in_g1(
            ctx, pk_aff + i, 1, &sig_aff, 1,
            scalars64 + i * 8, 64,
            msgs32 + i * 32, 32,
            NULL, 0);
        if (er != BLST_SUCCESS)
            return 0;
    }
    blst_pairing_commit(ctx);
    return blst_pairing_finalverify(ctx, NULL) != 0;
}

static int bench_mav_compressed_case(const blst_p1_affine pk_aff[MAV_BENCH_MAX_N],
                                     const unsigned char sigs96[MAV_BENCH_MAX_N][96],
                                     const unsigned char msgs32[MAV_BENCH_MAX_N][32],
                                     const unsigned char scalars64[MAV_BENCH_MAX_N][8],
                                     int count, int iter, int warm,
                                     const unsigned char *dst, size_t dst_len)
{
    size_t ctx_size = blst_pairing_sizeof();
    blst_pairing *ctx_avx = (blst_pairing *)malloc(ctx_size);
    blst_pairing *ctx_blst = (blst_pairing *)malloc(ctx_size);
    uint64_t cavx, cblst;

    if (ctx_avx == NULL || ctx_blst == NULL)
    {
        free(ctx_avx);
        free(ctx_blst);
        return 1;
    }

    if (!run_avx_compressed_mav_once(ctx_avx, pk_aff, &sigs96[0][0],
                                     &msgs32[0][0], &scalars64[0][0],
                                     (size_t)count, dst, dst_len))
    {
        printf("[FAIL] avx compressed mav n=%d\n", count);
        free(ctx_avx);
        free(ctx_blst);
        return 1;
    }
    if (!run_blst_mav_once(ctx_blst, pk_aff, &sigs96[0][0],
                           &msgs32[0][0], &scalars64[0][0],
                           (size_t)count, dst, dst_len))
    {
        printf("[FAIL] blst mav n=%d\n", count);
        free(ctx_avx);
        free(ctx_blst);
        return 1;
    }

    LOAD_CACHE(
        do {
            if (!run_avx_compressed_mav_once(ctx_avx, pk_aff, &sigs96[0][0],
                                             &msgs32[0][0], &scalars64[0][0],
                                             (size_t)count, dst, dst_len))
                abort();
            bench_sink ^= (uint64_t)count;
        } while (0),
        warm);
    MEASURE_CYCLES(
        do {
            if (!run_avx_compressed_mav_once(ctx_avx, pk_aff, &sigs96[0][0],
                                             &msgs32[0][0], &scalars64[0][0],
                                             (size_t)count, dst, dst_len))
                abort();
            bench_sink ^= (uint64_t)count;
        } while (0),
        iter, cavx);

    LOAD_CACHE(
        do {
            if (!run_blst_mav_once(ctx_blst, pk_aff, &sigs96[0][0],
                                   &msgs32[0][0], &scalars64[0][0],
                                   (size_t)count, dst, dst_len))
                abort();
            bench_sink ^= (uint64_t)(count << 8);
        } while (0),
        warm);
    MEASURE_CYCLES(
        do {
            if (!run_blst_mav_once(ctx_blst, pk_aff, &sigs96[0][0],
                                   &msgs32[0][0], &scalars64[0][0],
                                   (size_t)count, dst, dst_len))
                abort();
            bench_sink ^= (uint64_t)(count << 8);
        } while (0),
        iter, cblst);

    printf("[bench] %-36s n=%2d : %10llu cycles/verify  (%10.1f cycles/pair)\n",
           "compressed_mav_mloop_vec", count,
           (unsigned long long)cavx, (double)cavx / (double)count);
    printf("[bench] %-36s n=%2d : %10llu cycles/verify  (%10.1f cycles/pair)  gain=%7.3fx\n",
           "blst_uncompress_chk_n_mul_aggr", count,
           (unsigned long long)cblst, (double)cblst / (double)count,
           (double)cblst / (double)cavx);

    free(ctx_avx);
    free(ctx_blst);
    return 0;
}

int main(void)
{
    blst_p2_affine q_aff[16];
    blst_p1_affine p_aff[16];
    POINTonE23_affine q_vec[16];
    POINTonE13_affine p_vec[16];
    const blst_p2_affine *q_ptrs[16];
    const blst_p1_affine *p_ptrs[16];
    const int counts2[] = {4, 6, 8, 10, 12, 14, 16};
    const int counts4[] = {8, 12, 16};
    const int mav_counts[] = {1, 2, 3, 4, 5, 6, 7, 8,
                              9, 10, 11, 12, 13, 14, 15, 16,
                              24, 32};
    const unsigned char mav_dst[] = "BLS_SIG_BLS12381G2_XMD:SHA-256_SSWU_RO_NUL_";
    blst_p1_affine mav_pk[MAV_BENCH_MAX_N];
    blst_p2_affine mav_sig[MAV_BENCH_MAX_N];
    unsigned char mav_sig96[MAV_BENCH_MAX_N][96];
    unsigned char mav_msgs32[MAV_BENCH_MAX_N][32];
    unsigned char mav_scalars64[MAV_BENCH_MAX_N][8];
    int iter = get_iter_env("MILLER_LOOP_ITER", 200);
    int mav_iter = get_iter_env("MAV_COMPRESSED_ITER", 50);
    int warm = warmup_from_iter(iter);
    int mav_warm = get_iter_env("MAV_COMPRESSED_WARMUP", mav_iter < 10 ? 2 : mav_iter / 5);
    int i;

    make_miller_inputs(q_aff, p_aff, q_vec, p_vec, q_ptrs, p_ptrs);
    make_mav_compressed_inputs(mav_pk, mav_sig, mav_sig96, mav_msgs32, mav_scalars64,
                               mav_dst, sizeof(mav_dst) - 1);

    printf("== Miller loop batch benchmark (cycles) ==\n");
    printf("iters=%d warmup=%d\n", iter, warm);

    printf("\n== miller_loop_n_vec ==\n");
    for (i = 2; i <= 16; i++)
    {
        if (bench_vec_case(q_vec, p_vec, q_ptrs, p_ptrs, i, iter, warm) != 0)
            return 1;
    }

    printf("\n== miller_loop_batch2xn_vec ==\n");
    for (i = 0; i < (int)(sizeof(counts2) / sizeof(counts2[0])); i++)
    {
        if (bench_batch2_case(q_vec, p_vec, q_ptrs, p_ptrs,
                              counts2[i], iter, warm) != 0)
            return 1;
    }

    printf("\n== miller_loop_batch4xn_vec ==\n");
    for (i = 0; i < (int)(sizeof(counts4) / sizeof(counts4[0])); i++)
    {
        if (bench_batch4_case(q_vec, p_vec, q_ptrs, p_ptrs,
                              counts4[i], iter, warm) != 0)
            return 1;
    }

    printf("\n== miller_loop_8xn_8x ==\n");
    if (bench_batch8_case(q_vec, p_vec, q_ptrs, p_ptrs, 16, iter, warm) != 0)
        return 1;

    printf("\n== compressed signature MAV mloop vs blst chk_n_mul_n_aggr ==\n");
    printf("iters=%d warmup=%d\n", mav_iter, mav_warm);
    for (i = 0; i < (int)(sizeof(mav_counts) / sizeof(mav_counts[0])); i++)
    {
        if (bench_mav_compressed_case(mav_pk, mav_sig96, mav_msgs32,
                                      mav_scalars64, mav_counts[i],
                                      mav_iter, mav_warm,
                                      mav_dst, sizeof(mav_dst) - 1) != 0)
            return 1;
    }

    printf("bench_sink=%llu\n", (unsigned long long)bench_sink);
    return 0;
}
