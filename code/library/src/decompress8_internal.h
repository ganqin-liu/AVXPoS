#ifndef AVXPOS4_DECOMPRESS8_INTERNAL_H
#define AVXPOS4_DECOMPRESS8_INTERNAL_H
#include <stdint.h>
#include "avxpos4_jacobian8.h"
/* Native compressed decode; writes the full packed point and finite mask
 * only on success. Padding lanes are infinity; reads exactly n encodings.
 * Same checked encoding/range and invalid-n contract as the affine API. */
uint64_t avxpos4_r52_g2_uncompress8(avxpos4_g2_jac8 *,uint8_t *,const uint8_t *,size_t);

/* Shared internal field helpers for decompression, SWU and tests.
 * Eight actual instances; Fp [limb][lane], Fp2 [component][limb][lane].
 * Normalized radix-52 digits, Montgomery R=2^416, components in [0,2p).
 * Exact out==in is supported. Result components are in [0,2p).
 * A bit is set iff that input is a square. Failed lanes are all zero.
 */
uint8_t avxpos4_r52_fp8_sqrt(uint64_t out[64], const uint64_t in[64]);
uint8_t avxpos4_r52_fp2_8_sqrt(uint64_t out[128], const uint64_t in[128]);
/* Shared SWU primitive. Returns the square mask for in (zero is square).
 * In nonzero square lanes out^2*in=1; otherwise out^2*in*nonresidue=1.
 * Zero lanes produce zero. nonresidue must be a fixed Fp2 nonsquare;
 * norm_nonresidue=Norm(nonresidue), norm_power=Norm(nonresidue)^((p-3)/4).
 * All parameters use the same normalized [0,2p) R52 representation.
 * Exact out==in is supported; constants must not overlap output. */
uint8_t avxpos4_r52_fp2_8_recip_sqrt_fallback(uint64_t out[128],const uint64_t in[128],
    const uint64_t nonresidue[128],const uint64_t norm_nonresidue[64],const uint64_t norm_power[64]);
#endif
