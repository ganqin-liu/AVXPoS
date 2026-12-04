#include "bridge.h"

#include <stdlib.h>
#include <string.h>

#ifdef AVXPOS4_BRIDGE_TEST
void opt_test_event(unsigned slot);
#define OPT_TEST_EVENT(slot) opt_test_event(slot)
#else
#define OPT_TEST_EVENT(slot) ((void)0)
#endif

/* Called by Go benchmarks to isolate cgo call overhead. */
int avx_cgo_noop(void)
{
    return 1;
}

static blst_pairing *new_pairing_ctx(int hash_or_encode,
                                     const uint8_t *dst, size_t dst_len,
                                     uint8_t **mem_out)
{
    size_t sz = blst_pairing_sizeof() + dst_len;
    uint8_t *mem = (uint8_t *)malloc(sz);
    blst_pairing *ctx;
    uint8_t *ctx_dst = NULL;

    if (mem == NULL)
        return NULL;

    ctx = (blst_pairing *)mem;
    if (dst_len != 0)
    {
        if (dst == NULL)
        {
            free(mem);
            return NULL;
        }
        ctx_dst = mem + blst_pairing_sizeof();
        memcpy(ctx_dst, dst, dst_len);
    }

    blst_pairing_init(ctx, hash_or_encode, ctx_dst, dst_len);
    *mem_out = mem;
    OPT_TEST_EVENT(7); /* successfully allocated native pairing context */
    return ctx;
}

/* Compressed-input helper for legacy compressed AggregateVerify/FastAggregateVerify
 * C bridge paths:
 *   bridge.go:AggregateVerifyMinPk
 *   bridge.go:FastAggregateVerifyMinPk
 */
static int load_p1_affines_from_compressed_batch8(const uint8_t *const *pks,
                                                  const size_t *pk_lens,
                                                  size_t start, size_t count,
                                                  blst_p1_affine *out_aff)
{
    uint8_t enc8[8][48];
    size_t j;

    if (pks == NULL || pk_lens == NULL || out_aff == NULL || count == 0 || count > 8)
        return 0;

    for (j = 0; j < count; j++)
    {
        size_t idx = start + j;
        if (pks[idx] == NULL || pk_lens[idx] != 48)
            return 0;
        memcpy(enc8[j], pks[idx], 48);
    }

    return avx_p1s_uncompress_batch8(&enc8[0][0], count, out_aff);
}

/* Compressed-input helper for legacy compressed MultipleAggregateVerify
 * C bridge path:
 *   bridge.go:MultipleAggregateVerifyMinPk
 */
static int load_p2_affines_from_compressed_batch8(const uint8_t *const *sigs,
                                                  const size_t *sig_lens,
                                                  size_t start, size_t count,
                                                  blst_p2_affine *out_aff)
{
    uint8_t enc8[8][96];
    size_t j;

    if (sigs == NULL || sig_lens == NULL || out_aff == NULL || count == 0 || count > 8)
        return 0;

    for (j = 0; j < count; j++)
    {
        size_t idx = start + j;
        if (sigs[idx] == NULL || sig_lens[idx] != 96)
            return 0;
        memcpy(enc8[j], sigs[idx], 96);
    }

    return avx_p2s_uncompress_batch8(&enc8[0][0], count, out_aff);
}

/* Called by bridge.go:VerifyMinPk.
 * Not on the current main Prysm path; VerifyMinPkAffine is used after Go-side
 * decompression/caching.
 */
int avx_verify_pk_in_g1(const uint8_t *pk, size_t pk_len,
                        const uint8_t *sig, size_t sig_len,
                        const uint8_t *msg, size_t msg_len,
                        const uint8_t *dst, size_t dst_len)
{
    blst_p1_affine pk_aff;
    blst_p2_affine sig_aff;

    if (pk == NULL || sig == NULL)
        return 0;
    if (pk_len != 48 || sig_len != 96)
        return 0;

    if (blst_p1_uncompress(&pk_aff, pk) != BLST_SUCCESS)
        return 0;
    if (blst_p2_uncompress(&sig_aff, sig) != BLST_SUCCESS)
        return 0;

    return core_verify_pk_in_g1_v2(&pk_aff, &sig_aff, 1,
                                    msg, msg_len,
                                    dst, dst_len,
                                    NULL, 0) == BLST_SUCCESS;
}

/* Called by bridge.go:VerifyMinPkAffine.
 * Main Go callers:
 *   signature_avx_enabled.go:verifyWithAVXMinPk
 *   signature_avx_enabled.go:fastAggregateVerifyWithAVXMinPk
 */
int avx_verify_pk_in_g1_affine(const blst_p1_affine *pk_aff,
                               const blst_p2_affine *sig_aff,
                               const uint8_t *msg, size_t msg_len,
                               const uint8_t *dst, size_t dst_len)
{
    if (pk_aff == NULL || sig_aff == NULL)
        return 0;

    /* Match blst Go-path behavior: skip extra groupcheck here. */
    return core_verify_pk_in_g1_v2(pk_aff, sig_aff, 1,
                                    msg, msg_len,
                                    dst, dst_len,
                                    NULL, 0) == BLST_SUCCESS;
}

/* Called by bridge.go:newPairingCtx.
 * Used by affine AggregateVerify and MultipleAggregateVerify worker contexts.
 */
void *avx_pairing_new_ctx(const uint8_t *dst, size_t dst_len)
{
    uint8_t *mem = NULL;
    blst_pairing *ctx = new_pairing_ctx(1, dst, dst_len, &mem);
    (void)ctx;
    return mem;
}

