#ifndef AVXPOS4_HASH2_H
#define AVXPOS4_HASH2_H
#include "avxpos4_point2.h"
#include "avxpos4_frontend2.h"

/* Two independent RFC 9380 G2 maps, two Fp2 inputs per point, cofactor
 * included. Input fields: R52 [limb][point][real,imag], normalized [0,2p).
 * Output uses the paired-product Jacobian point2 layout.
 * Input fields may coincide or overlap out exactly at field boundaries;
 * both are fully read before out is written. No CPU/input validation. */
void avxpos4_r52_g2_map2(avxpos4_g2_jac2 *out,const uint64_t u0[32],const uint64_t u1[32]);

/* Exactly two hashes, including scalar reference SHA-256 XMD and R384
 * Jacobian output conversion. Output valid for two points and disjoint
 * from inputs. Null message/augmentation lane pointers mean empty strings;
 * NULL arrays/lengths mean all corresponding strings are empty. NULL DST
 * means empty DST. No encode-to-curve path or CPU dispatch. */
void avxpos4_hash_to_g2_2x(blst_p2 out[2],const unsigned char *const msg[2],const size_t msg_len[2],
    const unsigned char *dst,size_t dst_len,const unsigned char *const aug[2],const size_t aug_len[2]);
#endif
