#include "pmul8_internal.h"
#include "optimization_config.h"
#include <immintrin.h>
#include <string.h>
#include "generated/pmul8_data.h"

typedef __m512i V;
#define ZERO _mm512_setzero_si512()
#define SET(x) _mm512_set1_epi64((long long)(x))
#define LOAD(p) _mm512_loadu_si512((const void *)(p))
#define STORE(p,x) _mm512_storeu_si512((void *)(p),(x))

/* Negation modulo 2p, preserving normalized [0,2p) representatives. */
static void negate(uint64_t out[64],const uint64_t in[64])
{
    V d[8],borrow=ZERO,carry=ZERO,mask=SET(UINT64_C(0xfffffffffffff));
    for (unsigned j=0;j<8;++j) {
        V t=_mm512_sub_epi64(_mm512_sub_epi64(ZERO,LOAD(in+8*j)),borrow);
        borrow=_mm512_srli_epi64(t,63);d[j]=_mm512_and_si512(t,mask);
    }
    V correction=_mm512_sub_epi64(ZERO,borrow);
    for (unsigned j=0;j<8;++j) {
        V t=_mm512_add_epi64(_mm512_add_epi64(d[j],_mm512_and_si512(correction,SET(pmul_2p[j]))),carry);
        carry=_mm512_srli_epi64(t,52);STORE(out+8*j,_mm512_and_si512(t,mask));
    }
}

/* Every address/branch here depends on public offsets and pointer presence.
 * The final read is inside ceil(nbits/8), even at a guard-page boundary. */
