#ifndef AVXPOS4_PMUL8_H
#define AVXPOS4_PMUL8_H
#include "avxpos4_jacobian8.h"

/* Eight independent [scalar_i]P_i operations, not a sum/MSM.
 * Native R52 Jacobian input/output: normalized [0,2p) components, R=2^416.
 * Supports every on-curve point, including torsion and arbitrary Z=0
 * infinity sentinels. No on-curve/subgroup validation or CPU dispatch.
 * Scalars are little endian, exactly ceil(nbits/8) readable bytes per lane;
 * 0<=nbits<=512 is public. High unused bits are ignored. Null scalar array
 * or lane pointer means zero. nbits=0 returns infinity.
 * Fixed signed-window schedule, full table scans and masked selection;
 * scalar values do not control branches or memory addresses.
 * Uses window4 for the measured 64-bit VMS case; window5 otherwise.
 * Exact out==in is supported, with natural uint64_t alignment; no partial
 * overlaps. Scalar storage must not overlap output. Returns 0, or -1 for
 * null point/output or invalid nbits (output unchanged on that error).
 */
int avxpos4_r52_g1_pmul8(avxpos4_g1_jac8 *out,const avxpos4_g1_jac8 *in,
    const uint8_t *const scalars[8],size_t nbits);
int avxpos4_r52_g2_pmul8(avxpos4_g2_jac8 *out,const avxpos4_g2_jac8 *in,
    const uint8_t *const scalars[8],size_t nbits);
#endif
