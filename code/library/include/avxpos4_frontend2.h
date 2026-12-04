#ifndef AVXPOS4_FRONTEND2_H
#define AVXPOS4_FRONTEND2_H
#include <stddef.h>
#include <stdint.h>
#include "blst.h"

/* Native two-point R52 G2 decompression, 1<=n<=2.
 * Input: n contiguous 96-byte compressed points; output: n canonical R384
 * BLST affine points. Returns 1 iff every encoding is valid; infinity is
 * accepted as affine zero. No subgroup test. Failure leaves out unchanged;
 * only the requested input/output bytes are accessed. Invalid n/NULL -> 0.
 * Disjoint input/output, no CPU dispatch. */
uint64_t avxpos4_p2s_uncompress_batch2_v2x(blst_p2_affine *out,const uint8_t *in,size_t n);

/* On-curve canonical R384 affine input, 1<=n<=2; returns 1 iff every
 * requested point is a non-infinity subgroup member. No on-curve test.
 * Reads exactly n points; input unchanged; invalid n/NULL -> 0. */
uint64_t avxpos4_p1_affines_groupcheck_batch2(const blst_p1_affine *in,size_t n);
uint64_t avxpos4_p2_affines_groupcheck_batch2(const blst_p2_affine *in,size_t n);
#endif