/* Called by bridge.go:pairingCtx.free. */
void avx_pairing_free_ctx(void *ctx_mem)
{
    if (ctx_mem != NULL)
    {
        OPT_TEST_EVENT(8);
        free(ctx_mem);
    }
}

/* Called by bridge.go AggregateVerifyMinPkAffine and
 * MultipleAggregateVerifyMinPkAffine to commit worker/main contexts.
 */
int avx_pairing_commit_ctx(void *ctx_mem)
{
    blst_pairing *ctx = (blst_pairing *)ctx_mem;

    if (ctx == NULL)
        return 0;
    blst_pairing_commit(ctx);
    return 1;
}

/* Called by bridge.go:pairingCtx.finalverify. */
int avx_pairing_finalverify_ctx(void *ctx_mem)
{
    blst_pairing *ctx = (blst_pairing *)ctx_mem;
    size_t ok;

    if (ctx == NULL)
        return 0;
    blst_pairing_commit(ctx);
    ok = (size_t)pairing_finalverify_vec(ctx, NULL);
    return ok != 0;
}

/* Called by bridge.go:AggregateVerifyMinPkAffine to attach the aggregate
 * signature to the main context before merging worker pairings.
 */
int avx_pairing_set_sig_in_g1_ctx(void *ctx_mem, const blst_p2_affine *sig_aff)
{
    blst_pairing *ctx = (blst_pairing *)ctx_mem;
    BLST_ERROR err;

    if (ctx == NULL || sig_aff == NULL)
        return 0;

    err = pairing_chk_n_aggr_pk_in_g1_vec(
        ctx,
        NULL,
        0,
        sig_aff,
        0,
        NULL,
        0,
        NULL,
        0);
    return err == BLST_SUCCESS;
}

/* Older generic merge wrapper. Current Go path uses
 * avx_pairing_merge_committed_ctx after explicit commits.
 */
int avx_pairing_merge_ctx(void *ctx_mem, void *other_ctx_mem)
{
    blst_pairing *ctx = (blst_pairing *)ctx_mem;
    blst_pairing *other = (blst_pairing *)other_ctx_mem;

    if (ctx == NULL || other == NULL)
        return 0;

    blst_pairing_commit(ctx);
    blst_pairing_commit(other);
    return avx_pairing_merge_committed_ctx(ctx_mem, other_ctx_mem);
}

/* Called by bridge.go:mergeCommittedPairingCtxsTree and final main merge. */
int avx_pairing_merge_committed_ctx(void *ctx_mem, void *other_ctx_mem)
{
    OPT_TEST_EVENT(9);
    blst_pairing *ctx = (blst_pairing *)ctx_mem;
    blst_pairing *other = (blst_pairing *)other_ctx_mem;
    BLST_ERROR err;

    if (ctx == NULL || other == NULL)
        return 0;

    err = blst_pairing_merge(ctx, other);
    return err == BLST_SUCCESS;
}

/* Batch8 AggregateVerify ctx helper.
 * Current range path normally enters through avx_pairing_chk_n_aggr_pk_in_g1_range_ctx.
 */
int avx_pairing_chk_n_aggr_pk_in_g1_batch8_ctx(void *ctx_mem,
                                                const blst_p1_affine *pks_aff,
                                                const blst_p2_affine *sig_aff,
                                                const uint8_t *msgs32)
{
    blst_pairing *ctx = (blst_pairing *)ctx_mem;
    const void *msg8[8];
    size_t msg_len8[8];
    size_t i;
    BLST_ERROR err;

    if (ctx == NULL || pks_aff == NULL || msgs32 == NULL)
        return 0;

    for (i = 0; i < 8; i++)
    {
        msg8[i] = msgs32 + i * 32;
        msg_len8[i] = 32;
    }

    err = pairing_chk_n_aggr_pk_in_g1_batch8_vec(
        ctx, pks_aff, 0, sig_aff, 0, msg8, msg_len8, NULL, NULL);
    return err == BLST_SUCCESS;
}

/* Single AggregateVerify ctx helper.
 * Used as tail fallback by avx_pairing_chk_n_aggr_pk_in_g1_range_ctx.
 */
int avx_pairing_chk_n_aggr_pk_in_g1_vec_ctx(void *ctx_mem,
                                             const blst_p1_affine *pk_aff,
                                             const blst_p2_affine *sig_aff,
                                             const uint8_t *msg, size_t msg_len)
{
    blst_pairing *ctx = (blst_pairing *)ctx_mem;
    BLST_ERROR err;

    if (ctx == NULL || pk_aff == NULL)
        return 0;
    if (msg == NULL && msg_len != 0)
        return 0;

    err = pairing_chk_n_aggr_pk_in_g1_vec(
        ctx, pk_aff, 0, sig_aff, 0, msg, msg_len, NULL, 0);
    return err == BLST_SUCCESS;
}

/* Called by bridge.go:aggregateRangeIntoCtx.
 * Main Prysm path:
 *   Signature.AggregateVerify -> aggregateVerifyWithAVXMinPk ->
 *   bridge.go:AggregateVerifyMinPkAffine.
 * Dispatches n-sized ranges to 8n/8/4/2/1 pairing kernels.
 */
