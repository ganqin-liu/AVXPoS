#ifndef HASH4_ORACLE_H
#define HASH4_ORACLE_H
#include "hash8_oracle.h"
#include "point4_oracle.h"
#include "../src/hash4_internal.h"
/* Scalar/RFC oracles remain shared with the eight-way test; only the test
 * transport is adapted to the native four-point packed representation. */
static inline void h4_pack_field(uint64_t out[64],const blst_fp2 in[4])
{
    uint64_t mont[8][6];memcpy(mont,in,sizeof(mont));
    if (avxpos4_from_mont384(out,(const uint64_t (*)[6])mont,52)) abort();
}
static inline void h4_unpack_field(blst_fp2 out[4],const uint64_t in[64])
{
    uint64_t mont[8][6];if (avxpos4_to_mont384(mont,in,52)) abort();memcpy(out,mont,sizeof(mont));
}
static inline avxpos4_point4_kernel h4_field_shape(void)
{
    avxpos4_point4_kernel k=*avxpos4_point4_select(2,"jacobian","add");
    k.words=64;k.layout=AVXPOS4_P4_PACKED;return k;
}
static inline int h4_field_range(const uint64_t in[64])
{ avxpos4_point4_kernel k=h4_field_shape();return p4_range(in,&k); }
static inline void h4_representative(uint64_t in[64],unsigned salt)
{ avxpos4_point4_kernel k=h4_field_shape();p4_representative(in,&k,salt); }
static inline int h4_point_range(const uint64_t in[192])
{ return p4_range(in,avxpos4_point4_select(2,"jacobian","add")); }
static inline void h4_jac_pack(uint64_t out[192],const p8_oracle in[4],unsigned group,unsigned radix,unsigned salt)
{
    if (group!=2 || radix!=52) abort();
    p4_pack(out,in,avxpos4_point4_select(2,"jacobian","add"),salt);
}
static inline int h4_jac_unpack(p8_oracle out[4],const uint64_t in[192],unsigned group,unsigned radix)
{
    if (group!=2 || radix!=52) abort();
    return p4_unpack(out,in,avxpos4_point4_select(2,"jacobian","add"));
}
#endif
