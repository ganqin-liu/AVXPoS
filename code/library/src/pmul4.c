#include "pmul4_internal.h"
#include "field4_internal.h"

/* Seven-round four-point 64-bit matrix retains window4 for both groups.
 * G1 selects row scanning; G2 retains it. Other bit lengths use window5.
 * Controls remain available without any coefficient-dependent policy. */
#ifndef AVXPOS4_PMUL4_G1_WINDOW64
#define AVXPOS4_PMUL4_G1_WINDOW64 4
#endif
#ifndef AVXPOS4_PMUL4_G2_WINDOW64
#define AVXPOS4_PMUL4_G2_WINDOW64 4
#endif
#ifndef AVXPOS4_PMUL4_G1_SCAN
#define AVXPOS4_PMUL4_G1_SCAN 0
#endif
#ifndef AVXPOS4_PMUL4_G2_SCAN
#define AVXPOS4_PMUL4_G2_SCAN 0
#endif

/* Indices depend on public bit lengths/offsets, never on scalar values. */
static unsigned window_value(const uint8_t *s,size_t offset,unsigned count)
{
    if (!s) return 0;
    size_t first=offset/8,last=(offset+count-1)/8;unsigned value=s[first];
    if (last!=first) value|=(unsigned)s[last]<<8;
    return value>>(offset%8);
}
static void recode(uint64_t digits[4],uint8_t *negative,uint8_t *zero,const uint8_t *const scalars[4],size_t offset,unsigned count,unsigned width)
{
    unsigned mask=(1u<<(count+1))-1;uint8_t sign=0,zs=0;
    for (unsigned lane=0;lane<4;++lane) {
        const uint8_t *s=scalars?scalars[lane]:NULL;
        unsigned value=offset?window_value(s,offset-1,count+1):(s?(unsigned)s[0]<<1:0);value&=mask;
        unsigned neg=value>>width,d=(value+1)>>1;digits[lane]=((d^(0u-neg))+neg)&((1u<<width)-1);
        sign|=(uint8_t)((1u<<lane)&(0u-neg));
        uint64_t z=(digits[lane]-1)>>63;digits[lane]|=z;zs|=(uint8_t)(z<<lane);
    }
    *negative=sign;*zero=zs;
}
static void gather_g1(uint64_t out[96],const uint64_t *table,unsigned rows,const uint64_t digits[4],uint8_t negative,unsigned scan)
{
    __m256i indices=_mm256_loadu_si256((const __m256i *)(const void *)digits);
    if (scan) {
        __mmask8 masks[32];
        for (unsigned r=0;r<rows;++r) masks[r]=_mm256_cmpeq_epi64_mask(indices,_mm256_set1_epi64x(r+1));
        for (unsigned j=0;j<96;j+=4) {
            __m256i chosen=_mm256_setzero_si256();
            for (unsigned r=0;r<rows;++r) {
                __m256i entry=_mm256_loadu_si256((const __m256i *)(const void *)(table+96*r+j));
                __asm__("" : "+v"(entry));chosen=_mm256_mask_mov_epi64(chosen,masks[r],entry);__asm__("" : "+v"(chosen));
            }
            _mm256_storeu_si256((__m256i *)(void *)(out+j),chosen);
        }
    } else {
        memset(out,0,96*sizeof(*out));
        for (unsigned r=0;r<rows;++r) {
            __mmask8 take=_mm256_cmpeq_epi64_mask(indices,_mm256_set1_epi64x(r+1));
            for (unsigned j=0;j<96;j+=4) {
                __m256i entry=_mm256_loadu_si256((const __m256i *)(const void *)(table+96*r+j));
                __m256i previous=_mm256_loadu_si256((const __m256i *)(const void *)(out+j));
                __asm__("" : "+v"(entry), "+v"(previous));
                __m256i chosen=_mm256_mask_mov_epi64(previous,take,entry);__asm__("" : "+v"(chosen));
                _mm256_storeu_si256((__m256i *)(void *)(out+j),chosen);
            }
        }
    }
    uint64_t neg[32];f4_neg(neg,out+32);
    for (unsigned j=0;j<32;j+=4) {
        __m256i a=_mm256_loadu_si256((const __m256i *)(const void *)(out+32+j));
        __m256i b=_mm256_loadu_si256((const __m256i *)(const void *)(neg+j));
        __asm__("" : "+v"(a), "+v"(b));a=_mm256_mask_mov_epi64(a,negative,b);__asm__("" : "+v"(a));
        _mm256_storeu_si256((__m256i *)(void *)(out+32+j),a);
    }
}
static void gather_g2(uint64_t out[192],const uint64_t *table,unsigned rows,const uint64_t digits[4],uint8_t negative,unsigned scan)
{
    __m256i four=_mm256_loadu_si256((const __m256i *)(const void *)digits);
    __m512i indices=_mm512_permutexvar_epi64(_mm512_setr_epi64(0,0,1,1,2,2,3,3),_mm512_broadcast_i64x4(four));
    if (scan) {
        __mmask8 masks[32];
        for (unsigned r=0;r<rows;++r) masks[r]=_mm512_cmpeq_epi64_mask(indices,_mm512_set1_epi64(r+1));
        for (unsigned j=0;j<192;j+=8) {
            __m512i chosen=_mm512_setzero_si512();
            for (unsigned r=0;r<rows;++r) {
                __m512i entry=_mm512_loadu_si512(table+192*r+j);
                __asm__("" : "+v"(entry));chosen=_mm512_mask_mov_epi64(chosen,masks[r],entry);__asm__("" : "+v"(chosen));
            }
            _mm512_storeu_si512(out+j,chosen);
        }
    } else {
        memset(out,0,192*sizeof(*out));
        for (unsigned r=0;r<rows;++r) {
            __mmask8 take=_mm512_cmpeq_epi64_mask(indices,_mm512_set1_epi64(r+1));
            for (unsigned j=0;j<192;j+=8) {
                __m512i entry=_mm512_loadu_si512(table+192*r+j),previous=_mm512_loadu_si512(out+j);
                __asm__("" : "+v"(entry), "+v"(previous));
                __m512i chosen=_mm512_mask_mov_epi64(previous,take,entry);__asm__("" : "+v"(chosen));_mm512_storeu_si512(out+j,chosen);
            }
        }
    }
    uint64_t neg[64];f8_neg(neg,out+64);uint8_t pair_mask=f2_expand_mask(negative);
    for (unsigned j=0;j<64;j+=8) {
        __m512i a=_mm512_loadu_si512(out+64+j),b=_mm512_loadu_si512(neg+j);
        __asm__("" : "+v"(a), "+v"(b));a=_mm512_mask_mov_epi64(a,pair_mask,b);__asm__("" : "+v"(a));
        _mm512_storeu_si512(out+64+j,a);
    }
}
static int pmul(uint64_t *out,const uint64_t *in,const uint8_t *const scalars[4],size_t nbits,unsigned width,unsigned scan,unsigned group)
{
    if (!out || !in || nbits>512 || width<3 || width>6 || scan>1) return -1;
    unsigned words=96*group,rows=1u<<(width-1);
    if (!nbits) { memset(out,0,words*sizeof(*out));return 0; }
    avxpos4_fn dbl=avxpos4_point4_select(group,"jacobian","double")->run;
    avxpos4_fn add=avxpos4_point4_select(group,"jacobian","add")->run;
    avxpos4_fn unequal=avxpos4_point4_select(group,"jacobian","add_unequal")->run;
    void (*gather)(uint64_t *,const uint64_t *,unsigned,const uint64_t *,uint8_t,unsigned)=group==1?gather_g1:gather_g2;
    uint64_t table[rows][words],row[words],digits[4];uint8_t negative;
    memcpy(table[0],in,words*sizeof(*in));dbl(table[1],table[0],NULL);
    for (unsigned i=2,j=1;i<rows;i+=2,++j) {
        /* Adjacent multiples differ by P; unequal supports infinity/opposite. */
        unequal(table[i],table[j],table[j-1]);dbl(table[i+1],table[j],NULL);
    }
    unsigned top=(unsigned)(nbits%width);size_t offset=nbits-top;
    /* Zero digits follow the R48 scheme: recode() substitutes row 1 (P) and reports the lane in
     * `zero`; the next accumulator is then picked per lane from {sum, row, accumulator} by a full
     * masked scan, and lanes whose digits were all zero become the identity only at the end. No
     * identity coordinates enter the point arithmetic, whatever the coefficient digits are. */
    uint64_t pick[3][words],sel[4];uint8_t zero,inf;
    recode(digits,&negative,&zero,scalars,offset,top,width);gather(pick[2],&table[0][0],rows,digits,negative,scan);inf=zero;
    while (offset) {
        for (unsigned j=0;j<width;++j) dbl(pick[2],pick[2],NULL);
        offset-=width;recode(digits,&negative,&zero,scalars,offset,width,width);
        gather(pick[1],&table[0][0],rows,digits,negative,scan);
        /* Arbitrary accumulator joins require complete ADD on full curves. */
        add(pick[0],pick[2],pick[1]);
        for (unsigned l=0;l<4;++l) { unsigned z=(zero>>l)&1u,f=(inf>>l)&1u;sel[l]=1u+f*(1u-z)+2u*z; }
        gather(row,&pick[0][0],3,sel,0,scan);memcpy(pick[2],row,words*sizeof(*row));inf&=zero;
    }
    memset(pick[1],0,words*sizeof(*out));
    for (unsigned l=0;l<4;++l) sel[l]=3u-((inf>>l)&1u);
    gather(out,&pick[0][0],3,sel,0,scan);
    return 0;
}