int avx_pairing_chk_n_aggr_pk_in_g1_range_ctx(void *ctx_mem,
                                               const blst_p1_affine *pks_aff,
                                               const blst_p2_affine *sig_aff,
                                               const uint8_t *msgs32,
                                               size_t n)
{
    blst_pairing *ctx = (blst_pairing *)ctx_mem;
    const void *msg8[8];
    static const size_t msg_len8[8] = {32, 32, 32, 32, 32, 32, 32, 32};
    size_t i = 0;
    int with_sig;

    if (ctx == NULL || pks_aff == NULL || msgs32 == NULL || n == 0)
        return 0;

    /* Full 8-way ranges use AVX 8xn miller loop path. */
    if ((n & 7u) == 0)
    {
        BLST_ERROR err = pairing_chk_n_aggr_pk_in_g1_mloop_n_msg32_vec(
            ctx, pks_aff, 0, sig_aff, 0, msgs32, n);
        if (err == BLST_SUCCESS)
            return 1;
        return 0;
    }

    with_sig = (sig_aff != NULL);
    while (i + 8 <= n)
    {
        BLST_ERROR err;
        size_t j;

        for (j = 0; j < 8; j++)
            msg8[j] = msgs32 + (i + j) * 32;

        err = pairing_chk_n_aggr_pk_in_g1_batch8_vec(
            ctx,
            pks_aff + i,
            0,
            with_sig ? sig_aff : NULL,
            0,
            msg8,
            msg_len8,
            NULL,
            NULL);
        if (err != BLST_SUCCESS)
            return 0;

        with_sig = 0;
        i += 8;
    }

    if (i + 4 <= n)
    {
        BLST_ERROR err = pairing_chk_n_aggr_pk_in_g1_mloop_n_msg32_vec(
            ctx,
            pks_aff + i,
            0,
            with_sig ? sig_aff : NULL,
            0,
            msgs32 + i * 32,
            4);
        if (err != BLST_SUCCESS)
            return 0;
        with_sig = 0;
        i += 4;
    }

    if (i + 2 <= n)
    {
        BLST_ERROR err = pairing_chk_n_aggr_pk_in_g1_mloop_n_msg32_vec(
            ctx,
            pks_aff + i,
            0,
            with_sig ? sig_aff : NULL,
            0,
            msgs32 + i * 32,
            2);
        if (err != BLST_SUCCESS)
            return 0;
        with_sig = 0;
        i += 2;
    }

    for (; i < n; i++)
    {
        BLST_ERROR err = pairing_chk_n_aggr_pk_in_g1_vec(
            ctx,
            pks_aff + i,
            0,
            with_sig ? sig_aff : NULL,
            0,
            msgs32 + i * 32,
            32,
            NULL,
            0);
        if (err != BLST_SUCCESS)
            return 0;
        with_sig = 0;
    }

    return 1;
}

/* Batch8 MultipleAggregateVerify ctx helper with per-signature scalars.
 * Current range path normally enters through
 * avx_pairing_chk_n_mul_n_aggr_pk_in_g1_range_ctx.
 */
int avx_pairing_chk_n_mul_n_aggr_pk_in_g1_sig8_batch8_ctx(void *ctx_mem,
                                                           const blst_p1_affine *pks_aff,
                                                           const blst_p2_affine *sigs_aff,
                                                           const uint8_t *msgs32,
                                                           const uint8_t *scalars64)
{
    blst_pairing *ctx = (blst_pairing *)ctx_mem;
    const byte *scalar8[8];
    size_t scalar_nbits8[8];
    const void *msg8[8];
    size_t msg_len8[8];
    size_t i;
    BLST_ERROR err;

    if (ctx == NULL || pks_aff == NULL || sigs_aff == NULL || msgs32 == NULL || scalars64 == NULL)
        return 0;

    for (i = 0; i < 8; i++)
    {
        scalar8[i] = scalars64 + i * 8;
        scalar_nbits8[i] = 64;
        msg8[i] = msgs32 + i * 32;
        msg_len8[i] = 32;
    }

    err = pairing_chk_n_mul_n_aggr_pk_in_g1_sig8_batch8_vec(
        ctx, pks_aff, 0, sigs_aff, 1, scalar8, scalar_nbits8, msg8, msg_len8, NULL, NULL);
    return err == BLST_SUCCESS;
}

/* Single MultipleAggregateVerify ctx helper.
 * Used as tail fallback by avx_pairing_chk_n_mul_n_aggr_pk_in_g1_range_ctx.
 */
int avx_pairing_chk_n_mul_n_aggr_pk_in_g1_vec_ctx(void *ctx_mem,
                                                   const blst_p1_affine *pk_aff,
                                                   const blst_p2_affine *sig_aff,
                                                   const uint8_t *msg, size_t msg_len,
                                                   const uint8_t *scalar, size_t scalar_nbits)
{
    blst_pairing *ctx = (blst_pairing *)ctx_mem;
    BLST_ERROR err;

    if (ctx == NULL || pk_aff == NULL || sig_aff == NULL || scalar == NULL)
        return 0;
    if (msg == NULL && msg_len != 0)
        return 0;

    err = pairing_chk_n_mul_n_aggr_pk_in_g1_vec(
        ctx, pk_aff, 0, sig_aff, 1, scalar, scalar_nbits, msg, msg_len, NULL, 0);
    return err == BLST_SUCCESS;
}

/* Called by bridge.go:multipleRangeIntoCtx.
 * Main Prysm path:
 *   VerifyMultipleSignatures -> multipleVerifyWithAVXMinPk ->
 *   bridge.go:MultipleAggregateVerifyMinPkAffine.
 * Dispatches n-sized ranges to 8n/8/4/2/1 pairing kernels.
 */
