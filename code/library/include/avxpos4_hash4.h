#ifndef AVXPOS4_HASH4_H
#define AVXPOS4_HASH4_H
#include "avxpos4_point4.h"
#include "avxpos4_frontend4.h"

/* Four independent RFC 9380 G2 maps, two Fp2 inputs per point, cofactor
 * included. Native R52 [limb][point][real,imag], normalized [0,2p).
 * Input fields may coincide or overlap out exactly at field boundaries;
 * both are fully read before out is written. No CPU/input validation. */
void avxpos4_r52_g2_map4(avxpos4_g2_jac4 *out,const uint64_t u0[64],const uint64_t u1[64]);

/* Exactly four hashes, including scalar reference SHA-256 XMD and R384
 * Jacobian output conversion. Output valid for four points and disjoint
 * from inputs. Null message/augmentation lane pointers mean empty strings;
 * NULL arrays/lengths mean all corresponding strings are empty. NULL DST
 * means empty DST. No encode-to-curve path or CPU dispatch. */
void avxpos4_hash_to_g2_4x(blst_p2 out[4],const unsigned char *const msg[4],const size_t msg_len[4],
    const unsigned char *dst,size_t dst_len,const unsigned char *const aug[4],const size_t aug_len[4]);
#endif
