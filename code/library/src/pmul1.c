#include "pmul1_internal.h"
#include "point1_internal.h"

/* Indices depend on public bit lengths/offsets, never on scalar values. */
static unsigned window_value(const uint8_t *s,size_t offset,unsigned count)
{
    if (!s) return 0;
    size_t first=offset/8,last=(offset+count-1)/8;unsigned value=s[first];
    if (last!=first) value|=(unsigned)s[last]<<8;
    return value>>(offset%8);
}
static void recode(uint64_t *digit,uint8_t *negative,uint8_t *zero,const uint8_t *scalar,size_t offset,unsigned count,unsigned width)
{
    unsigned mask=(1u<<(count+1))-1;
    unsigned value=offset?window_value(scalar,offset-1,count+1):(scalar?(unsigned)scalar[0]<<1:0);value&=mask;
    unsigned neg=value>>width,d=(value+1)>>1;
    *digit=((d^(0u-neg))+neg)&((1u<<width)-1);*negative=(uint8_t)neg;
    uint64_t z=(*digit-1)>>63;*digit|=z;*zero=(uint8_t)z;
}
static void gather_g1(uint64_t out[32],const uint64_t *table,unsigned rows,const uint64_t digits[1],uint8_t negative,unsigned scan)
{
    __m128i indices=_mm_set1_epi64x(digits[0]);
    if (scan) {
        __mmask8 masks[32];
        for (unsigned r=0;r<rows;++r) masks[r]=_mm_cmpeq_epi64_mask(indices,_mm_set1_epi64x(r+1));
        for (unsigned j=0;j<32;j+=2) {
            __m128i chosen=_mm_setzero_si128();
            for (unsigned r=0;r<rows;++r) {
                __m128i entry=_mm_loadu_si128((const __m128i *)(const void *)(table+32*r+j));
                __asm__("" : "+v"(entry));chosen=_mm_mask_mov_epi64(chosen,masks[r],entry);__asm__("" : "+v"(chosen));
            }
            _mm_storeu_si128((__m128i *)(void *)(out+j),chosen);
        }
    } else {
        memset(out,0,32*sizeof(*out));
        for (unsigned r=0;r<rows;++r) {
            __mmask8 take=_mm_cmpeq_epi64_mask(indices,_mm_set1_epi64x(r+1));
            for (unsigned j=0;j<32;j+=2) {
                __m128i entry=_mm_loadu_si128((const __m128i *)(const void *)(table+32*r+j)),previous=_mm_loadu_si128((const __m128i *)(const void *)(out+j));
                __asm__("" : "+v"(entry), "+v"(previous));
                __m128i chosen=_mm_mask_mov_epi64(previous,take,entry);__asm__("" : "+v"(chosen));_mm_storeu_si128((__m128i *)(void *)(out+j),chosen);
            }
        }
    }
    /* Low half of XY is Y; high X half and all Z words remain unchanged. */
    uint64_t neg[16];p1f_neg(neg,out);
    uint8_t mask=negative&1;
    for (unsigned j=0;j<16;j+=2) {
        __m128i a=_mm_loadu_si128((const __m128i *)(const void *)(out+j)),b=_mm_loadu_si128((const __m128i *)(const void *)(neg+j));
        __asm__("" : "+v"(a), "+v"(b));a=_mm_mask_mov_epi64(a,mask,b);__asm__("" : "+v"(a));
        _mm_storeu_si128((__m128i *)(void *)(out+j),a);
    }
}
static void gather_g2(uint64_t out[64],const uint64_t *table,unsigned rows,const uint64_t digits[1],uint8_t negative,unsigned scan)
{
    __m256i indices=_mm256_set1_epi64x(digits[0]);
    if (scan) {
        __mmask8 masks[32];
        for (unsigned r=0;r<rows;++r) masks[r]=_mm256_cmpeq_epi64_mask(indices,_mm256_set1_epi64x(r+1));
        for (unsigned j=0;j<64;j+=4) {
            __m256i chosen=_mm256_setzero_si256();
            for (unsigned r=0;r<rows;++r) {
                __m256i entry=_mm256_loadu_si256((const __m256i *)(const void *)(table+64*r+j));
                __asm__("" : "+v"(entry));chosen=_mm256_mask_mov_epi64(chosen,masks[r],entry);__asm__("" : "+v"(chosen));
            }
            _mm256_storeu_si256((__m256i *)(void *)(out+j),chosen);
        }
    } else {
        memset(out,0,64*sizeof(*out));
        for (unsigned r=0;r<rows;++r) {
            __mmask8 take=_mm256_cmpeq_epi64_mask(indices,_mm256_set1_epi64x(r+1));
            for (unsigned j=0;j<64;j+=4) {
                __m256i entry=_mm256_loadu_si256((const __m256i *)(const void *)(table+64*r+j)),previous=_mm256_loadu_si256((const __m256i *)(const void *)(out+j));
                __asm__("" : "+v"(entry), "+v"(previous));
                __m256i chosen=_mm256_mask_mov_epi64(previous,take,entry);__asm__("" : "+v"(chosen));_mm256_storeu_si256((__m256i *)(void *)(out+j),chosen);
            }
        }
    }
    /* Low half of XY is Y; high X half and all Z words remain unchanged. */
    uint64_t neg[32];p1v_neg(neg,out);
    uint8_t mask=(negative&1)*3;
    for (unsigned j=0;j<32;j+=4) {
        __m256i a=_mm256_loadu_si256((const __m256i *)(const void *)(out+j)),b=_mm256_loadu_si256((const __m256i *)(const void *)(neg+j));
        __asm__("" : "+v"(a), "+v"(b));a=_mm256_mask_mov_epi64(a,mask,b);__asm__("" : "+v"(a));
        _mm256_storeu_si256((__m256i *)(void *)(out+j),a);
    }
}
static int pmul(uint64_t *out,const uint64_t *in,const uint8_t *scalar,size_t nbits,unsigned width,unsigned scan,unsigned group)
{
    if (!out || !in || nbits>512 || width<3 || width>6 || scan>1) return -1;
    unsigned words=32*group,rows=1u<<(width-1);
    if (!nbits) { memset(out,0,words*sizeof(*out));return 0; }
    avxpos4_fn dbl=avxpos4_point1_select(group,"jacobian","double")->run;
    avxpos4_fn add=avxpos4_point1_select(group,"jacobian","add")->run;
    avxpos4_fn unequal=avxpos4_point1_select(group,"jacobian","add_unequal")->run;
    void (*gather)(uint64_t *,const uint64_t *,unsigned,const uint64_t *,uint8_t,unsigned)=group==1?gather_g1:gather_g2;
    uint64_t table[rows][words],row[words],digits[1];uint8_t negative;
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
    uint64_t pick[3][words],sel[1];uint8_t zero,inf;
    recode(digits,&negative,&zero,scalar,offset,top,width);gather(pick[2],&table[0][0],rows,digits,negative,scan);inf=zero;
    while (offset) {
        for (unsigned j=0;j<width;++j) dbl(pick[2],pick[2],NULL);
        offset-=width;recode(digits,&negative,&zero,scalar,offset,width,width);
        gather(pick[1],&table[0][0],rows,digits,negative,scan);
        /* Arbitrary accumulator joins require complete ADD on full curves. */
        add(pick[0],pick[2],pick[1]);
        for (unsigned l=0;l<1;++l) { unsigned z=(zero>>l)&1u,f=(inf>>l)&1u;sel[l]=1u+f*(1u-z)+2u*z; }
        gather(row,&pick[0][0],3,sel,0,scan);memcpy(pick[2],row,words*sizeof(*row));inf&=zero;
    }
    memset(pick[1],0,words*sizeof(*out));
    for (unsigned l=0;l<1;++l) sel[l]=3u-((inf>>l)&1u);
    gather(out,&pick[0][0],3,sel,0,scan);
    return 0;
}
int avxpos4_r52_g1_pmul1_mode(avxpos4_g1_jac1 *out,const avxpos4_g1_jac1 *in,const uint8_t *scalar,size_t nbits,unsigned width,unsigned scan)
{ return pmul((uint64_t *)out,(const uint64_t *)in,scalar,nbits,width,scan,1); }
int avxpos4_r52_g2_pmul1_mode(avxpos4_g2_jac1 *out,const avxpos4_g2_jac1 *in,const uint8_t *scalar,size_t nbits,unsigned width,unsigned scan)
{ return pmul((uint64_t *)out,(const uint64_t *)in,scalar,nbits,width,scan,2); }
int avxpos4_r52_g1_pmul1(avxpos4_g1_jac1 *out,const avxpos4_g1_jac1 *in,const uint8_t *scalar,size_t nbits)
{ return avxpos4_r52_g1_pmul1_mode(out,in,scalar,nbits,nbits==64?AVXPOS4_PMUL1_G1_WINDOW64:5,nbits==64?AVXPOS4_PMUL1_G1_SCAN:0); }
int avxpos4_r52_g2_pmul1(avxpos4_g2_jac1 *out,const avxpos4_g2_jac1 *in,const uint8_t *scalar,size_t nbits)
{ return avxpos4_r52_g2_pmul1_mode(out,in,scalar,nbits,nbits==64?AVXPOS4_PMUL1_G2_WINDOW64:5,nbits==64?AVXPOS4_PMUL1_G2_SCAN:0); }