int avx_pairing_chk_n_mul_n_aggr_pk_in_g1_range_ctx(void *ctx_mem,
                                                     const blst_p1_affine *pks_aff,
                                                     const blst_p2_affine *sigs_aff,
                                                     const uint8_t *msgs32,
                                                     const uint8_t *scalars64,
                                                     size_t n)
{
    blst_pairing *ctx = (blst_pairing *)ctx_mem;
    const byte *scalar8[8];
    static const size_t scalar_nbits8[8] = {64, 64, 64, 64, 64, 64, 64, 64};
    const void *msg8[8];
    static const size_t msg_len8[8] = {32, 32, 32, 32, 32, 32, 32, 32};
    size_t i = 0;

    if (ctx == NULL || pks_aff == NULL || sigs_aff == NULL || msgs32 == NULL || scalars64 == NULL || n == 0)
        return 0;

    /* Full 8-way ranges use AVX 8xn miller loop path. */
    if ((n & 7u) == 0)
    {
        BLST_ERROR err = pairing_chk_n_mul_n_aggr_pk_in_g1_mloop_n_msg32_scalar64_vec(
            ctx, pks_aff, 0, sigs_aff, 1, msgs32, scalars64, n);
        if (err == BLST_SUCCESS)
            return 1;
        return 0;
    }

    while (i + 8 <= n)
    {
        BLST_ERROR err;
        size_t j;

        for (j = 0; j < 8; j++)
        {
            scalar8[j] = scalars64 + (i + j) * 8;
            msg8[j] = msgs32 + (i + j) * 32;
        }

        err = pairing_chk_n_mul_n_aggr_pk_in_g1_sig8_batch8_vec(
            ctx,
            pks_aff + i,
            0,
            sigs_aff + i,
            1,
            scalar8,
            scalar_nbits8,
            msg8,
            msg_len8,
            NULL,
            NULL);
        if (err != BLST_SUCCESS)
            return 0;

        i += 8;
    }

    if (i + 4 <= n)
    {
        BLST_ERROR err = pairing_chk_n_mul_n_aggr_pk_in_g1_mloop_n_msg32_scalar64_vec(
            ctx, pks_aff + i, 0, sigs_aff + i, 1, msgs32 + i * 32, scalars64 + i * 8, 4);
        if (err != BLST_SUCCESS)
            return 0;
        i += 4;
    }

    if (i + 2 <= n)
    {
        BLST_ERROR err = pairing_chk_n_mul_n_aggr_pk_in_g1_mloop_n_msg32_scalar64_vec(
            ctx, pks_aff + i, 0, sigs_aff + i, 1, msgs32 + i * 32, scalars64 + i * 8, 2);
        if (err != BLST_SUCCESS)
            return 0;
        i += 2;
    }

    for (; i < n; i++)
    {
        BLST_ERROR err = pairing_chk_n_mul_n_aggr_pk_in_g1_vec(
            ctx,
            pks_aff + i,
            0,
            sigs_aff + i,
            1,
            scalars64 + i * 8,
            64,
            msgs32 + i * 32,
            32,
            NULL,
            0);
        if (err != BLST_SUCCESS)
            return 0;
    }

    return 1;
}

/* Called by bridge.go:compressedMultipleRangeIntoCtx.
 * Main Prysm path:
 *   VerifyMultipleSignatures -> multipleVerifyWithAVXMinPk ->
 *   bridge.go:MultipleAggregateVerifyMinPkCompressedSigs.
 * The C kernel performs signature uncompress, subgroup test, scalar mul,
 * hash-to-curve, and Miller loop inside one range call.
 */
int avx_pairing_chk_n_mul_n_aggr_compressed_sig_pk_in_g1_range_ctx(void *ctx_mem,
                                                                    const blst_p1_affine *pks_aff,
                                                                    const uint8_t *sigs96,
                                                                    const uint8_t *msgs32,
                                                                    const uint8_t *scalars64,
                                                                    size_t n)
{
    blst_pairing *ctx = (blst_pairing *)ctx_mem;
    BLST_ERROR err;

    if (ctx == NULL || pks_aff == NULL || sigs96 == NULL || msgs32 == NULL || scalars64 == NULL || n == 0)
        return 0;

    err = pairing_chk_n_mul_n_aggr_compressed_sig_pk_in_g1_mloop_n_msg32_scalar64_vec(
        ctx, pks_aff, 0, sigs96, 1, msgs32, scalars64, n);
    return err == BLST_SUCCESS;
}

/* Called by bridge.go:FastAggregateVerifyMinPkAffine.
 * Sums contiguous decompressed P1 pubkeys before single verify.
 */
int avx_p1s_add_affine(const blst_p1_affine *pks_aff, size_t n,
                       blst_p1_affine *out_aff)
{
    void *acc_mem;
    size_t i = 0;

    if (pks_aff == NULL || out_aff == NULL || n == 0)
        return 0;

    acc_mem = avx_p1_accum_new();
    if (acc_mem == NULL)
        return 0;

    while (i + 8 <= n)
    {
        if (!avx_p1_accum_add_affine_batch8(acc_mem, pks_aff + i, 8))
        {
            avx_p1_accum_free(acc_mem);
            return 0;
        }
        i += 8;
    }

    if (i < n)
    {
        if (!avx_p1_accum_add_affine_batch8(acc_mem, pks_aff + i, n - i))
        {
            avx_p1_accum_free(acc_mem);
            return 0;
        }
    }

    i = avx_p1_accum_to_affine(acc_mem, out_aff);
    avx_p1_accum_free(acc_mem);
    return (int)i;
}

/* Called by bridge.go:P1UncompressBatch8.
 * Main Go caller:
 *   aggregate_avx_enabled.go:aggregateCompressedP1WithAVX.
 */
