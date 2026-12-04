#ifndef HASH8_ORACLE_H
#define HASH8_ORACLE_H
#include "artifact_point8_oracle.h"
#include "../src/hash8_internal.h"
#include "fp12_avx.h"
#include "batch_avx.h"

static inline void h8_pack_field(uint64_t out[128],const blst_fp2 in[8])
{
    for (unsigned c=0;c<2;++c) {
        uint64_t mont[8][6];
        for (unsigned lane=0;lane<8;++lane) memcpy(mont[lane],in[lane].fp[c].l,sizeof(mont[lane]));
        if (avxpos4_from_mont384(out+64*c,mont,52)) abort();
    }
}
static inline void h8_unpack_field(blst_fp2 out[8],const uint64_t in[128])
{
    for (unsigned c=0;c<2;++c) {
        uint64_t mont[8][6];if (avxpos4_to_mont384(mont,in+64*c,52)) abort();
        for (unsigned lane=0;lane<8;++lane) memcpy(out[lane].fp[c].l,mont[lane],sizeof(mont[lane]));
    }
}
static inline void h8_swu(blst_p2 *out,const blst_fp2 *in)
{
    POINTonE23 p;vec384x u;memcpy(u,in,sizeof(u));map_to_isogenous_E2(&p,u);memcpy(out,&p,sizeof(*out));
}
static inline void h8_iso(blst_p2 *out,const blst_p2 *in)
{
    POINTonE23 p,q;memcpy(&p,in,sizeof(p));isogeny_map_to_E2(&q,&p);memcpy(out,&q,sizeof(*out));
}
static inline void h8_clear(blst_p2 *out,const blst_p2 *in)
{
    POINTonE23 p,q;memcpy(&p,in,sizeof(p));clear_cofactor_g2(&q,&p);memcpy(out,&q,sizeof(*out));
}
static inline void h8_add_a(blst_p2 *out,const blst_p2 *a,const blst_p2 *b)
{
    blst_fp2 coef={0};vec384x raw;p8_small(&coef.fp[1],240);memcpy(raw,&coef,sizeof(raw));
    blst_p2_add_or_double(out,a,b,raw);
}
static inline int h8_isogenous_on_curve(const blst_p2 *p)
{
    if (blst_p2_is_inf(p)) return 1;
    blst_fp2 lhs,rhs,z2,z4,z6,a={0},b,t;p8_small(&a.fp[1],240);p8_small(&b.fp[0],1012);b.fp[1]=b.fp[0];
    blst_fp2_sqr(&lhs,&p->y);blst_fp2_sqr(&rhs,&p->x);blst_fp2_mul(&rhs,&rhs,&p->x);
    blst_fp2_sqr(&z2,&p->z);blst_fp2_sqr(&z4,&z2);blst_fp2_mul(&z6,&z4,&z2);
    blst_fp2_mul(&t,&p->x,&z4);blst_fp2_mul(&t,&t,&a);blst_fp2_add(&rhs,&rhs,&t);
    blst_fp2_mul(&t,&z6,&b);blst_fp2_add(&rhs,&rhs,&t);return !memcmp(&lhs,&rhs,sizeof(lhs));
}
#endif
