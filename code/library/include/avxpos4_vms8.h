#ifndef AVXPOS4_VMS8_H
#define AVXPOS4_VMS8_H

#include <stddef.h>
#include <stdint.h>
#include "blst.h"

/* New VMS eight-way backend, starting with signature decompression.
 * Same boundary as blst_p2s_uncompress_batch8_v8x on this x86-64 backend:
 *   in: n contiguous 96-byte compressed G2 signatures, 1 <= n <= 8;
 *   out: n canonical Montgomery-384 BLST affine points;
 *   return: 1 iff all n encodings decompress successfully, otherwise 0.
 * Infinity is accepted and represented by all-zero affine coordinates.
 * No subgroup check is performed. Null pointers/invalid n return 0.
 * Output is unchanged on failure; slots >= n are never written.
 * Arithmetic is native eight-way R52 IFMA; input/output conversions are
 * part of this operation. Buffers must be disjoint. No CPU dispatch.
 */
uint64_t avxpos4_p2s_uncompress_batch8_v8x(blst_p2_affine *out,
                                          const uint8_t *in, size_t n);

/* Subgroup checks on 1..8 already-on-curve canonical R384 affine points.
 * Returns 1 iff all requested points are non-infinity subgroup members.
 * No on-curve test is performed, matching the existing VMS stage contract.
 * Null/invalid n returns 0. Reads only n points and never modifies input.
 * Arithmetic is native R52; the R384->R52 conversion is included here.
 */
uint64_t avxpos4_p1_affines_groupcheck_batch8(const blst_p1_affine *in,size_t n);
uint64_t avxpos4_p2_affines_groupcheck_batch8(const blst_p2_affine *in,size_t n);

/* Eight G2 random-oracle hashes, matching hash_to_g2_8x's message/DST/aug
 * boundary. Output: eight canonical R384 BLST Jacobian points. XMD SHA-256
 * is shared with the reference; all field/map/cofactor arithmetic is R52.
 * Arrays/output must be valid for eight lanes, with disjoint output.
 * Null aug or aug_len denotes absent augmentation; null lane pointers
 * denote empty byte strings. An absent DST denotes the empty DST.
 * No CPU dispatch; native eight-lane mapping is in avxpos4_hash8.h. */
void avxpos4_hash_to_g2_8x(blst_p2 out[8],
    const unsigned char *const msg[8],const size_t msg_len[8],
    const unsigned char *dst,size_t dst_len,
    const unsigned char *const aug[8],const size_t aug_len[8]);

/* Eight affine R384 points -> eight R384 Jacobian weighted points, including
 * conversion. On-curve inputs, infinity accepted, no subgroup check.
 * 0<=nbits<=512; little-endian scalars with ceil(nbits/8) readable bytes.
 * Null scalar array/lane means zero when nbits>0. nbits=0 means identity
 * (no weighting). The generated VMS route retains the original nbits=0
 * body, including its X-only infinity sentinel for G1 finite X=0 points.
 * Fixed signed-window R52 arithmetic; output and inputs must be disjoint.
 * Returns 0, or -1 for null point/output or invalid nbits without writing.
 */
int avxpos4_p1_affine_pmul8(blst_p1 out[8],const blst_p1_affine in[8],
    const uint8_t *const scalars[8],size_t nbits);
int avxpos4_p2_affine_pmul8(blst_p2 out[8],const blst_p2_affine in[8],
    const uint8_t *const scalars[8],size_t nbits);

/* Isolated VMS route with the existing fused-call contract. Initialize ctx
 * with blst_pairing_init; PKs are already affine, messages are 32 bytes and
 * little-endian scalars are 8 bytes each. New R52 G2 decompression and G1/G2
 * subgroup checks are used for 5..8-point batches. New G2 hash-to-curve is
 * used for 6..8-point batches, preserving that stage's existing dispatch.
 * New G1 pmul serves 5..8-point batches and G2 pmul 7..8-point batches.
 * All Miller blocks and final exponentiation use R52 with the existing
 * grouping decisions. GT multiplication uses BLST;
 * context GT stays canonical R384 for the original BLST merge/commit ABI.
 * Four-point R52 stages now replace the original actual 4x calls: decode,
 * subgroup and G1 pmul at 3/4; hash at 3/4 and the first four of 5; G2 pmul
 * at 3/4 and the first four of 5/6, with native complete weighted reduction.
 * G2 sum and context updates use complete addition for inverse points.
 * Two-point R52 stages replace all actual 2x calls: all frontend stages
 * at ncase=2, plus the G2 pmul/sum tail at ncase=6. Two-message hash uses
 * four useful SWU images. Singleton stages and encode retain their paths.
 * Link libavxpos4_vms8.a, reference libblst.a.
 */
BLST_ERROR avxpos4_vms8_accumulate(blst_pairing *ctx,
    const blst_p1_affine *public_keys, size_t pk_groupcheck,
    const uint8_t *signatures96, size_t signature_groupcheck,
    const uint8_t *messages32, const uint8_t *scalars64, size_t n);
int avxpos4_vms8_finalverify(const blst_pairing *ctx);
/* Adapter commit for contexts with buffered affine terms. Fused accumulate
 * normally consumes its terms directly. Finalverify does not auto-commit.
 * External GTsig (raw Miller value) overrides the aggregated signature. */
void avxpos4_vms8_commit(blst_pairing *ctx);
int avxpos4_vms8_finalverify_with_gt(const blst_pairing *ctx,const blst_fp12 *gt);
/* AggregateVerify (min-pk) range into ctx: n affine PKs, n 32-byte messages,
 * optional affine signature (NULL: none). Same dispatch and contract as the
 * submitted bridge.c avx_pairing_chk_n_aggr_pk_in_g1_range_ctx (no PK/sig
 * group checks; callers validate keys). Hashes are R52 (8/4/2/1-way), Miller
 * blocks R52. Commit with avxpos4_vms8_commit. Returns 1 on success. */
int avxpos4_vms8_aggregate_range(blst_pairing *ctx,const blst_p1_affine *pk,
    const blst_p2_affine *sig,const uint8_t *msgs32,size_t n);

#endif