int avx_p1s_uncompress_batch8(const uint8_t *pks, size_t n,
                              blst_p1_affine *out_aff)
{
    if (pks == NULL || out_aff == NULL || n == 0 || n > 8)
        return 0;
    return blst_p1s_uncompress_batch8_v8x(out_aff, pks, n) != 0;
}

typedef struct
{
    pointe1_8x acc;
    int empty;
} avx_p1_accum;

/* Called by bridge.go:NewP1Accumulator. */
void *avx_p1_accum_new(void)
{
    avx_p1_accum *acc = NULL;

    if (posix_memalign((void **)&acc, 64, sizeof(*acc)) != 0 || acc == NULL)
        return NULL;
    memset(acc, 0, sizeof(*acc));
    acc->empty = 1;
    return acc;
}

/* Called by bridge.go:P1Accumulator.Free. */
void avx_p1_accum_free(void *acc_mem)
{
    if (acc_mem != NULL)
        free(acc_mem);
}

/* Called by bridge.go:P1Accumulator.AddAffinesBatch8.
 * Main Go callers are P1 aggregate helpers in aggregate_avx_enabled.go.
 */
int avx_p1_accum_add_affine_batch8(void *acc_mem,
                                   const blst_p1_affine *pks_aff,
                                   size_t n)
{
    avx_p1_accum *acc = (avx_p1_accum *)acc_mem;
    pointe1_affine_8x rhs_aff;

    if (acc == NULL || pks_aff == NULL || n == 0 || n > 8)
        return 0;

    if (acc->empty)
    {
        blstp1_affines_to_proj_vec8x_n(&acc->acc, pks_aff, n);
        acc->empty = 0;
    }
    else
    {
        blstp1_affines_to_vec8x_n(&rhs_aff, pks_aff, n);
        pointe1_v8x_dadd_affine(&acc->acc, &acc->acc, &rhs_aff);
    }
    return 1;
}

/* Called by bridge.go:P1Accumulator.Merge.
 * Main Go caller:
 *   aggregate_avx_enabled.go:mergeP1AccumulatorsTree.
 */
int avx_p1_accum_merge(void *dst_mem, void *src_mem)
{
    avx_p1_accum *dst = (avx_p1_accum *)dst_mem;
    avx_p1_accum *src = (avx_p1_accum *)src_mem;

    if (dst == NULL || src == NULL)
        return 0;
    if (src->empty)
        return 1;
    if (dst->empty)
    {
        dst->acc = src->acc;
        dst->empty = 0;
        return 1;
    }

    pointe1_v8x_dadd(&dst->acc, &dst->acc, &src->acc);
    return 1;
}

/* Called by bridge.go:P1Accumulator.ToAffine.
 * Materializes the merged accumulator at the end of Go aggregation.
 */
int avx_p1_accum_to_affine(void *acc_mem, blst_p1_affine *out_aff)
{
    avx_p1_accum *acc = (avx_p1_accum *)acc_mem;
    blst_p1 sum;

    if (acc == NULL || out_aff == NULL || acc->empty)
        return 0;
    pointe1_8x_reduce_421_to_p1(&sum, &acc->acc);
    blst_p1_to_affine(out_aff, &sum);
    return 1;
}

/* Called by bridge.go:P2UncompressBatch8.
 * Main Go callers:
 *   signature_avx_enabled.go:batchUncompressP2IntoAffineBuf
 *   aggregate_avx_enabled.go:aggregateCompressedP2WithAVX
 */
int avx_p2s_uncompress_batch8(const uint8_t *sigs, size_t n,
                              blst_p2_affine *out_aff)
{
    if (sigs == NULL || out_aff == NULL || n == 0 || n > 8)
        return 0;
    return blst_p2s_uncompress_batch8_v8x(out_aff, sigs, n) != 0;
}

/* Called by bridge.go:P2UncompressBatch8Fast.
 * Go callers:
 *   aggregate_avx_enabled.go when PRYSM_AVX_P2_UNCOMPRESS_FAST=1
 */
int avx_p2s_uncompress_batch8_fast(const uint8_t *sigs, size_t n,
                                   blst_p2_affine *out_aff)
{
    if (sigs == NULL || out_aff == NULL || n == 0 || n > 8)
        return 0;
    return blst_p2s_uncompress_batch8_v8x(out_aff, sigs, n) != 0;
}

typedef struct
{
    pointe2_8x acc;
    int empty;
} avx_p2_accum;

/* Called by bridge.go:NewP2Accumulator. */
void *avx_p2_accum_new(void)
{
    avx_p2_accum *acc = NULL;

    if (posix_memalign((void **)&acc, 64, sizeof(*acc)) != 0 || acc == NULL)
        return NULL;
    memset(acc, 0, sizeof(*acc));
    acc->empty = 1;
    return acc;
}

/* Called by bridge.go:P2Accumulator.Free. */
void avx_p2_accum_free(void *acc_mem)
{
    if (acc_mem != NULL)
        free(acc_mem);
}

/* Called by bridge.go:P2Accumulator.AddAffinesBatch8.
 * Main Go callers are P2 aggregate helpers in aggregate_avx_enabled.go.
 */
int avx_p2_accum_add_affine_batch8(void *acc_mem,
                                   const blst_p2_affine *sigs_aff,
                                   size_t n)
{
    avx_p2_accum *acc = (avx_p2_accum *)acc_mem;
    pointe2_affine_8x rhs_aff;

    if (acc == NULL || sigs_aff == NULL || n == 0 || n > 8)
        return 0;

    if (acc->empty)
    {
        blstp2_affines_to_proj_vec8x_n(&acc->acc, sigs_aff, n);
        acc->empty = 0;
    }
    else
    {
        blstp2_affines_to_vec8x_n(&rhs_aff, sigs_aff, n);
        pointe2_v8x_dadd_affine(&acc->acc, &acc->acc, &rhs_aff);
    }
    return 1;
}

