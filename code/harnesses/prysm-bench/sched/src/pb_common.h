/* Miller loop / final exponentiation benchmark: shared inputs, timer, output.
 * Timer and warm-up as test_lowlevel_bench/test_millerloop_batch_bench
 * (cpuid;rdtsc;cpuid around ITER calls; warm-up max(200, ITER/10)), taken
 * from t13_common.h. Inputs extend test_millerloop_batch_bench.c's
 * make_miller_inputs (ikm byte i+151) to 64 pairs.
 * Output: PB,<row>,<n>,<impl>,<round>,<iters>,<tsc_per_call>
 * One call processes n pairs (Miller) or one Fp12 (final exponentiation). */
#ifndef PB_COMMON_H
#define PB_COMMON_H
#include "t13_common.h"
#define PB_MAX 64
static const int pb_sched_n[] = {1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,24,32,48,64};

static void pb_make_inputs(blst_p2_affine q[PB_MAX], blst_p1_affine p[PB_MAX])
{
    for (int i = 0; i < PB_MAX; i++) {
        blst_scalar sk; unsigned char ikm[32]; blst_p2 q2; blst_p1 p1;
        memset(ikm, i + 151, sizeof(ikm));
        blst_keygen(&sk, ikm, sizeof(ikm), NULL, 0);
        blst_sk_to_pk_in_g2(&q2, &sk); blst_sk_to_pk_in_g1(&p1, &sk);
        blst_p2_to_affine(&q[i], &q2); blst_p1_to_affine(&p[i], &p1);
    }
}
/* Single/FAV equation inputs: q=[H,sig], p=[pk,G1] with sig=a*H, pk=a*G1. */
static void pb_make_single(blst_p2_affine q[2], blst_p1_affine p[2], const blst_p2_affine *h)
{
    byte a[32] = {0}; a[0] = 0x2d; a[9] = 0x71; a[17] = 0x05;
    blst_p2 hj, sj; blst_p1 pj;
    blst_p2_from_affine(&hj, h); blst_p2_mult(&sj, &hj, a, 256);
    blst_p1_mult(&pj, blst_p1_generator(), a, 256);
    q[0] = *h; blst_p2_to_affine(&q[1], &sj);
    blst_p1_to_affine(&p[0], &pj); p[1] = *blst_p1_affine_generator();
}
static inline void pb_emit(const char *row, int n, const char *impl, int round, int iter, double tsc)
{ printf("PB,%s,%d,%s,%d,%d,%.1f\n", row, n, impl, round, iter, tsc); fflush(stdout); }
/* blst reference: final_exp(prod e(p_i,q_i)) */
static void pb_blst_gt(blst_fp12 *gt, const blst_p2_affine *q, const blst_p1_affine *p, int n)
{
    const blst_p2_affine *qp[PB_MAX]; const blst_p1_affine *pp[PB_MAX];
    for (int i = 0; i < n; i++) { qp[i] = q + i; pp[i] = p + i; }
    blst_fp12 m; blst_miller_loop_n(&m, qp, pp, (size_t)n); blst_final_exp(gt, &m);
}
#endif
