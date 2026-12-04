/* C-level API benchmark for the optimized implementation (opt), mirroring the submitted artifact's
 * test_coreverify_align_bench.c: same keys, messages, scalars, DST, iteration counts, warm-up and RDTSC
 * timing macro.
 *   single verify : blst_core_verify_pk_in_g1 vs avxpos4_single_verify_pk_in_g1 (the function behind
 *                   Prysm's opt Verify path, bridge4.c avx4_verify_affine)
 *   aggregation   : fresh pairing context + range absorption + commit, per verified item, n = 1..8:
 *                   blst (uncompress + blst_pairing_chk_n_mul_n_aggr_pk_in_g1 per item + blst_pairing_commit)
 *                   vs opt (avxpos4_vms8_accumulate over the range + avxpos4_vms8_commit), i.e. what one Prysm
 *                   VerifyMultipleSignatures worker range executes before merge/finalize.
 * Every timed call's result is checked once before timing; a final verification of the opt context is
 * checked against blst for each n (not timed).
 * Build: see setup_build.sh. Run with turbo disabled (TSC == core clock), pinned. */
#define _GNU_SOURCE
#include "blst.h"
#include "avxpos4_verify.h"
#include "avxpos4_vms8.h"
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <x86intrin.h>

static volatile uint64_t bench_sink;
static inline uint64_t read_tsc(void) { return __rdtsc(); }

#define LOAD_CACHE(X, ITER) do { int _i; for (_i = 0; _i < (ITER); _i++) bench_sink ^= (uint64_t)(X); } while (0)
#define MEASURE_CYCLES(X, ITER, OUT) do { int _i; uint64_t _s = read_tsc(); \
    for (_i = 0; _i < (ITER); _i++) bench_sink ^= (uint64_t)(X); \
    uint64_t _e = read_tsc(); (OUT) = (_e - _s) / (uint64_t)(ITER); } while (0)

static int get_iter_env(const char *name, int defval)
{
    const char *s = getenv(name); char *end = NULL; long v;
    if (s == NULL || *s == '\0') return defval;
    v = strtol(s, &end, 10);
    if (end == s || v <= 0) return defval;
    return (int)v;
}
static int warmup_from_iter(int iter) { return iter < 200 ? 200 : iter / 10; }

typedef struct {
    blst_p1_affine pks[8];
    blst_p2_affine sigs_aff[8];
    uint8_t sigs96[8][96];
    uint8_t msgs32[8][32];
    uint8_t scalars64[8][8];
} aggregate_bench_inputs;

static blst_pairing *new_ctx(const uint8_t *dst, size_t dst_len)
{
    blst_pairing *ctx = malloc(blst_pairing_sizeof());
    if (ctx == NULL) return NULL;
    blst_pairing_init(ctx, 1, dst, dst_len);
    return ctx;
}

/* identical to the artifact's prepare_aggregate_inputs */
static void prepare_aggregate_inputs(aggregate_bench_inputs *in, const uint8_t *dst, size_t dst_len)
{
    size_t i, j;
    memset(in, 0, sizeof(*in));
    for (i = 0; i < 8; i++) {
        uint8_t ikm[32]; blst_scalar sk; blst_p1 pk_jac; blst_p2 hash_jac, sig_jac;
        for (j = 0; j < sizeof(ikm); j++) ikm[j] = (uint8_t)(0xb0 + i * 17 + j);
        for (j = 0; j < sizeof(in->msgs32[i]); j++) in->msgs32[i][j] = (uint8_t)(0x30 + i * 11 + j);
        blst_keygen(&sk, ikm, sizeof(ikm), NULL, 0);
        blst_hash_to_g2(&hash_jac, in->msgs32[i], sizeof(in->msgs32[i]), dst, dst_len, NULL, 0);
        blst_sk_to_pk_in_g1(&pk_jac, &sk);
        blst_sign_pk_in_g1(&sig_jac, &hash_jac, &sk);
        blst_p1_to_affine(&in->pks[i], &pk_jac);
        blst_p2_to_affine(&in->sigs_aff[i], &sig_jac);
        blst_p2_affine_compress(in->sigs96[i], &in->sigs_aff[i]);
        in->scalars64[i][7] = (uint8_t)(i + 1);
    }
}

