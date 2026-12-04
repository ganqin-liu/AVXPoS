#ifndef AVXPOS4_FIELD1_INTERNAL_H
#define AVXPOS4_FIELD1_INTERNAL_H
#include "avxpos4_point1.h"
#include <immintrin.h>
#include <string.h>
/* One Fp (duplicated XMM lanes) or one Fp2 (real,imaginary XMM lanes).
 * Normalized R52 [0,2p). Exact arithmetic aliases. */
extern void avxpos4_p2_g1vl_comba_mul(uint64_t *,const uint64_t *,const uint64_t *);
extern void avxpos4_p2_g1vl_comba_sqr(uint64_t *,const uint64_t *,const uint64_t *);
extern void avxpos4_p1_g2single_comba_mul(uint64_t *,const uint64_t *,const uint64_t *);
extern void avxpos4_p1_g2single_comba_sqr(uint64_t *,const uint64_t *,const uint64_t *);
extern void avxpos4_p1_g2single_comba_sop(uint64_t *,const uint64_t *,const uint64_t *,const uint64_t *,const uint64_t *);
#define P1_FP_MUL(o,a,b) avxpos4_p2_g1vl_comba_mul((o),(a),(b))
#define P1_FP_SQR(o,a) avxpos4_p2_g1vl_comba_sqr((o),(a),(a))
#define P1_FP2_MUL(o,a,b) avxpos4_p1_g2single_comba_mul((o),(a),(b))
#define P1_FP2_SQR(o,a) avxpos4_p1_g2single_comba_sqr((o),(a),(a))
#define P1_FP2_SOP(o,a,b,c,d) avxpos4_p1_g2single_comba_sop((o),(a),(b),(c),(d))
#include "generated/frontend1_data.h"
#include "generated/frontend1_linear.h"
static inline uint8_t p1c_zero(const uint64_t a[16])
{ unsigned m=p1f_zero(a);return (uint8_t)(m&(m>>1)&1); }
static inline uint8_t p1c_equal(const uint64_t a[16],const uint64_t b[16])
{ unsigned m=p1f_equal(a,b);return (uint8_t)(m&(m>>1)&1); }
static inline void p1c_conjugate(uint64_t out[16],const uint64_t a[16])
{ uint64_t neg[16];p1f_neg(neg,a);p1f_select(out,a,neg,2); }
#endif