/* Called by bridge.go:P2Accumulator.Merge.
 * Main Go caller:
 *   aggregate_avx_enabled.go:mergeP2AccumulatorsTree.
 */
int avx_p2_accum_merge(void *dst_mem, void *src_mem)
{
    avx_p2_accum *dst = (avx_p2_accum *)dst_mem;
    avx_p2_accum *src = (avx_p2_accum *)src_mem;

    if (dst == NULL || src == NULL)
        return 0;
    if (src->empty)
        return 1;
    if (dst->empty)
    {
        dst->acc = src->acc;
        dst->empty = 0;
        return 1;
    }

    pointe2_v8x_dadd(&dst->acc, &dst->acc, &src->acc);
    return 1;
}

/* Called by bridge.go:P2Accumulator.ToAffine.
 * Materializes the merged accumulator at the end of Go aggregation.
 */
int avx_p2_accum_to_affine(void *acc_mem, blst_p2_affine *out_aff)
{
    avx_p2_accum *acc = (avx_p2_accum *)acc_mem;
    blst_p2 sum;

    if (acc == NULL || out_aff == NULL || acc->empty)
        return 0;
    pointe2_8x_reduce_421_to_p2(&sum, &acc->acc);
    blst_p2_to_affine(out_aff, &sum);
    return 1;
}

/* Called by bridge.go:P1AffinesGroupcheckBatch8.
 * Main Go callers are P1 aggregate helpers when groupcheck=true.
 */
int avx_p1_affines_groupcheck_batch8(const blst_p1_affine *pks_aff, size_t n)
{
    if (pks_aff == NULL)
        return 0;
    return p1_affines_groupcheck_batch8_vec(pks_aff, n) != 0;
}

/* Called by bridge.go:P2AffinesGroupcheckBatch8.
 * Main Go callers are P2 aggregate helpers when groupcheck=true.
 */
int avx_p2_affines_groupcheck_batch8(const blst_p2_affine *sigs_aff, size_t n)
{
    if (sigs_aff == NULL)
        return 0;
    return p2_affines_groupcheck_batch8_vec(sigs_aff, n) != 0;
}

/* Called by bridge.go:AggregateVerifyMinPk.
 * Not on the current main Prysm path; affine range ctx path is preferred.
 */
int avx_aggregate_verify_pk_in_g1(const uint8_t *sig, size_t sig_len,
                                  const uint8_t *const *pks, const size_t *pk_lens,
                                  const uint8_t *const *msgs, const size_t *msg_lens,
                                  size_t n,
                                  const uint8_t *dst, size_t dst_len)
{
    uint8_t *mem = NULL;
    blst_pairing *ctx;
    blst_p2_affine sig_aff;
    size_t i = 0;
    int with_sig = 1;

    if (sig == NULL || sig_len != 96 || pks == NULL || pk_lens == NULL || msgs == NULL || msg_lens == NULL || n == 0)
        return 0;
    if (blst_p2_uncompress(&sig_aff, sig) != BLST_SUCCESS)
        return 0;

    ctx = new_pairing_ctx(1, dst, dst_len, &mem);
    if (ctx == NULL)
        return 0;

    while (i + 8 <= n)
    {
        blst_p1_affine pks8[8];
        const void *msg8[8];
        size_t msg_len8[8];
        size_t j;
        BLST_ERROR err;

        for (j = 0; j < 8; j++)
        {
            size_t idx = i + j;
            if (msgs[idx] == NULL && msg_lens[idx] != 0)
            {
                free(mem);
                return 0;
            }
            msg8[j] = msgs[idx];
            msg_len8[j] = msg_lens[idx];
        }

        if (!load_p1_affines_from_compressed_batch8(pks, pk_lens, i, 8, pks8))
        {
            free(mem);
            return 0;
        }

        err = pairing_chk_n_aggr_pk_in_g1_batch8_vec(
            ctx,
            pks8,
            0,
            with_sig ? &sig_aff : NULL,
            0,
            msg8,
            msg_len8,
            NULL,
            NULL);
        if (err != BLST_SUCCESS)
        {
            free(mem);
            return 0;
        }

        with_sig = 0;
        i += 8;
    }

    for (; i < n; i++)
    {
        blst_p1_affine pk_aff;
        BLST_ERROR err;

        if (pks[i] == NULL || pk_lens[i] != 48)
        {
            free(mem);
            return 0;
        }
        if (msgs[i] == NULL && msg_lens[i] != 0)
        {
            free(mem);
            return 0;
        }
        if (blst_p1_uncompress(&pk_aff, pks[i]) != BLST_SUCCESS)
        {
            free(mem);
            return 0;
        }

        err = pairing_chk_n_aggr_pk_in_g1_vec(
            ctx,
            &pk_aff,
            0,
            with_sig ? &sig_aff : NULL,
            0,
            msgs[i],
            msg_lens[i],
            NULL,
            0);
        if (err != BLST_SUCCESS)
        {
            free(mem);
            return 0;
        }

        with_sig = 0;
    }

    blst_pairing_commit(ctx);
    i = (size_t)pairing_finalverify_vec(ctx, NULL);
    free(mem);
    return i != 0;
}

