/* Front-end stage widths of the optimized implementation (opt), paper revision (experiment 1c).
 * Measures, per VMS front-end stage, one call of each width as the production route calls it
 * (src/generated/vms8_aggregate.h with the production configuration; exported entry points):
 *   decode  : avxpos4_p2s_uncompress_batch8_v8x(k<=8), _batch4_v4x(k<=4), _batch2_v2x(2), blst_p2_uncompress(1)
 *   sub_g2  : avxpos4_p2_affines_groupcheck_batch8/4/2, avxpos4_p2_affine_groupcheck1_compat
 *   pmul_g1 : avxpos4_p1_affine_pmul8/4/2 (affine -> Jacobian), avxpos4_p1_affine_pmul1_compat
 *   sum_g2  : avxpos4_p2_affine_pmul_sum8/4/2 (weighted G2 sum), avxpos4_p2_affine_pmul1_compat
 *   hash    : avxpos4_hash_to_g2_8x/4x/2x/1x
 *   add_g2  : blst_p2_add (cost of combining two partial G2 sums)
 * Padded calls (k < width) are what the route does for 3,5,6,7; only decode takes k, the others are timed at
 * full width. Every call is checked once against blst. Timer: t13_common.h (cpuid;rdtsc;cpuid).
 * Output: F,<stage>,<width>,<k>,<round>,<iters>,<tsc_per_call>.  Usage: frontend_bench [--check] [--iter N] [--rounds R] */
#include "t13_common.h"
#include "avxpos4_vms8.h"
#include "avxpos4_frontend4.h"
#include "avxpos4_frontend2.h"
#include "avxpos4_hash1.h"
#include "avxpos4_hash2.h"
#include "avxpos4_hash4.h"
#include "avxpos4_pmul1.h"
#include "avxpos4_pmul2.h"
#include "avxpos4_pmul4.h"
#include "avxpos4_pmul8.h"
#include "frontend1_compat.h"
#include "avxpos4_sum8.h"

static const uint8_t DST[] = "BLS_SIG_BLS12381G2_XMD:SHA-256_SSWU_RO_POP_";
#define DL (sizeof(DST) - 1)
static blst_p1_affine pk[8]; static blst_p2_affine sig[8]; static uint8_t sig96[8][96];
static uint8_t msg[8][32]; static uint8_t sc[8][8]; static const uint8_t *scp[8];
static const unsigned char *mp[8]; static size_t ml[8]; static const unsigned char *augp[8]; static size_t augl[8];

static void inputs(void)
{
    for (int i = 0; i < 8; i++) {
        unsigned char ikm[32]; blst_scalar sk; blst_p1 a; blst_p2 h, s;
        t13_seed_bytes(ikm, 0x7000 + (uint64_t)i); blst_keygen(&sk, ikm, 32, NULL, 0);
        for (int j = 0; j < 32; j++) msg[i][j] = (uint8_t)(0x30 + i * 11 + j);
        blst_hash_to_g2(&h, msg[i], 32, DST, DL, NULL, 0); blst_sign_pk_in_g1(&s, &h, &sk);
        blst_sk_to_pk_in_g1(&a, &sk); blst_p1_to_affine(&pk[i], &a); blst_p2_to_affine(&sig[i], &s);
        blst_p2_affine_compress(sig96[i], &sig[i]);
        t13_seed_bytes(ikm, 0x8000 + (uint64_t)i); memcpy(sc[i], ikm, 8); sc[i][7] |= 0x80; scp[i] = sc[i];
        mp[i] = msg[i]; ml[i] = 32; augp[i] = NULL; augl[i] = 0;
    }
}

