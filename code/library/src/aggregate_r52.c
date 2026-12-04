#include "avxpos4_verify.h"
#include "avxpos4_point8.h"
#include "avxpos4_point4.h"
#include <immintrin.h>
#include <string.h>
#include <stdlib.h>
#include "generated/verify_data.h"

static void pack(avxpos4_g1_8 *out,const blst_p1_affine *in,size_t n)
{
    uint64_t words[8][6]={{0}},finite[8]={0};
    for (size_t lane=0;lane<n;++lane) {
        uint64_t bits=0;
        memcpy(words[lane],in[lane].x.l,sizeof(words[lane]));
        for (unsigned i=0;i<6;++i) bits|=in[lane].x.l[i]|in[lane].y.l[i];
        finite[lane]=0-(uint64_t)(bits!=0);
    }
    (void)avxpos4_from_mont384(out->x,words,52);
    for (size_t lane=0;lane<n;++lane) memcpy(words[lane],in[lane].y.l,sizeof(words[lane]));
    (void)avxpos4_from_mont384(out->y,words,52);
    for (unsigned i=0;i<8;++i) for (unsigned lane=0;lane<8;++lane) {
        out->y[8*i+lane]=(out->y[8*i+lane]&finite[lane])|(verify_one52[i]&~finite[lane]);
        out->z[8*i+lane]=verify_one52[i]&finite[lane];
    }
    /* Inactive/infinity lanes are (0:1:0), never the invalid (0:0:0). */
}

static void fold(avxpos4_g1_8 *sum,unsigned distance)
{
    avxpos4_g1_8 rhs;
    const __m512i idx=_mm512_set_epi64(7^distance,6^distance,5^distance,4^distance,
                                      3^distance,2^distance,1^distance,0^distance);
    for (unsigned i=0;i<8;++i) {
        _mm512_storeu_si512(rhs.x+8*i,_mm512_permutexvar_epi64(idx,_mm512_loadu_si512(sum->x+8*i)));
        _mm512_storeu_si512(rhs.y+8*i,_mm512_permutexvar_epi64(idx,_mm512_loadu_si512(sum->y+8*i)));
        _mm512_storeu_si512(rhs.z+8*i,_mm512_permutexvar_epi64(idx,_mm512_loadu_si512(sum->z+8*i)));
    }
    (void)avxpos4_g1_8_add(sum,sum,&rhs,52);
}

static void affine(blst_p1_affine *out,const avxpos4_g1_8 *sum)
{
    /* Butterfly leaves the total in every lane. Transport only X0/Y0/Z0,
     * as three independent Fp components in one four-lane conversion. */
    uint64_t words[4][6],packed[32],bits=0;
    for (unsigned i=0;i<8;++i) {
        packed[4*i]=sum->x[8*i];packed[4*i+1]=sum->y[8*i];
        packed[4*i+2]=sum->z[8*i];packed[4*i+3]=0;
    }
    avxpos4_fp4_to_mont384(words,packed);
    blst_fp z;
    blst_p1_affine result={0};
    memcpy(z.l,words[2],sizeof(z));
    for (unsigned i=0;i<6;++i) bits|=z.l[i];
    if (bits) {
        memcpy(result.x.l,words[0],sizeof(result.x));
        memcpy(result.y.l,words[1],sizeof(result.y));
        blst_fp_inverse(&z,&z);
        blst_fp_mul(&result.x,&result.x,&z);
        blst_fp_mul(&result.y,&result.y,&z);
    }
    *out=result;
}

int avxpos4_p1s_add_affine_r52(blst_p1_affine *out,const blst_p1_affine *in,size_t n)
{
    if (!out || !in || !n || n>(size_t)PTRDIFF_MAX/sizeof(*in)) return 0;
    if (n==1) { *out=*in;return 1; }
    avxpos4_g1_8 sum,rhs;
    size_t used=n<8?n:8;
    pack(&sum,in,used);
    for (size_t pos=used;pos<n;) {
        size_t count=n-pos<8?n-pos:8;
        pack(&rhs,in+pos,count);
        (void)avxpos4_g1_8_add(&sum,&sum,&rhs,52);
        pos+=count;
    }
    /* Lane j initially holds sum_i P[8*i+j]. Butterfly folds 4,2,1 put
     * the total in every lane. Use complete ADD for all equality/cancellation
     * patterns, then export only lane zero. Padding is not useful work. */
    fold(&sum,4);fold(&sum,2);fold(&sum,1);
    affine(out,&sum);
    return 1;
}

struct avxpos4_p1_accumulator { avxpos4_g1_8 lanes; };
avxpos4_p1_accumulator *avxpos4_p1_accumulator_new(const blst_p1_affine *in,size_t n)
{
    if (!in || !n || n>(size_t)PTRDIFF_MAX/sizeof(*in)) return NULL;
    avxpos4_p1_accumulator *state=malloc(sizeof(*state));
    if (!state) return NULL;
    size_t used=n<8?n:8;
    pack(&state->lanes,in,used);
    for (size_t pos=used;pos<n;) {
        avxpos4_g1_8 rhs;size_t count=n-pos<8?n-pos:8;
        pack(&rhs,in+pos,count);
        (void)avxpos4_g1_8_add(&state->lanes,&state->lanes,&rhs,52);
        pos+=count;
    }
    return state;
}
int avxpos4_p1_accumulator_merge(avxpos4_p1_accumulator *out,const avxpos4_p1_accumulator *rhs)
{
    if (!out || !rhs) return 0;
    (void)avxpos4_g1_8_add(&out->lanes,&out->lanes,&rhs->lanes,52);
    return 1;
}
int avxpos4_p1_accumulator_to_affine(blst_p1_affine *out,const avxpos4_p1_accumulator *state)
{
    if (!out || !state) return 0;
    avxpos4_g1_8 sum=state->lanes;
    fold(&sum,4);fold(&sum,2);fold(&sum,1);
    affine(out,&sum);
    return 1;
}
void avxpos4_p1_accumulator_free(avxpos4_p1_accumulator *state) { free(state); }
