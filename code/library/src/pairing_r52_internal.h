#ifndef AVXPOS4_PAIRING_R52_INTERNAL_H
#define AVXPOS4_PAIRING_R52_INTERNAL_H
#include "blst.h"
#include <stddef.h>
#include <stdint.h>

/* Private tower: u^2=-1, v^3=u+1, w^2=v. Each Fp2 has eight
 * radix-52 digits, interleaved [real,imaginary], Montgomery R=2^416.
 * Every input/output component is normalized and in [0,2p).
 * Arithmetic supports exact aliases, not partial overlaps. Boundary functions
 * require disjoint objects; external BLST values are canonical R=2^384.
 * No native tower object may be stored in a blst_pairing context. */
typedef struct { uint64_t v[16]; } r52_fp2;
typedef struct { r52_fp2 c[3]; } r52_fp6;
typedef struct { r52_fp6 c[2]; } r52_fp12;
typedef struct { r52_fp2 x,y,z; } r52_g2;

/* Line coefficients precede multiplication by (-2Px,2Py). The point output
 * may alias its input; line storage must not overlap either point. */
void r52_line_double(r52_fp6 *,r52_g2 *,const r52_g2 *);
void r52_line_add(r52_fp6 *,r52_g2 *,const r52_g2 *,const r52_fp2 q[2]);
/* Original R48 coefficient placement over normalized R52 fields. The two
 * routines above remain independent single-Fp2 algebraic controls. */
void r52_line_double_layout(r52_fp6 *,r52_g2 *,const r52_g2 *);
void r52_line_add_layout(r52_fp6 *,r52_g2 *,const r52_g2 *,const r52_fp2 q[2]);
/* Px2 holds ((-2Px,-2Px),(2Py,2Py)) with each coordinate duplicated into
 * both components. Evaluation multiplies l1 by -2Px and l2 by 2Py with one
 * four-lane Fp product; used by the narrow loop and the fused first step. */
void r52_line_evaluate(r52_fp6 *,const r52_fp2 px2[2]);
void r52_miller_prepare(r52_g2 *t,r52_fp2 aq[2],r52_fp2 px2[2],
                        const blst_p2_affine *q,const blst_p1_affine *p);
/* R48 miller_loop_vec (n=1): start_dbl_n_vec, five fused register-resident
 * add_n_dbl_n_vector segments, conjugation. Infinity in q or p gives one. */
int r52_miller_1_fused(r52_fp12 *out,const blst_p2_affine *q,const blst_p1_affine *p);
void r52_fp12_mul_layout(r52_fp12 *,const r52_fp12 *,const r52_fp12 *);
void r52_fp12_sqr_layout(r52_fp12 *,const r52_fp12 *);
void r52_fp12_sparse_layout(r52_fp12 *,const r52_fp12 *,const r52_fp6 *);
void r52_fp12_mul_n_sqr_layout(r52_fp12 *,const r52_fp12 *,const r52_fp12 *,unsigned);
int r52_miller_2_layout_lanes(r52_fp12 out[2],const blst_p2_affine *,const blst_p1_affine *,size_t);
/* R48 miller_loop_2x_unmerged: two finite terms, two independent resident
 * lane accumulators, lanes returned WITHOUT the final conjugation. */
int r52_miller_2_unmerged(r52_fp12 out[2],const blst_p2_affine q[2],const blst_p1_affine p[2]);

void r52_fp2_import(r52_fp2 *, const blst_fp2 *);
void r52_fp2_export(blst_fp2 *, const r52_fp2 *);
void r52_fp12_import(r52_fp12 *, const blst_fp12 *);
void r52_fp12_export(blst_fp12 *, const r52_fp12 *);
/* inv(0)=0. Production: BLST constant-time reciprocal on the canonical R384
 * value, as R48 inverse_fp6 -> blst_fp2_inverse. _control: fixed-window
 * Fermat exponentiation on two R52 Fp lanes, for differential tests. */