static void check(void)
{
    unsigned k = 0; blst_p2_affine o[8]; blst_p1 p1o[8], e1; blst_p2 p2o[8], e2, acc;
    for (int n = 1; n <= 8; n++) { memset(o, 0, sizeof(o)); T13_REQUIRE(avxpos4_p2s_uncompress_batch8_v8x(o, &sig96[0][0], (size_t)n));
        for (int i = 0; i < n; i++) { T13_REQUIRE(blst_p2_affine_is_equal(&o[i], &sig[i])); k++; } }
    for (int n = 1; n <= 4; n++) { memset(o, 0, sizeof(o)); T13_REQUIRE(avxpos4_p2s_uncompress_batch4_v4x(o, &sig96[0][0], (size_t)n));
        for (int i = 0; i < n; i++) { T13_REQUIRE(blst_p2_affine_is_equal(&o[i], &sig[i])); k++; } }
    T13_REQUIRE(avxpos4_p2s_uncompress_batch2_v2x(o, &sig96[0][0], 2)); T13_REQUIRE(blst_p2_affine_is_equal(&o[1], &sig[1])); k++;
    T13_REQUIRE(avxpos4_p2_affines_groupcheck_batch8(sig, 8) && avxpos4_p2_affines_groupcheck_batch4(sig, 4) &&
                avxpos4_p2_affines_groupcheck_batch2(sig, 2) && avxpos4_p2_affine_groupcheck1_compat(sig)); k += 4;
    T13_REQUIRE(!avxpos4_p1_affine_pmul8(p1o, pk, scp, 64));
    for (int i = 0; i < 8; i++) { blst_p1_from_affine(&e1, &pk[i]); blst_p1_mult(&e1, &e1, sc[i], 64); T13_REQUIRE(blst_p1_is_equal(&p1o[i], &e1)); k++; }
    T13_REQUIRE(!avxpos4_p1_affine_pmul4(p1o, pk, scp, 64)); blst_p1_from_affine(&e1, &pk[3]); blst_p1_mult(&e1, &e1, sc[3], 64); T13_REQUIRE(blst_p1_is_equal(&p1o[3], &e1)); k++;
    T13_REQUIRE(!avxpos4_p1_affine_pmul2(p1o, pk, scp, 64)); blst_p1_from_affine(&e1, &pk[1]); blst_p1_mult(&e1, &e1, sc[1], 64); T13_REQUIRE(blst_p1_is_equal(&p1o[1], &e1)); k++;
    avxpos4_p1_affine_pmul1_compat(p1o, pk, sc[0], 64); blst_p1_from_affine(&e1, &pk[0]); blst_p1_mult(&e1, &e1, sc[0], 64); T13_REQUIRE(blst_p1_is_equal(&p1o[0], &e1)); k++;
    for (int w = 1; w <= 8; w *= 2) {
        for (int i = 0; i < w; i++) { blst_p2_from_affine(&e2, &sig[i]); blst_p2_mult(&e2, &e2, sc[i], 64);
                                      if (i == 0) acc = e2; else blst_p2_add(&acc, &acc, &e2); }
        if (w == 8) T13_REQUIRE(!avxpos4_p2_affine_pmul_sum8(p2o, sig, scp, 64));
        if (w == 4) T13_REQUIRE(!avxpos4_p2_affine_pmul_sum4(p2o, sig, scp, 64));
        if (w == 2) T13_REQUIRE(!avxpos4_p2_affine_pmul_sum2(p2o, sig, scp, 64));
        if (w == 1) avxpos4_p2_affine_pmul1_compat(p2o, sig, sc[0], 64);
        T13_REQUIRE(blst_p2_is_equal(&p2o[0], &acc)); k++;
    }
    avxpos4_hash_to_g2_8x(p2o, mp, ml, DST, DL, augp, augl);
    for (int i = 0; i < 8; i++) { blst_hash_to_g2(&e2, msg[i], 32, DST, DL, NULL, 0); T13_REQUIRE(blst_p2_is_equal(&p2o[i], &e2)); k++; }
    avxpos4_hash_to_g2_4x(p2o, mp, ml, DST, DL, NULL, NULL); blst_hash_to_g2(&e2, msg[3], 32, DST, DL, NULL, 0); T13_REQUIRE(blst_p2_is_equal(&p2o[3], &e2)); k++;
    avxpos4_hash_to_g2_2x(p2o, mp, ml, DST, DL, NULL, NULL); blst_hash_to_g2(&e2, msg[1], 32, DST, DL, NULL, 0); T13_REQUIRE(blst_p2_is_equal(&p2o[1], &e2)); k++;
    avxpos4_hash_to_g2_1x(p2o, msg[0], 32, DST, DL, NULL, 0); blst_hash_to_g2(&e2, msg[0], 32, DST, DL, NULL, 0); T13_REQUIRE(blst_p2_is_equal(&p2o[0], &e2)); k++;
    printf("CHECK PASS frontend: %u results equal blst\n", k);
}