static int blst_range_commit(const aggregate_bench_inputs *in, size_t n, const uint8_t *dst, size_t dst_len)
{
    blst_pairing *ctx = new_ctx(dst, dst_len); BLST_ERROR err = BLST_SUCCESS; size_t i;
    if (ctx == NULL) return 0;
    for (i = 0; i < n; i++) {
        blst_p2_affine sig;
        err = blst_p2_uncompress(&sig, in->sigs96[i]);
        if (err != BLST_SUCCESS) break;
        err = blst_pairing_chk_n_mul_n_aggr_pk_in_g1(ctx, &in->pks[i], 0, &sig, 1, in->scalars64[i], 64,
                                                     in->msgs32[i], sizeof(in->msgs32[i]), NULL, 0);
        if (err != BLST_SUCCESS) break;
    }
    if (err == BLST_SUCCESS) blst_pairing_commit(ctx);
    free(ctx);
    return err == BLST_SUCCESS;
}

static int opt_range_commit(const aggregate_bench_inputs *in, size_t n, const uint8_t *dst, size_t dst_len)
{
    blst_pairing *ctx = new_ctx(dst, dst_len); BLST_ERROR err;
    if (ctx == NULL) return 0;
    err = avxpos4_vms8_accumulate(ctx, in->pks, 0, &in->sigs96[0][0], 1, &in->msgs32[0][0], &in->scalars64[0][0], n);
    if (err == BLST_SUCCESS) avxpos4_vms8_commit(ctx);
    free(ctx);
    return err == BLST_SUCCESS;
}

/* untimed end-to-end agreement check: opt context finalizes to the same verdict as blst */
static int verdicts_agree(const aggregate_bench_inputs *in, size_t n, const uint8_t *dst, size_t dst_len)
{
    blst_pairing *a = new_ctx(dst, dst_len), *b = new_ctx(dst, dst_len); size_t i; int va, vb, ok = 1;
    for (i = 0; i < n && ok; i++) {
        blst_p2_affine sig;
        ok = blst_p2_uncompress(&sig, in->sigs96[i]) == BLST_SUCCESS &&
             blst_pairing_chk_n_mul_n_aggr_pk_in_g1(a, &in->pks[i], 0, &sig, 1, in->scalars64[i], 64,
                                                    in->msgs32[i], 32, NULL, 0) == BLST_SUCCESS;
    }
    blst_pairing_commit(a); va = ok && blst_pairing_finalverify(a, NULL);
    vb = avxpos4_vms8_accumulate(b, in->pks, 0, &in->sigs96[0][0], 1, &in->msgs32[0][0], &in->scalars64[0][0], n)
         == BLST_SUCCESS;
    avxpos4_vms8_commit(b); vb = vb && avxpos4_vms8_finalverify(b);
    free(a); free(b);
    return va == 1 && vb == 1;
}

