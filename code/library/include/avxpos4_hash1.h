#ifndef AVXPOS4_HASH1_H
#define AVXPOS4_HASH1_H
#include "avxpos4_point1.h"
#include "avxpos4_frontend1.h"
/* One RFC 9380 random-oracle hash to G2. Scalar XMD/hash-to-field, two useful
 * SWU2 images, complete native E-prime ADD and R52 isogeny/cofactor.
 * Output canonical R384 Jacobian, disjoint from inputs. NULL string
 * pointers mean empty strings (length ignored). No encode-to-curve API.
 * No CPU dispatch. Scalar SWU and the private R384 E-prime join remain
 * compile-time/internal comparison controls. */
void avxpos4_hash_to_g2_1x(blst_p2 *,const unsigned char *,size_t,
    const unsigned char *,size_t,const unsigned char *,size_t);
#endif