#define EMIT(st, w, k) printf("F,%s,%d,%d,%d,%d,%.1f\n", st, w, k, round, it, t), fflush(stdout)
int main(int argc, char **argv)
{
    t13_args a = t13_parse(argc, argv); inputs(); check(); if (a.check) return 0;
    int it = a.iter; double t; blst_p2_affine o[8]; blst_p1 p1o[8]; blst_p2 p2o[8]; volatile uint64_t ok = 0;
    for (int round = 0; round < a.rounds; round++) {
        for (int k = 1; k <= 8; k++) { T13_MEASURE(ok += avxpos4_p2s_uncompress_batch8_v8x(o, &sig96[0][0], (size_t)k), it, t); EMIT("decode", 8, k); }
        for (int k = 1; k <= 4; k++) { T13_MEASURE(ok += avxpos4_p2s_uncompress_batch4_v4x(o, &sig96[0][0], (size_t)k), it, t); EMIT("decode", 4, k); }
        T13_MEASURE(ok += avxpos4_p2s_uncompress_batch2_v2x(o, &sig96[0][0], 2), it, t); EMIT("decode", 2, 2);
        T13_MEASURE(ok += (uint64_t)blst_p2_uncompress(o, sig96[0]), it, t); EMIT("decode", 1, 1);
        T13_MEASURE(ok += avxpos4_p2_affines_groupcheck_batch8(sig, 8), it, t); EMIT("sub_g2", 8, 8);
        T13_MEASURE(ok += avxpos4_p2_affines_groupcheck_batch4(sig, 4), it, t); EMIT("sub_g2", 4, 4);
        T13_MEASURE(ok += avxpos4_p2_affines_groupcheck_batch2(sig, 2), it, t); EMIT("sub_g2", 2, 2);
        T13_MEASURE(ok += avxpos4_p2_affine_groupcheck1_compat(sig), it, t); EMIT("sub_g2", 1, 1);
        T13_MEASURE(ok += (uint64_t)avxpos4_p1_affine_pmul8(p1o, pk, scp, 64) + p1o[0].x.l[0], it, t); EMIT("pmul_g1", 8, 8);
        T13_MEASURE(ok += (uint64_t)avxpos4_p1_affine_pmul4(p1o, pk, scp, 64) + p1o[0].x.l[0], it, t); EMIT("pmul_g1", 4, 4);
        T13_MEASURE(ok += (uint64_t)avxpos4_p1_affine_pmul2(p1o, pk, scp, 64) + p1o[0].x.l[0], it, t); EMIT("pmul_g1", 2, 2);
        T13_MEASURE((avxpos4_p1_affine_pmul1_compat(p1o, pk, sc[0], 64), ok += p1o[0].x.l[0]), it, t); EMIT("pmul_g1", 1, 1);
        T13_MEASURE(ok += (uint64_t)avxpos4_p2_affine_pmul_sum8(p2o, sig, scp, 64) + p2o[0].x.fp[0].l[0], it, t); EMIT("sum_g2", 8, 8);
        T13_MEASURE(ok += (uint64_t)avxpos4_p2_affine_pmul_sum4(p2o, sig, scp, 64) + p2o[0].x.fp[0].l[0], it, t); EMIT("sum_g2", 4, 4);
        T13_MEASURE(ok += (uint64_t)avxpos4_p2_affine_pmul_sum2(p2o, sig, scp, 64) + p2o[0].x.fp[0].l[0], it, t); EMIT("sum_g2", 2, 2);
        T13_MEASURE((avxpos4_p2_affine_pmul1_compat(p2o, sig, sc[0], 64), ok += p2o[0].x.fp[0].l[0]), it, t); EMIT("sum_g2", 1, 1);
        T13_MEASURE((avxpos4_hash_to_g2_8x(p2o, mp, ml, DST, DL, augp, augl), ok += p2o[0].x.fp[0].l[0]), it, t); EMIT("hash", 8, 8);
        T13_MEASURE((avxpos4_hash_to_g2_4x(p2o, mp, ml, DST, DL, NULL, NULL), ok += p2o[0].x.fp[0].l[0]), it, t); EMIT("hash", 4, 4);
        T13_MEASURE((avxpos4_hash_to_g2_2x(p2o, mp, ml, DST, DL, NULL, NULL), ok += p2o[0].x.fp[0].l[0]), it, t); EMIT("hash", 2, 2);
        T13_MEASURE((avxpos4_hash_to_g2_1x(p2o, msg[0], 32, DST, DL, NULL, 0), ok += p2o[0].x.fp[0].l[0]), it, t); EMIT("hash", 1, 1);
        { blst_p2 x, y; blst_p2_from_affine(&x, &sig[0]); blst_p2_from_affine(&y, &sig[1]);
          T13_MEASURE((blst_p2_add(&x, &x, &y), ok += x.x.fp[0].l[0]), it, t); EMIT("add_g2", 1, 1); }
    }
    printf("sink=%llu\n", (unsigned long long)(ok + t13_sink));
    return 0;
}