int main(void)
{
    static const uint8_t dst[] = "BLS_SIG_BLS12381G2_XMD:SHA-256_SSWU_RO_POP_";
    uint8_t msg[32], ikm[32]; blst_scalar sk; blst_p1 pk_jac; blst_p2 hash_jac, sig_jac;
    blst_p1_affine pk_aff; blst_p2_affine sig_aff;
    uint64_t blst_cycles = 0, opt_cycles = 0;
    int iter = get_iter_env("COREVERIFY_ALIGN_ITER", 10000), warmup = warmup_from_iter(iter);
    size_t i, n;

    for (i = 0; i < sizeof(msg); i++) msg[i] = (uint8_t)(0x42 + i);
    for (i = 0; i < sizeof(ikm); i++) ikm[i] = (uint8_t)(0xa0 + i);
    blst_keygen(&sk, ikm, sizeof(ikm), NULL, 0);
    blst_hash_to_g2(&hash_jac, msg, sizeof(msg), dst, sizeof(dst) - 1, NULL, 0);
    blst_sk_to_pk_in_g1(&pk_jac, &sk);
    blst_sign_pk_in_g1(&sig_jac, &hash_jac, &sk);
    blst_p1_to_affine(&pk_aff, &pk_jac);
    blst_p2_to_affine(&sig_aff, &sig_jac);

    if (blst_core_verify_pk_in_g1(&pk_aff, &sig_aff, 1, msg, 32, dst, sizeof(dst) - 1, NULL, 0) != BLST_SUCCESS ||
        avxpos4_single_verify_pk_in_g1(&pk_aff, &sig_aff, msg, 32, dst, sizeof(dst) - 1, NULL, 0) != BLST_SUCCESS) {
        fprintf(stderr, "single verify setup failed\n"); return 1;
    }
    LOAD_CACHE(blst_core_verify_pk_in_g1(&pk_aff, &sig_aff, 1, msg, 32, dst, sizeof(dst) - 1, NULL, 0), warmup);
    MEASURE_CYCLES(blst_core_verify_pk_in_g1(&pk_aff, &sig_aff, 1, msg, 32, dst, sizeof(dst) - 1, NULL, 0), iter, blst_cycles);
    LOAD_CACHE(avxpos4_single_verify_pk_in_g1(&pk_aff, &sig_aff, msg, 32, dst, sizeof(dst) - 1, NULL, 0), warmup);
    MEASURE_CYCLES(avxpos4_single_verify_pk_in_g1(&pk_aff, &sig_aff, msg, 32, dst, sizeof(dst) - 1, NULL, 0), iter, opt_cycles);
    printf("coreverify aligned msg_len=32 dst_len=%zu iter=%d\n", sizeof(dst) - 1, iter);
    printf("blst_core_verify_pk_in_g1 cycles = %llu\n", (unsigned long long)blst_cycles);
    printf("opt_single_verify_pk_in_g1 cycles = %llu\n", (unsigned long long)opt_cycles);
    printf("opt speedup = %.3f\n", (double)blst_cycles / (double)opt_cycles);

    {
        aggregate_bench_inputs in;
        int aiter = get_iter_env("AGGREGATE_ALIGN_ITER", 500), awarm = warmup_from_iter(aiter);
        prepare_aggregate_inputs(&in, dst, sizeof(dst) - 1);
        printf("\naggregate aligned n=1..8 iter=%d\n", aiter);
        printf("n, blst_chk_n_mul_n_aggr_uncompress_commit, opt_vms8_accumulate_commit, verdicts_agree\n");
        for (n = 1; n <= 8; n++) {
            uint64_t bc = 0, oc = 0; int agree;
            if (!blst_range_commit(&in, n, dst, sizeof(dst) - 1) || !opt_range_commit(&in, n, dst, sizeof(dst) - 1)) {
                fprintf(stderr, "aggregate setup failed at n=%zu\n", n); return 1;
            }
            agree = verdicts_agree(&in, n, dst, sizeof(dst) - 1);
            if (!agree) { fprintf(stderr, "verdict mismatch at n=%zu\n", n); return 1; }
            LOAD_CACHE(blst_range_commit(&in, n, dst, sizeof(dst) - 1), awarm);
            MEASURE_CYCLES(blst_range_commit(&in, n, dst, sizeof(dst) - 1), aiter, bc);
            LOAD_CACHE(opt_range_commit(&in, n, dst, sizeof(dst) - 1), awarm);
            MEASURE_CYCLES(opt_range_commit(&in, n, dst, sizeof(dst) - 1), aiter, oc);
            printf("%zu, %llu (%.0f/item), %llu (%.0f/item), %d\n", n,
                   (unsigned long long)bc, (double)bc / (double)n, (unsigned long long)oc, (double)oc / (double)n, agree);
        }
    }
    printf("sink = %llu\n", (unsigned long long)bench_sink);
    return 0;
}