/* Called by older affine aggregate-verify experiments.
 * Current main Go path uses bridge.go:AggregateVerifyMinPkAffine, which splits
 * ranges and calls avx_pairing_chk_n_aggr_pk_in_g1_range_ctx directly.
 */
int avx_aggregate_verify_pk_in_g1_affine(const blst_p2_affine *sig_aff,
                                         const blst_p1_affine *pks_aff,
                                         const uint8_t *msgs32,
                                         size_t n,
                                         const uint8_t *dst, size_t dst_len)
{
    uint8_t *mem = NULL;
    blst_pairing *ctx;
    size_t i = 0;
    int with_sig = 1;

    if (sig_aff == NULL || pks_aff == NULL || msgs32 == NULL || n == 0)
        return 0;

    ctx = new_pairing_ctx(1, dst, dst_len, &mem);
    if (ctx == NULL)
        return 0;

    while (i + 8 <= n)
    {
        const void *msg8[8];
        size_t msg_len8[8];
        size_t j;
        BLST_ERROR err;

        for (j = 0; j < 8; j++)
        {
            msg8[j] = msgs32 + (i + j) * 32;
            msg_len8[j] = 32;
        }

        err = pairing_chk_n_aggr_pk_in_g1_batch8_vec(
            ctx,
            pks_aff + i,
            0,
            with_sig ? sig_aff : NULL,
            0,
            msg8,
            msg_len8,
            NULL,
            NULL);
        if (err != BLST_SUCCESS)
        {
            free(mem);
            return 0;
        }

        with_sig = 0;
        i += 8;
    }

    for (; i < n; i++)
    {
        BLST_ERROR err = pairing_chk_n_aggr_pk_in_g1_vec(
            ctx,
            pks_aff + i,
            0,
            with_sig ? sig_aff : NULL,
            0,
            msgs32 + i * 32,
            32,
            NULL,
            0);
        if (err != BLST_SUCCESS)
        {
            free(mem);
            return 0;
        }
        with_sig = 0;
    }

    blst_pairing_commit(ctx);
    i = (size_t)pairing_finalverify_vec(ctx, NULL);
    free(mem);
    return i != 0;
}

/* Called by bridge.go:FastAggregateVerifyMinPk.
 * Not on the current main Prysm path; FastAggregateVerifyMinPkAffine is used
 * after Go-side decompression/caching.
 */
int avx_fast_aggregate_verify_pk_in_g1(const uint8_t *sig, size_t sig_len,
                                       const uint8_t *const *pks, const size_t *pk_lens,
                                       size_t n,
                                       const uint8_t *msg, size_t msg_len,
                                       const uint8_t *dst, size_t dst_len)
{
    uint8_t *mem = NULL;
    blst_pairing *ctx;
    blst_p2_affine sig_aff;
    size_t i = 0;
    int with_sig = 1;

    if (sig == NULL || sig_len != 96 || pks == NULL || pk_lens == NULL || n == 0)
        return 0;
    if (msg == NULL && msg_len != 0)
        return 0;
    if (blst_p2_uncompress(&sig_aff, sig) != BLST_SUCCESS)
        return 0;

    ctx = new_pairing_ctx(1, dst, dst_len, &mem);
    if (ctx == NULL)
        return 0;

    while (i + 8 <= n)
    {
        blst_p1_affine pks8[8];
        const void *msg8[8];
        size_t msg_len8[8];
        size_t j;
        BLST_ERROR err;

        for (j = 0; j < 8; j++)
        {
            size_t idx = i + j;
            msg8[j] = msg;
            msg_len8[j] = msg_len;
        }

        if (!load_p1_affines_from_compressed_batch8(pks, pk_lens, i, 8, pks8))
        {
            free(mem);
            return 0;
        }

        err = pairing_chk_n_aggr_pk_in_g1_batch8_vec(
            ctx,
            pks8,
            0,
            with_sig ? &sig_aff : NULL,
            0,
            msg8,
            msg_len8,
            NULL,
            NULL);
        if (err != BLST_SUCCESS)
        {
            free(mem);
            return 0;
        }

        with_sig = 0;
        i += 8;
    }

    for (; i < n; i++)
    {
        blst_p1_affine pk_aff;
        BLST_ERROR err;

        if (pks[i] == NULL || pk_lens[i] != 48)
        {
            free(mem);
            return 0;
        }
        if (blst_p1_uncompress(&pk_aff, pks[i]) != BLST_SUCCESS)
        {
            free(mem);
            return 0;
        }

        err = pairing_chk_n_aggr_pk_in_g1_vec(
            ctx,
            &pk_aff,
            0,
            with_sig ? &sig_aff : NULL,
            0,
            msg,
            msg_len,
            NULL,
            0);
        if (err != BLST_SUCCESS)
        {
            free(mem);
            return 0;
        }

        with_sig = 0;
    }

    blst_pairing_commit(ctx);
    i = (size_t)pairing_finalverify_vec(ctx, NULL);
    free(mem);
    return i != 0;
}

/* Called by older affine fast-aggregate-verify experiments.
 * Current main Go path uses bridge.go:FastAggregateVerifyMinPkAffine.
 */
int avx_fast_aggregate_verify_pk_in_g1_affine(const blst_p2_affine *sig_aff,
                                              const blst_p1_affine *pks_aff,
                                              size_t n,
                                              const uint8_t *msg, size_t msg_len,
                                              const uint8_t *dst, size_t dst_len)
{
    blst_p1_affine agg_aff;

    if (sig_aff == NULL || pks_aff == NULL || n == 0)
        return 0;
    if (msg == NULL && msg_len != 0)
        return 0;

    if (!avx_p1s_add_affine(pks_aff, n, &agg_aff))
        return 0;

    return core_verify_pk_in_g1_v2(&agg_aff, sig_aff, 1,
                                    msg, msg_len,
                                    dst, dst_len,
                                    NULL, 0) == BLST_SUCCESS;
}

