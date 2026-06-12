#include "blst.h"
#include "fp12_avx.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern uint64_t read_tsc();

static volatile uint64_t bench_sink;

#define LOAD_CACHE(X, ITER)              \
    do                                   \
    {                                    \
        int _i;                          \
        for (_i = 0; _i < (ITER); _i++)  \
        {                                \
            bench_sink ^= (uint64_t)(X); \
        }                                \
    } while (0)

#define MEASURE_CYCLES(X, ITER, OUT)          \
    do                                        \
    {                                         \
        int _i;                               \
        uint64_t _s = read_tsc();             \
        for (_i = 0; _i < (ITER); _i++)       \
        {                                     \
            bench_sink ^= (uint64_t)(X);      \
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

typedef struct
{
    blst_p1_affine pks[8];
    blst_p2_affine sigs_aff[8];
    uint8_t sigs96[8][96];
    uint8_t msgs32[8][32];
    uint8_t scalars64[8][8];
} aggregate_bench_inputs;

static blst_pairing *bench_new_pairing_ctx(const uint8_t *dst, size_t dst_len)
{
    blst_pairing *ctx = malloc(blst_pairing_sizeof());
    if (ctx == NULL)
        return NULL;
    blst_pairing_init(ctx, 1, dst, dst_len);
    return ctx;
}

static void prepare_aggregate_inputs(aggregate_bench_inputs *in,
                                     const uint8_t *dst, size_t dst_len)
{
    size_t i, j;

    memset(in, 0, sizeof(*in));
    for (i = 0; i < 8; i++)
    {
        uint8_t ikm[32];
        blst_scalar sk;
        blst_p1 pk_jac;
        blst_p2 hash_jac;
        blst_p2 sig_jac;

        for (j = 0; j < sizeof(ikm); j++)
            ikm[j] = (uint8_t)(0xb0 + i * 17 + j);
        for (j = 0; j < sizeof(in->msgs32[i]); j++)
            in->msgs32[i][j] = (uint8_t)(0x30 + i * 11 + j);

        blst_keygen(&sk, ikm, sizeof(ikm), NULL, 0);
        blst_hash_to_g2(&hash_jac, in->msgs32[i], sizeof(in->msgs32[i]),
                        dst, dst_len, NULL, 0);
        blst_sk_to_pk_in_g1(&pk_jac, &sk);
        blst_sign_pk_in_g1(&sig_jac, &hash_jac, &sk);
        blst_p1_to_affine(&in->pks[i], &pk_jac);
        blst_p2_to_affine(&in->sigs_aff[i], &sig_jac);
        blst_p2_affine_compress(in->sigs96[i], &in->sigs_aff[i]);

        in->scalars64[i][7] = (uint8_t)(i + 1);
    }
}

// Adapted from the aggregate verification implementation used by the AVX backend.
#ifndef N_MAX
#define N_MAX 8
#endif
typedef union
{
    POINTonE13 e1;
    POINTonE23 e2;
} AggregatedSignature;

typedef struct
{
    unsigned int ctrl;
    unsigned int nelems;
    const void *DST;
    size_t DST_len;
    vec384fp12 GT;
    AggregatedSignature AggrSign;
    POINTonE23_affine Q[N_MAX];
    POINTonE13_affine P[N_MAX];
} PAIRING;
enum
{
    AGGR_UNDEFINED = 0,
    AGGR_MIN_SIG = 1, // Minimal-signature-size variant (Sig in G1, PK in G2)
    AGGR_MIN_PK = 2,  // Minimal-pubkey-size variant (PK in G1, Sig in G2)
    AGGR_SIGN_SET = 0x10,
    AGGR_GT_SET = 0x20,
    AGGR_HASH_OR_ENCODE = 0x40
};
#define FROM_AFFINE(out, in)                                           \
    do                                                                 \
    {                                                                  \
        vec_copy((out)->X, in->X, 2 * sizeof(in->X)),                  \
            vec_select((out)->Z, in->X, BLS12_381_Rx.p, sizeof(in->X), \
                       vec_is_zero(in->X, 2 * sizeof(in->X)));         \
    } while (0)

#define MIN_SIG_OR_PK (AGGR_MIN_SIG | AGGR_MIN_PK)
static const size_t sizeof_pairing = (sizeof(PAIRING) + 7) & ~(size_t)7;
static const void *pairing_get_dst(const PAIRING *ctx)
{
    return (uptr_t)ctx->DST == (uptr_t)42 ? (const byte *)ctx + sizeof_pairing
                                          : ctx->DST;
}
static BLST_ERROR PAIRING_Aggregate_PK_in_G1_vec(PAIRING *ctx,
                                                 const POINTonE13_affine *PK,
                                                 size_t pk_groupcheck,
                                                 const POINTonE23_affine *sig,
                                                 size_t sig_groupcheck,
                                                 const byte *scalar, size_t nbits,
                                                 const void *msg, size_t msg_len,
                                                 const void *aug, size_t aug_len)
{
    pointe1_2x2w p1, p2;
    pointe2_2x2x2w pp1, pp2;
    if (ctx->ctrl & AGGR_MIN_SIG)
        return BLST_AGGR_TYPE_MISMATCH;

    ctx->ctrl |= AGGR_MIN_PK;

    /*
     * Since we don't know if the signature is individual or aggregated,
     * the only sensible thing to do is to skip over infinite one and
     * count on the corresponding infinite public key to be rejected,
     * in case the signature is non-aggregated that is.
     */
    // --- 1. Signature Aggregation (G2) ---
    if (sig != NULL && !vec_is_zero(sig, sizeof(*sig)))
    {
        POINTonE23 *S = &ctx->AggrSign.e2;
        POINTonE23 P[1];

        FROM_AFFINE(P, sig);

        if (sig_groupcheck && !groupcheck_g2_vec(P))
            return BLST_POINT_NOT_IN_GROUP;

        if (ctx->ctrl & AGGR_SIGN_SET)
        {
            if (nbits != 0 && scalar != NULL)
            {
                p2_to_vec2x2x2(pp1.xy, pp1.zz, P);
                p2_to_vec2x2x2(pp2.xy, pp2.zz, S);
                pointe2_mult_w5_vec(&pp1, &pp1, scalar, nbits);
                pointe2_dadd_v3(&pp2, &pp1, &pp2);
                vec2x2x2_to_p2(S, pp2.xy, pp2.zz);
            }
            else
            {
                blst_p2_add_or_double_affine(S, S, sig);
            }
        }
        else
        {
            ctx->ctrl |= AGGR_SIGN_SET;
            if (nbits != 0 && scalar != NULL)
            {
                p2_to_vec2x2x2(pp1.xy, pp1.zz, P);
                pointe2_mult_w5_vec(&pp2, &pp1, scalar, nbits);
                vec2x2x2_to_p2(S, pp2.xy, pp2.zz);
            }
            else
                vec_copy(S, P, sizeof(P));
        }
    }

    // --- 2. PK (G1) and Message Processing ---

    if (PK != NULL)
    {
        unsigned int n;
        POINTonE23 H[1];
        POINTonE13 pk[1];
        const void *DST = pairing_get_dst(ctx);

        /*
         * Reject infinite public keys.
         */
        if (vec_is_zero(PK, sizeof(*PK)))
            return BLST_PK_IS_INFINITY;

        if (pk_groupcheck)
        {
            POINTonE13 P[1];

            FROM_AFFINE(P, PK);
            if (!groupcheck_g1_vec(P))
                return BLST_POINT_NOT_IN_GROUP;
        }
        // Map message to G2
        if (ctx->ctrl & AGGR_HASH_OR_ENCODE)

            hash_to_g2_vec(H, msg, msg_len, DST, ctx->DST_len, aug, aug_len);
        else
            encode_to_g2_vec(H, msg, msg_len, DST, ctx->DST_len, aug, aug_len);

        blst_p2_from_jacobian(H, H);

        if (nbits != 0 && scalar != NULL)
        {
            FROM_AFFINE(pk, PK);
            p1_to_vec2x2(p1.xy, p1.zz, pk);
            pointe1_mult_w5_vec(&p1, &p1, scalar, nbits);
            vec2x2_to_p1(pk, p1.xy, p1.zz);
            blst_p1_from_jacobian(pk, pk);
            PK = (const POINTonE13_affine *)pk;
        }
        // --- 3. Accumulate into Pairing Batch ---
        n = ctx->nelems;
        vec_copy(ctx->Q + n, H, sizeof(POINTonE23_affine));
        vec_copy(ctx->P + n, PK, sizeof(POINTonE13_affine));
        // Batch processing (Miller loop)
        if (++n == N_MAX)
        {
            if (ctx->ctrl & AGGR_GT_SET)
            {
                vec384fp12 GT;
                miller_loop_n_vec(GT, ctx->Q, ctx->P, n);
                mul_fp12(ctx->GT, ctx->GT, GT);
            }
            else
            {
                miller_loop_n_vec(ctx->GT, ctx->Q, ctx->P, n);
                ctx->ctrl |= AGGR_GT_SET;
            }
            n = 0;
        }
        ctx->nelems = n;
    }

    return BLST_SUCCESS;
}

static void PAIRING_Commit(PAIRING *ctx)
{
    unsigned int n;

    if ((n = ctx->nelems) != 0)
    {
        if (ctx->ctrl & AGGR_GT_SET)
        {
            vec384fp12 GT;
            miller_loop_n_vec(GT, ctx->Q, ctx->P, n);
            mul_fp12(ctx->GT, ctx->GT, GT);
        }
        else
        {
            miller_loop_n_vec(ctx->GT, ctx->Q, ctx->P, n);
            ctx->ctrl |= AGGR_GT_SET;
        }
        ctx->nelems = 0;
    }
}
BLST_ERROR blst_pairing_chk_n_mul_n_aggr_pk_in_g1_vec(blst_pairing *ctx,
                                                      const blst_p1_affine *PK,
                                                      size_t pk_grpchk,
                                                      const blst_p2_affine *sig,
                                                      size_t sig_grpchk,
                                                      const byte *scalar,
                                                      size_t nbits,
                                                      const void *msg,
                                                      size_t msg_len,
                                                      const void *aug,
                                                      size_t aug_len)
{
    return PAIRING_Aggregate_PK_in_G1_vec(ctx, PK, pk_grpchk, sig, sig_grpchk,
                                          scalar, nbits,
                                          msg, msg_len, aug, aug_len);
}

static int bench_blst_mul_n_aggregate_commit(const aggregate_bench_inputs *in,
                                             size_t n,
                                             const uint8_t *dst, size_t dst_len)
{
    blst_pairing *ctx = bench_new_pairing_ctx(dst, dst_len);
    BLST_ERROR err = BLST_SUCCESS;
    size_t i;

    if (ctx == NULL)
        return 0;

    for (i = 0; i < n; i++)
    {
        blst_p2_affine sig;

        err = blst_p2_uncompress(&sig, in->sigs96[i]);
        if (err != BLST_SUCCESS)
            break;
        err = blst_pairing_chk_n_mul_n_aggr_pk_in_g1(ctx,
                                                     &in->pks[i], 0,
                                                     &sig, 1,
                                                     in->scalars64[i], 64,
                                                     in->msgs32[i], sizeof(in->msgs32[i]),
                                                     NULL, 0);
        if (err != BLST_SUCCESS)
            break;
    }

    if (err == BLST_SUCCESS)
        blst_pairing_commit(ctx);
    free(ctx);
    return err == BLST_SUCCESS;
}

static int bench_vec_mul_n_aggregate_commit(const aggregate_bench_inputs *in,
                                            size_t n,
                                            const uint8_t *dst, size_t dst_len)
{
    blst_pairing *ctx = bench_new_pairing_ctx(dst, dst_len);
    BLST_ERROR err = BLST_SUCCESS;
    size_t i;

    if (ctx == NULL)
        return 0;

    for (i = 0; i < n; i++)
    {
        blst_p2_affine sig;

        err = blst_p2_uncompress(&sig, in->sigs96[i]);
        if (err != BLST_SUCCESS)
            break;
        err = blst_pairing_chk_n_mul_n_aggr_pk_in_g1_vec(ctx,
                                                         &in->pks[i], 0,
                                                         &sig, 1,
                                                         in->scalars64[i], 64,
                                                         in->msgs32[i], sizeof(in->msgs32[i]),
                                                         NULL, 0);
        if (err != BLST_SUCCESS)
            break;
    }

    if (err == BLST_SUCCESS)
        PAIRING_Commit(ctx);
    free(ctx);
    return err == BLST_SUCCESS;
}

static int bench_mav_compressed_range_commit(const aggregate_bench_inputs *in,
                                             size_t n,
                                             const uint8_t *dst, size_t dst_len)
{
    blst_pairing *ctx = bench_new_pairing_ctx(dst, dst_len);
    BLST_ERROR err;

    if (ctx == NULL)
        return 0;

    err = pairing_chk_n_mul_n_aggr_compressed_sig_pk_in_g1_mloop_n_msg32_scalar64_vec(
        ctx,
        in->pks,
        0,
        &in->sigs96[0][0],
        1,
        &in->msgs32[0][0],
        &in->scalars64[0][0],
        n);
    if (err == BLST_SUCCESS)
        PAIRING_Commit(ctx);
    free(ctx);
    return err == BLST_SUCCESS;
}

static void bench_aggregate_paths(const uint8_t *dst, size_t dst_len)
{
    aggregate_bench_inputs in;
    int iter = get_iter_env("AGGREGATE_ALIGN_ITER", 500);
    int warmup = warmup_from_iter(iter);
    size_t n;

    prepare_aggregate_inputs(&in, dst, dst_len);

    printf("\naggregate aligned n=2..8 iter=%d\n", iter);
    printf("blst and vec rows use scalar-mul aggregate and include P2 signature uncompress inside the timed loop.\n");
    printf("mav row uses current compressed MAV range path and includes scalar mul/hash/miller as that path does.\n");
    printf("n, blst_chk_n_mul_n_aggr_uncompress_commit, pairing_chk_n_mul_n_aggr_pk_in_g1_vec_uncompress_commit, mav_compressed_range_commit\n");

    for (n = 2; n <= 8; n++)
    {
        uint64_t blst_cycles = 0;
        uint64_t vec_cycles = 0;
        uint64_t mav_cycles = 0;

        if (!bench_blst_mul_n_aggregate_commit(&in, n, dst, dst_len) ||
            !bench_vec_mul_n_aggregate_commit(&in, n, dst, dst_len) ||
            !bench_mav_compressed_range_commit(&in, n, dst, dst_len))
        {
            fprintf(stderr, "aggregate bench setup failed at n=%zu\n", n);
            exit(1);
        }

        LOAD_CACHE(bench_blst_mul_n_aggregate_commit(&in, n, dst, dst_len), warmup);
        MEASURE_CYCLES(bench_blst_mul_n_aggregate_commit(&in, n, dst, dst_len), iter, blst_cycles);

        LOAD_CACHE(bench_vec_mul_n_aggregate_commit(&in, n, dst, dst_len), warmup);
        MEASURE_CYCLES(bench_vec_mul_n_aggregate_commit(&in, n, dst, dst_len), iter, vec_cycles);

        LOAD_CACHE(bench_mav_compressed_range_commit(&in, n, dst, dst_len), warmup);
        MEASURE_CYCLES(bench_mav_compressed_range_commit(&in, n, dst, dst_len), iter, mav_cycles);

        printf("%zu, %llu (%.0f/item), %llu (%.0f/item), %llu (%.0f/item)\n",
               n,
               (unsigned long long)blst_cycles, (double)blst_cycles / (double)n,
               (unsigned long long)vec_cycles, (double)vec_cycles / (double)n,
               (unsigned long long)mav_cycles, (double)mav_cycles / (double)n);
    }
}

int main(void)
{
    static const uint8_t dst[] = "BLS_SIG_BLS12381G2_XMD:SHA-256_SSWU_RO_POP_";
    uint8_t msg[32];
    uint8_t ikm[32];
    blst_scalar sk;
    blst_p1 pk_jac;
    blst_p2 hash_jac;
    blst_p2 sig_jac;
    blst_p1_affine pk_aff;
    blst_p2_affine sig_aff;
    uint64_t blst_cycles = 0;
    uint64_t v2_cycles = 0;
    uint64_t vec_cycles = 0;
    int iter = get_iter_env("COREVERIFY_ALIGN_ITER", 10000);
    int warmup = warmup_from_iter(iter);
    BLST_ERROR e;

    for (size_t i = 0; i < sizeof(msg); i++)
        msg[i] = (uint8_t)(0x42 + i);
    for (size_t i = 0; i < sizeof(ikm); i++)
        ikm[i] = (uint8_t)(0xa0 + i);

    blst_keygen(&sk, ikm, sizeof(ikm), NULL, 0);
    blst_hash_to_g2(&hash_jac, msg, sizeof(msg), dst, sizeof(dst) - 1, NULL, 0);
    blst_sk_to_pk_in_g1(&pk_jac, &sk);
    blst_sign_pk_in_g1(&sig_jac, &hash_jac, &sk);
    blst_p1_to_affine(&pk_aff, &pk_jac);
    blst_p2_to_affine(&sig_aff, &sig_jac);

    e = blst_core_verify_pk_in_g1(&pk_aff, &sig_aff, 1, msg, sizeof(msg),
                                  dst, sizeof(dst) - 1, NULL, 0);
    if (e != BLST_SUCCESS)
    {
        fprintf(stderr, "blst_core_verify_pk_in_g1 failed: %d\n", e);
        return 1;
    }
    e = core_verify_pk_in_g1_v2(&pk_aff, &sig_aff, 1, msg, sizeof(msg),
                                dst, sizeof(dst) - 1, NULL, 0);
    if (e != BLST_SUCCESS)
    {
        fprintf(stderr, "core_verify_pk_in_g1_v2 failed: %d\n", e);
        return 1;
    }
    e = core_verify_pk_in_g1_vec(&pk_aff, &sig_aff, 1, msg, sizeof(msg),
                                 dst, sizeof(dst) - 1, NULL, 0);
    if (e != BLST_SUCCESS)
    {
        fprintf(stderr, "core_verify_pk_in_g1_vec failed: %d\n", e);
        return 1;
    }

    LOAD_CACHE(blst_core_verify_pk_in_g1(&pk_aff, &sig_aff, 1, msg, sizeof(msg),
                                         dst, sizeof(dst) - 1, NULL, 0),
               warmup);
    MEASURE_CYCLES(blst_core_verify_pk_in_g1(&pk_aff, &sig_aff, 1, msg, sizeof(msg),
                                             dst, sizeof(dst) - 1, NULL, 0),
                   iter, blst_cycles);

    LOAD_CACHE(core_verify_pk_in_g1_v2(&pk_aff, &sig_aff, 1, msg, sizeof(msg),
                                       dst, sizeof(dst) - 1, NULL, 0),
               warmup);
    MEASURE_CYCLES(core_verify_pk_in_g1_v2(&pk_aff, &sig_aff, 1, msg, sizeof(msg),
                                           dst, sizeof(dst) - 1, NULL, 0),
                   iter, v2_cycles);

    LOAD_CACHE(core_verify_pk_in_g1_vec(&pk_aff, &sig_aff, 1, msg, sizeof(msg),
                                        dst, sizeof(dst) - 1, NULL, 0),
               warmup);
    MEASURE_CYCLES(core_verify_pk_in_g1_vec(&pk_aff, &sig_aff, 1, msg, sizeof(msg),
                                            dst, sizeof(dst) - 1, NULL, 0),
                   iter, vec_cycles);

    printf("coreverify aligned msg_len=32 dst_len=%zu iter=%d\n", sizeof(dst) - 1, iter);
    printf("blst_core_verify_pk_in_g1 cycles = %llu\n", (unsigned long long)blst_cycles);
    printf("core_verify_pk_in_g1_v2 cycles = %llu\n", (unsigned long long)v2_cycles);
    printf("core_verify_pk_in_g1_vec cycles = %llu\n", (unsigned long long)vec_cycles);
    if (v2_cycles != 0)
        printf("v2 speedup = %.3f\n", (double)blst_cycles / (double)v2_cycles);
    if (vec_cycles != 0)
        printf("vec speedup = %.3f\n", (double)blst_cycles / (double)vec_cycles);

    bench_aggregate_paths(dst, sizeof(dst) - 1);

    printf("sink = %llu\n", (unsigned long long)bench_sink);

    return 0;
}
