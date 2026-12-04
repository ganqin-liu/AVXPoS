#ifndef ARTIFACT_POINT8_H
#define ARTIFACT_POINT8_H
#include <stdint.h>
/* Correctly typed wrappers; each is a tail call into the unmodified artifact.
 * Arrays must be 64-byte aligned, canonical R384 values packed in radix48. */
void artifact_g1_add(uint64_t *,const uint64_t *,const uint64_t *);
void artifact_g2_add(uint64_t *,const uint64_t *,const uint64_t *);
void artifact_g1_double(uint64_t *,const uint64_t *,const uint64_t *);
void artifact_g2_double(uint64_t *,const uint64_t *,const uint64_t *);
void artifact_g1_dadd(uint64_t *,const uint64_t *,const uint64_t *);
void artifact_g2_dadd(uint64_t *,const uint64_t *,const uint64_t *);
#endif
