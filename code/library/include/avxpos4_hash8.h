#ifndef AVXPOS4_HASH8_H
#define AVXPOS4_HASH8_H
#include "avxpos4_jacobian8.h"

/* RFC 9380 BLS12381G2 map of two Fp2 inputs per lane, including cofactor
 * clearing. Eight actual instances in normalized R52, R=2^416, [0,2p).
 * Inputs: [component][limb][lane]. Output: Jacobian E2, same field contract.
 * out may overlap either input exactly at a field boundary; u0/u1 are read
 * completely before out is written. No CPU dispatch or pointer checking. */
void avxpos4_r52_g2_map8(avxpos4_g2_jac8 *out,const uint64_t u0[128],const uint64_t u1[128]);
#endif
