#ifndef AVXPOS4_VERIFY_H
#define AVXPOS4_VERIFY_H
#include "blst.h"
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

/* Sum n>0 affine G1 points with R52 complete homogeneous addition. Inputs
 * are on-curve canonical BLST Montgomery-384 points, not necessarily in G1.
 * All-zero affine coordinates are infinity, including a fully cancelling
 * sum. Reads exactly n points; no curve/subgroup check or CPU dispatch.
 * Returns 1 on success, 0 for NULL/empty/overflow-size arguments without
 * writing out. out may alias one complete input point. No heap allocation.
 */
int avxpos4_p1s_add_affine_r52(blst_p1_affine *out,
                              const blst_p1_affine *in,size_t n);

/* Opaque C-owned, unfurled eight-lane homogeneous accumulator. Same trusted
 * input contract as p1s_add_affine_r52. Construction needs n>0; NULL means
 * invalid arguments or allocation failure. No input pointer is retained.
 * Merge accepts exact self-alias (doubling), and does not consume rhs.
 * Finalization is non-destructive; only it folds lanes and normalizes.
 * Independent objects may be used concurrently; mutation needs exclusive
 * ownership. Free accepts NULL. No checked/subgroup or CPU-dispatch layer. */
typedef struct avxpos4_p1_accumulator avxpos4_p1_accumulator;
avxpos4_p1_accumulator *avxpos4_p1_accumulator_new(const blst_p1_affine *,size_t);
int avxpos4_p1_accumulator_merge(avxpos4_p1_accumulator *,const avxpos4_p1_accumulator *);
int avxpos4_p1_accumulator_to_affine(blst_p1_affine *,const avxpos4_p1_accumulator *);
void avxpos4_p1_accumulator_free(avxpos4_p1_accumulator *);

/* Random-oracle (hash-to-G2) Min-PK verification. Trusted affine boundary:
 * canonical R384, on-curve subgroup inputs, as on the existing cached Go
 * path. No decompression or extra membership check. PK infinity returns
 * BLST_PK_IS_INFINITY. Signature infinity is evaluated by the equation.
 * NULL byte pointers are allowed only for zero lengths; other invalid
 * arguments return BLST_BAD_ENCODING. Does not modify any input.
 * Single-message hash uses the selected SWU2/native E-prime singleton frontend;
 * the two pairing terms stay in R52 through one final exponent.
 */
BLST_ERROR avxpos4_single_verify_pk_in_g1(const blst_p1_affine *pk,
    const blst_p2_affine *signature,const uint8_t *msg,size_t msg_len,
    const uint8_t *dst,size_t dst_len,const uint8_t *aug,size_t aug_len);

/* Ordinary FastAggregateVerify: all signers use the same message/DST/aug.
 * Requires prior proof-of-possession verification (or the equivalent
 * trusted key-registration contract); this function does not verify PoP.
 * n=0 fails; individual infinity keys are additive identities at this
 * trusted boundary, but an infinity aggregate is rejected. The Eth2 empty
 * list/infinity-signature exception belongs to the caller's outer API.
 * Input PKs/signature have the same trusted subgroup contract as above.
 */
BLST_ERROR avxpos4_fast_aggregate_verify_pk_in_g1(
    const blst_p1_affine *public_keys,size_t n,const blst_p2_affine *signature,
    const uint8_t *msg,size_t msg_len,const uint8_t *dst,size_t dst_len,
    const uint8_t *aug,size_t aug_len);

/* Checked affine variants additionally reject noncanonical coordinates,
 * off-curve points and non-subgroup points. Every input PK must be finite;
 * subgroup signature infinity remains permitted for the equation. The FAV
 * PoP precondition still applies. Errors distinguish bad encoding, curve,
 * group, PK infinity and a failed equation using the BLST_ERROR values.
 */
BLST_ERROR avxpos4_single_verify_pk_in_g1_checked(const blst_p1_affine *pk,
    const blst_p2_affine *signature,const uint8_t *msg,size_t msg_len,
    const uint8_t *dst,size_t dst_len,const uint8_t *aug,size_t aug_len);
BLST_ERROR avxpos4_fast_aggregate_verify_pk_in_g1_checked(
    const blst_p1_affine *public_keys,size_t n,const blst_p2_affine *signature,
    const uint8_t *msg,size_t msg_len,const uint8_t *dst,size_t dst_len,
    const uint8_t *aug,size_t aug_len);

/* All operations require AVX-512IFMA/F/DQ/VL; use the existing feature check
 * before dispatch. Link libavxpos4_vms8.a, libblst.a.
 */
#ifdef __cplusplus
}
#endif
#endif
