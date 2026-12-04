#ifndef AVXPOS4_PAIRING_H
#define AVXPOS4_PAIRING_H
#include "blst.h"
#include <stddef.h>
#ifdef __cplusplus
extern "C" {
#endif

/* R52 final exponentiation and 1/2/4/8-lane Miller paths, with the existing
 * AVXPoS grouping decisions. Context Fp12 multiplication uses BLST.
 * All boundaries use canonical Montgomery-384 values.
 * CPU: AVX-512 IFMA; the caller performs runtime dispatch.
 *
 * Inputs are trusted subgroup affine points; no curve/subgroup validation
 * occurs here. All-zero affine coordinates denote infinity and contribute
 * identity. n=0 returns one and permits NULL q/p. Work is split into at most
 * 64 finite terms per block, all through native R52 arithmetic. The narrow
 * path shares one accumulator; wide paths share one per SIMD lane across
 * groups and reduce lanes in R52. The final exponent follows
 * BLST's 3*(p^12-1)/r convention, so its output can be compared to BLST.
 *
 * Return 0 on success and -1 for invalid pointers/size. Output is unchanged
 * on failure. Miller output and input arrays must be disjoint. No dynamic
 * allocation, global mutable state or initialization is required. Raw Miller
 * values are implementation-specific; compare after final exponentiation.
 */
int avxpos4_miller_loop_n(blst_fp12 *out, const blst_p2_affine *q,
                        const blst_p1_affine *p, size_t n);

/* Submitted R48 miller_loop_vec(n=1): fused register-resident loop. An
 * infinite q or p gives one. Same raw-value caveat as above. */
int avxpos4_miller_loop_1(blst_fp12 *out, const blst_p2_affine *q,
                          const blst_p1_affine *p);
/* Single/FAV pairing check of the submitted R48 core_verify_pk_in_g1_v2 for
 * q=[H,sig], p=[pk,G1] (pk not negated): returns 1 iff
 * e(pk,H)^-1 * e(G1,sig) == 1. NULL, infinite pk or infinite G1 fail. A finite
 * sig uses the two-way unmerged lanes with GT=lane1*conj(lane0); an infinite
 * sig uses the fused n=1 loop on (H,pk); a (degenerate) infinite H uses the
 * generic infinity-filtering product, i.e. 1 iff sig is also infinite. */
int avxpos4_single_pairing_is_one(const blst_p2_affine q[2], const blst_p1_affine p[2]);
/* In-place out==in, and out==either input for mul, are supported. */
int avxpos4_final_exp(blst_fp12 *out, const blst_fp12 *in);
int avxpos4_fp12_mul(blst_fp12 *out, const blst_fp12 *a, const blst_fp12 *b);
/* True iff final_exp(conjugate(a)*b)==1. Zero and NULL inputs fail. */
int avxpos4_fp12_finalverify(const blst_fp12 *a, const blst_fp12 *b);
/* Empty products and infinity terms are identities. The caller enforces
 * protocol-specific rejection of infinity public keys/signatures. */
int avxpos4_pairing_product_is_one(const blst_p2_affine *q,
                                const blst_p1_affine *p, size_t n);
#ifdef __cplusplus
}
#endif
#endif