/* Called by bridge.go:MultipleAggregateVerifyMinPk.
 * Not on the current main Prysm path; MultipleAggregateVerifyMinPkAffine is
 * used after Go-side batch decompression and scalar generation.
 */
int avx_multiple_aggregate_verify_pk_in_g1(const uint8_t *const *sigs, const size_t *sig_lens,
                                           const uint8_t *const *pks, const size_t *pk_lens,
                                           const uint8_t *const *msgs, const size_t *msg_lens,
                                           const uint8_t *const *scalars,
                                           const size_t *scalar_nbits,
                                           size_t n,
                                           const uint8_t *dst, size_t dst_len)
{
    uint8_t *mem = NULL;
    blst_pairing *ctx;
    size_t i;

    if (sigs == NULL || sig_lens == NULL || pks == NULL || pk_lens == NULL || msgs == NULL || msg_lens == NULL ||
        scalars == NULL || scalar_nbits == NULL || n == 0)
        return 0;

    ctx = new_pairing_ctx(1, dst, dst_len, &mem);
    if (ctx == NULL)
        return 0;

    for (i = 0; i < n;)
    {
        size_t count = n - i;
        blst_p2_affine sigs8[8];
        blst_p1_affine pks8[8];
        size_t j;

        if (count > 8)
            count = 8;

        for (j = 0; j < count; j++)
        {
            size_t idx = i + j;
            if (pks[idx] == NULL || sigs[idx] == NULL || scalars[idx] == NULL ||
                pk_lens[idx] != 48 || sig_lens[idx] != 96)
            {
                free(mem);
                return 0;
            }
            if (msgs[idx] == NULL && msg_lens[idx] != 0)
            {
                free(mem);
                return 0;
            }
        }

        if (!load_p2_affines_from_compressed_batch8(sigs, sig_lens, i, count, sigs8))
        {
            free(mem);
            return 0;
        }
        if (!load_p1_affines_from_compressed_batch8(pks, pk_lens, i, count, pks8))
        {
            free(mem);
            return 0;
        }

        for (j = 0; j < count; j++)
        {
            size_t idx = i + j;
            BLST_ERROR err = pairing_chk_n_mul_n_aggr_pk_in_g1_vec(
                ctx,
                &pks8[j],
                0,
                &sigs8[j],
                1,
                scalars[idx],
                scalar_nbits[idx],
                msgs[idx],
                msg_lens[idx],
                NULL,
                0);
            if (err != BLST_SUCCESS)
            {
                free(mem);
                return 0;
            }
        }

        i += count;
    }

    blst_pairing_commit(ctx);
    i = (size_t)pairing_finalverify_vec(ctx, NULL);
    free(mem);
    return i != 0;
}

/* Called by older affine multiple-aggregate-verify experiments.
 * Current main Go path uses bridge.go:MultipleAggregateVerifyMinPkAffine,
 * which splits ranges and calls
 * avx_pairing_chk_n_mul_n_aggr_pk_in_g1_range_ctx directly.
 */
int avx_multiple_aggregate_verify_pk_in_g1_affine(const blst_p2_affine *sigs_aff,
                                                  const blst_p1_affine *pks_aff,
                                                  const uint8_t *msgs32,
                                                  const uint8_t *scalars64,
                                                  size_t n,
                                                  const uint8_t *dst, size_t dst_len)
{
    uint8_t *mem = NULL;
    blst_pairing *ctx;
    size_t i;

    if (sigs_aff == NULL || pks_aff == NULL || msgs32 == NULL || scalars64 == NULL || n == 0)
        return 0;

    ctx = new_pairing_ctx(1, dst, dst_len, &mem);
    if (ctx == NULL)
        return 0;

    /* Signature and PK/message are both processed in 8-way batches. */
    i = 0;
    while (i + 8 <= n)
    {
        const byte *scalar8[8];
        size_t scalar_nbits8[8];
        const void *msg8[8];
        size_t msg_len8[8];
        size_t j;
        BLST_ERROR err;

        for (j = 0; j < 8; j++)
        {
            scalar8[j] = scalars64 + (i + j) * 8;
            scalar_nbits8[j] = 64;
            msg8[j] = msgs32 + (i + j) * 32;
            msg_len8[j] = 32;
        }

        err = pairing_chk_n_mul_n_aggr_pk_in_g1_sig8_batch8_vec(
            ctx,
            pks_aff + i,
            0,
            sigs_aff + i,
            1,
            scalar8,
            scalar_nbits8,
            msg8,
            msg_len8,
            NULL,
            NULL);
        if (err != BLST_SUCCESS)
        {
            free(mem);
            return 0;
        }
        i += 8;
    }

    for (; i < n; i++)
    {
        BLST_ERROR err = pairing_chk_n_mul_n_aggr_pk_in_g1_vec(
            ctx,
            pks_aff + i,
            0,
            sigs_aff + i,
            1,
            scalars64 + i * 8,
            64,
            msgs32 + i * 32,
            32,
            NULL,
            0);
        if (err != BLST_SUCCESS)
        {
            free(mem);
            return 0;
        }
    }

    blst_pairing_commit(ctx);
    i = (size_t)pairing_finalverify_vec(ctx, NULL);
    free(mem);
    return i != 0;
}
