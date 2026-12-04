#ifndef HASH2_ORACLE_H
#define HASH2_ORACLE_H
#include "hash8_oracle.h"
#include "point2_oracle.h"
#include "avxpos4_point4.h"
#include "../src/hash2_internal.h"
/* Scalar/RFC oracles remain shared with the eight-way test; only the test
 * transport is adapted to the native two-point packed representation. */
static inline void h2_pack_field(uint64_t out[32],const blst_fp2 in[2])
{
    uint64_t mont[4][6];memcpy(mont,in,sizeof(mont));
    avxpos4_fp4_from_mont384(out,(const uint64_t (*)[6])mont);
}
static inline void h2_unpack_field(blst_fp2 out[2],const uint64_t in[32])
{
    uint64_t mont[4][6];avxpos4_fp4_to_mont384(mont,in);memcpy(out,mont,sizeof(mont));
}
static inline avxpos4_point2_kernel h2_field_shape(void)
{
    avxpos4_point2_kernel k=*avxpos4_point2_select(2,"jacobian","add");
    k.words=32;k.layout=AVXPOS4_P2_PACKED;return k;
}
static inline int h2_field_range(const uint64_t in[32])
{ avxpos4_point2_kernel k=h2_field_shape();return p2_range(in,&k); }
static inline void h2_representative(uint64_t in[32],unsigned salt)
{ avxpos4_point2_kernel k=h2_field_shape();p2_representative(in,&k,salt); }
static inline int h2_point_range(const uint64_t in[128])
{ return p2_range(in,avxpos4_point2_select(2,"jacobian","add")); }
static inline void h2_jac_pack(uint64_t out[128],const p8_oracle in[2],unsigned group,unsigned radix,unsigned salt)
{
    if (group!=2 || radix!=52) abort();
    p2_pack(out,in,avxpos4_point2_select(2,"jacobian","add"),salt);
}
static inline int h2_jac_unpack(p8_oracle out[2],const uint64_t in[128],unsigned group,unsigned radix)
{
    if (group!=2 || radix!=52) abort();
    return p2_unpack(out,in,avxpos4_point2_select(2,"jacobian","add"));
}
#endif
