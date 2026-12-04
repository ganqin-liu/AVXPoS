#ifndef AVXPOS4_DECOMPRESS2_INTERNAL_H
#define AVXPOS4_DECOMPRESS2_INTERNAL_H
#include <stdint.h>
#include "avxpos4_point2.h"
/* Native compressed decode; writes the full packed point and finite mask
 * only on success. Padding lanes are infinity; reads exactly n encodings.
 * Same checked encoding/range and invalid-n contract as the affine API. */
uint64_t avxpos4_r52_g2_uncompress2(avxpos4_g2_jac2 *,uint8_t *,const uint8_t *,size_t);
/* Native two-Fp and two-Fp2 roots; normalized R52 [0,2p), exact aliases.
 * Fp [limb][point], Fp2 [limb][point][real,imag]. Return low-two-bit square
 * mask; zero is square. Failed lanes output zero; results are [0,2p). */
uint8_t avxpos4_r52_fp2lane_sqrt(uint64_t out[16],const uint64_t in[16]);
uint8_t avxpos4_r52_fp2_2_sqrt(uint64_t out[32],const uint64_t in[32]);
/* Nonzero square: out^2*in=1. Nonsquare: out^2*in*nonresidue=1.
 * Zero maps to zero and passes. Fixed Fp2 nonsquare and its Fp norm/power
 * parameters follow decompression8's primitive. Constants disjoint from out. */
uint8_t avxpos4_r52_fp2_2_recip_sqrt_fallback(uint64_t out[32],const uint64_t in[32],
    const uint64_t nonresidue[32],const uint64_t norm_nonresidue[16],const uint64_t norm_power[16]);
#endif