/* Fused layout (Zen 5): four G1 points in 128 words. Words 0..63 are [limb][lane] with Y in lanes 0..3 and X in
 * lanes 4..7; words 64..127 hold Z in lanes 0..3 and again in lanes 4..7, so point p occupies lanes p and p+4.
 * Each field operation of the fused point kernels pairs two independent products of the four points and fills all
 * eight lanes of a 512-bit register. Constant-time: whole-table scan with lane masks, masked conditional negation. */
extern void avxpos4_r52_g1_4_fused_comba_fused_sop1(uint64_t *,const uint64_t *,const uint64_t *);
extern void avxpos4_r52_g1_4_fused_comba_fused_unified(uint64_t *,const uint64_t *,const uint64_t *);
extern void avxpos4_r52_g1_4_fused_comba_fused_unequal_zsum(uint64_t *,const uint64_t *,const uint64_t *);
static void gather_g1_fused(uint64_t out[128],const uint64_t *table,unsigned rows,const uint64_t digits[4],uint8_t negative,unsigned scan)
{
    __m256i four=_mm256_loadu_si256((const __m256i *)(const void *)digits);
    __m512i indices=_mm512_permutexvar_epi64(_mm512_setr_epi64(0,1,2,3,0,1,2,3),_mm512_broadcast_i64x4(four));
    if (scan) {
        __mmask8 masks[32];
        for (unsigned r=0;r<rows;++r) masks[r]=_mm512_cmpeq_epi64_mask(indices,_mm512_set1_epi64(r+1));
        for (unsigned j=0;j<128;j+=8) {
            __m512i chosen=_mm512_setzero_si512();
            for (unsigned r=0;r<rows;++r) {
                __m512i entry=_mm512_loadu_si512(table+128*r+j);
                __asm__("" : "+v"(entry));chosen=_mm512_mask_mov_epi64(chosen,masks[r],entry);__asm__("" : "+v"(chosen));
            }
            _mm512_storeu_si512(out+j,chosen);
        }
    } else {
        memset(out,0,128*sizeof(*out));
        for (unsigned r=0;r<rows;++r) {
            __mmask8 take=_mm512_cmpeq_epi64_mask(indices,_mm512_set1_epi64(r+1));
            for (unsigned j=0;j<128;j+=8) {
                __m512i entry=_mm512_loadu_si512(table+128*r+j),previous=_mm512_loadu_si512(out+j);
                __asm__("" : "+v"(entry), "+v"(previous));
                __m512i chosen=_mm512_mask_mov_epi64(previous,take,entry);__asm__("" : "+v"(chosen));_mm512_storeu_si512(out+j,chosen);
            }
        }
    }
    uint64_t neg[64];f8_neg(neg,out);__mmask8 sign=(__mmask8)(negative&0x0f);
    for (unsigned j=0;j<64;j+=8) {
        __m512i a=_mm512_loadu_si512(out+j),b=_mm512_loadu_si512(neg+j);
        __asm__("" : "+v"(a), "+v"(b));a=_mm512_mask_mov_epi64(a,sign,b);__asm__("" : "+v"(a));
        _mm512_storeu_si512(out+j,a);
    }
}
int avxpos4_r52_g1_pmul4_fused_mode(uint64_t out[128],const uint64_t in[128],const uint8_t *const scalars[4],size_t nbits,unsigned width,unsigned scan)
{
    if (!out || !in || nbits>512 || width<3 || width>6 || scan>1) return -1;
    const unsigned words=128,rows=1u<<(width-1);
    if (!nbits) { memset(out,0,words*sizeof(*out));return 0; }
    void (*dbl)(uint64_t *,const uint64_t *,const uint64_t *)=avxpos4_r52_g1_4_fused_comba_fused_sop1;
    void (*add)(uint64_t *,const uint64_t *,const uint64_t *)=avxpos4_r52_g1_4_fused_comba_fused_unified;
    void (*unequal)(uint64_t *,const uint64_t *,const uint64_t *)=avxpos4_r52_g1_4_fused_comba_fused_unequal_zsum;
    uint64_t table[rows][words],row[words],digits[4];uint8_t negative;
    memcpy(table[0],in,words*sizeof(*in));dbl(table[1],table[0],NULL);
    for (unsigned i=2,j=1;i<rows;i+=2,++j) { unequal(table[i],table[j],table[j-1]);dbl(table[i+1],table[j],NULL); }
    unsigned top=(unsigned)(nbits%width);size_t offset=nbits-top;
    /* Zero digits follow the R48 scheme: recode() substitutes row 1 (P) and reports the lane in
     * `zero`; the next accumulator is then picked per lane from {sum, row, accumulator} by a full
     * masked scan, and lanes whose digits were all zero become the identity only at the end. No
     * identity coordinates enter the point arithmetic, whatever the coefficient digits are. */
    uint64_t pick[3][words],sel[4];uint8_t zero,inf;
    recode(digits,&negative,&zero,scalars,offset,top,width);gather_g1_fused(pick[2],&table[0][0],rows,digits,negative,scan);inf=zero;
    while (offset) {
        for (unsigned j=0;j<width;++j) dbl(pick[2],pick[2],NULL);
        offset-=width;recode(digits,&negative,&zero,scalars,offset,width,width);
        gather_g1_fused(pick[1],&table[0][0],rows,digits,negative,scan);
        add(pick[0],pick[2],pick[1]);
        for (unsigned l=0;l<4;++l) { unsigned z=(zero>>l)&1u,f=(inf>>l)&1u;sel[l]=1u+f*(1u-z)+2u*z; }
        gather_g1_fused(row,&pick[0][0],3,sel,0,scan);memcpy(pick[2],row,words*sizeof(*row));inf&=zero;
    }
    memset(pick[1],0,words*sizeof(*out));
    for (unsigned l=0;l<4;++l) sel[l]=3u-((inf>>l)&1u);
    gather_g1_fused(out,&pick[0][0],3,sel,0,scan);
    return 0;
}
int avxpos4_r52_g1_pmul4_fused(uint64_t out[128],const uint64_t in[128],const uint8_t *const scalars[4],size_t nbits)
{ return avxpos4_r52_g1_pmul4_fused_mode(out,in,scalars,nbits,nbits==64?AVXPOS4_PMUL4_G1_WINDOW64:5,AVXPOS4_PMUL4_G1_SCAN); }
int avxpos4_r52_g1_pmul4_mode(avxpos4_g1_jac4 *out,const avxpos4_g1_jac4 *in,const uint8_t *const scalars[4],size_t nbits,unsigned width,unsigned scan)
{ return pmul((uint64_t *)out,(const uint64_t *)in,scalars,nbits,width,scan,1); }
int avxpos4_r52_g2_pmul4_mode(avxpos4_g2_jac4 *out,const avxpos4_g2_jac4 *in,const uint8_t *const scalars[4],size_t nbits,unsigned width,unsigned scan)
{ return pmul((uint64_t *)out,(const uint64_t *)in,scalars,nbits,width,scan,2); }
int avxpos4_r52_g1_pmul4(avxpos4_g1_jac4 *out,const avxpos4_g1_jac4 *in,const uint8_t *const scalars[4],size_t nbits)
{ return avxpos4_r52_g1_pmul4_mode(out,in,scalars,nbits,nbits==64?AVXPOS4_PMUL4_G1_WINDOW64:5,AVXPOS4_PMUL4_G1_SCAN); }
int avxpos4_r52_g2_pmul4(avxpos4_g2_jac4 *out,const avxpos4_g2_jac4 *in,const uint8_t *const scalars[4],size_t nbits)
{ return avxpos4_r52_g2_pmul4_mode(out,in,scalars,nbits,nbits==64?AVXPOS4_PMUL4_G2_WINDOW64:5,AVXPOS4_PMUL4_G2_SCAN); }
