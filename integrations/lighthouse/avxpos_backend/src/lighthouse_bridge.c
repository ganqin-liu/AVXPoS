#include "bridge.h"

#include <stdint.h>
#include <stdlib.h>

/*
 * Rust-facing, contiguous-input adapter for Lighthouse SignatureSet batches.
 *
 * Lighthouse has already subgroup-checked every signature and validated every
 * source public key before aggregating each set. The native path decompresses
 * the normalized aggregate public keys and signatures, but does not repeat
 * those subgroup checks.
 */
void *avxpos_lighthouse_accumulate_range(const uint8_t *sigs96,
                                         const uint8_t *pks48,
                                         const uint8_t *msgs32,
                                         const uint8_t *scalars64,
                                         size_t n,
                                         const uint8_t *dst,
                                         size_t dst_len)
{
    blst_p1_affine *pks_aff = NULL;
    void *ctx = NULL;
    size_t i;

    if (sigs96 == NULL || pks48 == NULL || msgs32 == NULL ||
        scalars64 == NULL || n == 0 || (dst == NULL && dst_len != 0))
        return NULL;
    if (n > SIZE_MAX / sizeof(*pks_aff))
        return NULL;

    pks_aff = (blst_p1_affine *)malloc(n * sizeof(*pks_aff));
    if (pks_aff == NULL)
        return NULL;

    for (i = 0; i < n;)
    {
        size_t take = n - i;
        if (take > 8)
            take = 8;
        if (!avx_p1s_uncompress_batch8(pks48 + i * 48, take, pks_aff + i))
            goto out;
        i += take;
    }

    ctx = avx_pairing_new_ctx(dst, dst_len);
    if (ctx == NULL)
        goto out;
    if (pairing_chk_n_mul_n_aggr_compressed_sig_pk_in_g1_mloop_n_msg32_scalar64_vec(
            (blst_pairing *)ctx, pks_aff, 0, sigs96, 0,
            msgs32, scalars64, n) != BLST_SUCCESS)
        goto out;
    if (!avx_pairing_commit_ctx(ctx))
        goto out;

    free(pks_aff);
    return ctx;

out:
    avx_pairing_free_ctx(ctx);
    free(pks_aff);
    return NULL;
}

int avxpos_lighthouse_merge_contexts(void *dst, void *src)
{
    return avx_pairing_merge_committed_ctx(dst, src);
}

int avxpos_lighthouse_finalverify(void *ctx)
{
    return avx_pairing_finalverify_ctx(ctx);
}

void avxpos_lighthouse_free_context(void *ctx)
{
    avx_pairing_free_ctx(ctx);
}