void r52_fp2_inv(r52_fp2 *, const r52_fp2 *);
void r52_fp2_inv_control(r52_fp2 *, const r52_fp2 *);
void r52_fp6_mul(r52_fp6 *, const r52_fp6 *, const r52_fp6 *);
void r52_fp6_sqr(r52_fp6 *, const r52_fp6 *);
void r52_fp6_inv(r52_fp6 *, const r52_fp6 *);
void r52_fp12_one(r52_fp12 *);
/* Mod-p predicate on normalized [0,2p) R416 components, including lazy zero. */
int r52_fp12_is_one(const r52_fp12 *);
void r52_fp12_mul(r52_fp12 *, const r52_fp12 *, const r52_fp12 *);
void r52_fp12_sqr(r52_fp12 *, const r52_fp12 *);
void r52_fp12_sparse(r52_fp12 *, const r52_fp12 *, const r52_fp6 *);
void r52_fp12_conj(r52_fp12 *, const r52_fp12 *);
void r52_fp12_inv(r52_fp12 *, const r52_fp12 *);
/* n must be 1, 2, or 3; cyclotomic square requires a cyclotomic input. */
void r52_fp12_frob(r52_fp12 *, const r52_fp12 *, unsigned n);
void r52_fp12_cyclo_sqr(r52_fp12 *, const r52_fp12 *);
/* Coefficient-SIMD repeated cyclotomic square, retaining the packed layout.
 * count=0 copies the exact representation; otherwise cyclotomic or zero.
 * Exact aliases supported. The single-Fp2 routine above remains a control. */
void r52_fp12_cyclo_sqr_n(r52_fp12 *,const r52_fp12 *,unsigned count);
/* Matches BLST's 3*(p^12-1)/r final exponent, including zero -> zero. */
void r52_fp12_final_exp(r52_fp12 *, const r52_fp12 *);
/* n=0..3; finite, subgroup-checked affine inputs; output untouched on error.
 * Infinity filtering belongs to the public adapter. */
int r52_miller_narrow(r52_fp12 *, const blst_p2_affine *,
                      const blst_p1_affine *, size_t n);
/* Wide loops share one accumulator per lane across groups. Bounds: 2x <=16,
 * 4x <=16, 8x <=64 terms. _lanes writes 2/4/8 unmerged lane products; lane l
 * covers indices l,l+W,...<n. All outputs remain R416, with no R384 roundtrip.
 * n=0 returns identities; finite subgroup inputs and disjoint outputs are
 * required. Pointer/size errors leave every output untouched. */
int r52_miller_2(r52_fp12 *,const blst_p2_affine *,const blst_p1_affine *,size_t);
int r52_miller_4(r52_fp12 *,const blst_p2_affine *,const blst_p1_affine *,size_t);
int r52_miller_8(r52_fp12 *,const blst_p2_affine *,const blst_p1_affine *,size_t);
int r52_miller_2_lanes(r52_fp12 *,const blst_p2_affine *,const blst_p1_affine *,size_t);
int r52_miller_4_lanes(r52_fp12 *,const blst_p2_affine *,const blst_p1_affine *,size_t);
int r52_miller_8_lanes(r52_fp12 *,const blst_p2_affine *,const blst_p1_affine *,size_t);
/* Generic two-instance tower retained for differential validation. Same
 * pointer, size, input and output contracts as the production two-way loop. */
int r52_miller_2_control(r52_fp12 *,const blst_p2_affine *,const blst_p1_affine *,size_t);
int r52_miller_2_lanes_control(r52_fp12 *,const blst_p2_affine *,const blst_p1_affine *,size_t);
/* Internal arithmetic test boundaries. Both inputs are fully normalized
 * R416 [0,2p); out may exactly alias in. line is disjoint from out/in. */
void r52_fp12_pair2_sqr(r52_fp12 out[2],const r52_fp12 in[2]);
void r52_fp12_pair2_sparse(r52_fp12 out[2],const r52_fp12 in[2],const r52_fp6 line[2]);
/* Matches the original main MAV 1..64-term grouping decisions. The buffered
 * context also uses this scheduler, instead of its former fixed-width calls. */
int r52_miller_scheduled(r52_fp12 *,const blst_p2_affine *,const blst_p1_affine *,size_t);
#endif
