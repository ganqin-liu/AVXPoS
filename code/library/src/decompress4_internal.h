#ifndef AVXPOS4_DECOMPRESS4_INTERNAL_H
#define AVXPOS4_DECOMPRESS4_INTERNAL_H
#include <stdint.h>
#include "avxpos4_point4.h"
/* Native compressed decode; writes the full packed point and finite mask
 * only on success. Padding lanes are infinity; reads exactly n encodings.
 * Same checked encoding/range and invalid-n contract as the affine API. */
uint64_t avxpos4_r52_g2_uncompress4(avxpos4_g2_jac4 *,uint8_t *,const uint8_t *,size_t);
/* Native four-Fp and four-Fp2 roots; normalized R52 [0,2p), exact aliases.
 * Fp [limb][point], Fp2 [limb][point][real,imag]. Return low-four-bit square
 * mask; zero is square. Failed lanes output zero; results are [0,2p). */
uint8_t avxpos4_r52_fp4_sqrt(uint64_t out[32],const uint64_t in[32]);
uint8_t avxpos4_r52_fp2_4_sqrt(uint64_t out[64],const uint64_t in[64]);
/* Nonzero square: out^2*in=1. Nonsquare: out^2*in*nonresidue=1.
 * Zero maps to zero and passes. Fixed Fp2 nonsquare and its Fp norm/power
 * parameters follow decompression8's primitive. Constants disjoint from out. */
uint8_t avxpos4_r52_fp2_4_recip_sqrt_fallback(uint64_t out[64],const uint64_t in[64],
    const uint64_t nonresidue[64],const uint64_t norm_nonresidue[32],const uint64_t norm_power[32]);
#endif