static unsigned window_value(const uint8_t *s,size_t offset,unsigned count)
{
    if (!s) return 0;
    size_t first=offset/8,last=(offset+count-1)/8;
    unsigned v=s[first];
    if (last!=first) v|=(unsigned)s[last]<<8;
    return v>>(offset%8);
}
static void recode(uint64_t digits[8],uint8_t *negative,uint8_t *zero,const uint8_t *const scalars[8],
    size_t offset,unsigned count,unsigned width)
{
    uint8_t sign=0,zs=0;unsigned mask=(1u<<(count+1))-1;
    for (unsigned lane=0;lane<8;++lane) {
        const uint8_t *s=scalars?scalars[lane]:NULL;
        unsigned v=offset?window_value(s,offset-1,count+1):(s?(unsigned)s[0]<<1:0);
        v&=mask;
        unsigned neg=v>>width,d=(v+1)>>1;
        digits[lane]=((d^(0u-neg))+neg)&((1u<<width)-1);
        sign|=(uint8_t)((1u<<lane)&(0u-neg));
        uint64_t z=(digits[lane]-1)>>63;digits[lane]|=z;zs|=(uint8_t)(z<<lane);
    }
    *negative=sign;*zero=zs;
}
static void gather(uint64_t *out,const uint64_t *table,unsigned rows,unsigned words,
    const uint64_t digits[8],uint8_t negative,unsigned group)
{
    V indices=LOAD(digits);
#if AVXPOS4_OPT_PMUL_GATHER_G1 || AVXPOS4_OPT_PMUL_GATHER_G2
    /* group is public and fixed by the G1/G2 entry. GCC specializes this
     * choice; no coefficient participates in the schedule selection. */
    if ((group==1 && AVXPOS4_OPT_PMUL_GATHER_G1) ||
        (group==2 && AVXPOS4_OPT_PMUL_GATHER_G2)) {
    /* rows<=32 follows from the validated public window width (3..6).
     * Masks never select a memory address. Each table fragment is read
     * unconditionally, accumulated in a register, then stored once. */
    __mmask8 take[32];
    for (unsigned row=0;row<rows;++row)
        take[row]=_mm512_cmpeq_epi64_mask(indices,SET(row+1));
    for (unsigned j=0;j<words;j+=8) {
        V chosen=ZERO;
        for (unsigned row=0;row<rows;++row) {
            V entry=LOAD(table+row*words+j);
            __asm__("" : "+v"(entry));
            chosen=_mm512_mask_mov_epi64(chosen,take[row],entry);
            __asm__("" : "+v"(chosen));
        }
        STORE(out+j,chosen);
    }
    } else
#endif
    {
    memset(out,0,words*sizeof(*out));
    /* Deliberately load all rows, including when no lane selects a row. */
    for (unsigned row=1;row<=rows;++row) {
        __mmask8 take=_mm512_cmpeq_epi64_mask(indices,SET(row));
        for (unsigned j=0;j<words;j+=8) {
            V entry=LOAD(table+(row-1)*words+j);
            /* Keep the full load even if GCC can fold an ordinary load
             * into a fault-suppressing masked memory operand. */
            __asm__("" : "+v"(entry));
            V previous=LOAD(out+j);__asm__("" : "+v"(previous));
            V chosen=_mm512_mask_mov_epi64(previous,take,entry);
            __asm__("" : "+v"(chosen));STORE(out+j,chosen);
        }
    }
    }
    uint64_t neg_y[128];
    for (unsigned c=0;c<group;++c) negate(neg_y+64*c,out+64*(group+c));
    for (unsigned j=0;j<64*group;j+=8) {
        V positive=LOAD(out+64*group+j),neg=LOAD(neg_y+j);
        __asm__("" : "+v"(positive), "+v"(neg));
        V chosen=_mm512_mask_mov_epi64(positive,negative,neg);
        __asm__("" : "+v"(chosen));STORE(out+64*group+j,chosen);
    }
}
static int pmul(uint64_t *out,const uint64_t *in,const uint8_t *const scalars[8],
    size_t nbits,unsigned width,unsigned group)
{
    if (!out || !in || nbits>512 || width<3 || width>6) return -1;
    unsigned words=192*group,rows=1u<<(width-1);
    if (!nbits) { memset(out,0,words*sizeof(*out));return 0; }
    avxpos4_fn dbl=avxpos4_jacobian8_select(group,52,"double")->run;
    avxpos4_fn add=avxpos4_jacobian8_select(group,52,"add")->run;
    avxpos4_fn unequal=avxpos4_jacobian8_add_select(group,52)->run;
    uint64_t table[rows][words],row[words],digits[8];uint8_t negative;
    memcpy(table[0],in,words*sizeof(*in));dbl(table[1],table[0],NULL);
    for (unsigned i=2,j=1;i<rows;i+=2,++j) {
        /* (j+1)P and jP differ by P. For finite P they cannot be equal;
         * arbitrary infinity and opposite inputs are supported by unequal. */
        unequal(table[i],table[j],table[j-1]);dbl(table[i+1],table[j],NULL);
    }
    unsigned top=(unsigned)(nbits%width);size_t offset=nbits-top;
    /* Zero digits follow the R48 scheme: recode() substitutes row 1 (P) and reports the lane in
     * `zero`; the next accumulator is then picked per lane from {sum, row, accumulator} by a full
     * masked scan, and lanes whose digits were all zero become the identity only at the end. No
     * identity coordinates enter the point arithmetic, whatever the coefficient digits are. */
    uint64_t pick[3][words],sel[8];uint8_t zero,inf;
    recode(digits,&negative,&zero,scalars,offset,top,width);
    gather(pick[2],&table[0][0],rows,words,digits,negative,group);inf=zero;
    while (offset) {
        for (unsigned j=0;j<width;++j) dbl(pick[2],pick[2],NULL);
        offset-=width;
        recode(digits,&negative,&zero,scalars,offset,width,width);
        gather(pick[1],&table[0][0],rows,words,digits,negative,group);
        /* A general point can have small order, so a scalar-dependent join
         * can be a doubling. The complete masked kernel handles every case. */
        add(pick[0],pick[2],pick[1]);
        for (unsigned l=0;l<8;++l) { unsigned z=(zero>>l)&1u,f=(inf>>l)&1u;sel[l]=1u+f*(1u-z)+2u*z; }
        gather(row,&pick[0][0],3,words,sel,0,group);memcpy(pick[2],row,words*sizeof(*row));inf&=zero;
    }
    memset(pick[1],0,words*sizeof(*out));
    for (unsigned l=0;l<8;++l) sel[l]=3u-((inf>>l)&1u);
    gather(out,&pick[0][0],3,words,sel,0,group);
    return 0;
}
int avxpos4_r52_g1_pmul8_window(avxpos4_g1_jac8 *out,const avxpos4_g1_jac8 *in,
    const uint8_t *const scalars[8],size_t nbits,unsigned window)
{ return pmul((uint64_t *)out,(const uint64_t *)in,scalars,nbits,window,1); }
int avxpos4_r52_g2_pmul8_window(avxpos4_g2_jac8 *out,const avxpos4_g2_jac8 *in,
    const uint8_t *const scalars[8],size_t nbits,unsigned window)
{ return pmul((uint64_t *)out,(const uint64_t *)in,scalars,nbits,window,2); }
int avxpos4_r52_g1_pmul8(avxpos4_g1_jac8 *out,const avxpos4_g1_jac8 *in,
    const uint8_t *const scalars[8],size_t nbits)
{ return avxpos4_r52_g1_pmul8_window(out,in,scalars,nbits,nbits==64?4:5); }
int avxpos4_r52_g2_pmul8(avxpos4_g2_jac8 *out,const avxpos4_g2_jac8 *in,
    const uint8_t *const scalars[8],size_t nbits)
{ return avxpos4_r52_g2_pmul8_window(out,in,scalars,nbits,nbits==64?4:5); }
