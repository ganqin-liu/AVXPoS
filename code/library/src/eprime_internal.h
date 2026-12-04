#ifndef AVXPOS4_EPRIME_INTERNAL_H
#define AVXPOS4_EPRIME_INTERNAL_H
#include <stdint.h>
/* Canonical R384 Jacobian points on E': y^2=x^3+240i*x+1012(1+i).
 * Complete ADD, exact aliases, 36 words per point. Private namespace avoids
 * the incompatible three/four-argument BLST target-curve ADD interfaces. */
void avxpos4_eprime_add_mont384(uint64_t out[36],const uint64_t a[36],const uint64_t b[36]);
#endif
