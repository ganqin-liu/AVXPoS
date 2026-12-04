#ifndef AVXPOS4_PAIRING_R52_LAYOUT_FIELD_H
#define AVXPOS4_PAIRING_R52_LAYOUT_FIELD_H
#include "pairing_r52_internal.h"
#include "field4_internal.h"
#include "pairing_r52_linear.h"

/* R48 coefficient layouts, with eight R52 digits in place of eight R48 digits.
 * D: [C0.re,C0.im,C1.re,C1.im,C2.re,C2.im,C3.re,C3.im] per digit (ZMM).
 * Y: [C0.re,C0.im,C1.re,C1.im] per digit (YMM fp2_2x2x1, as two-way scalar
 *    multiplication). It replaces the original split S layout
 *    [C0.re[j],C0.re[j+4],C0.im[j],C0.im[j+4],C1...]; slot k stays slot k.
 * E: eight Fp2, separate real/imaginary planes, each [digit][coefficient].
 * Products are REDUCED R416 here. Historical x2/dl/vl names in the imported
 * graph do not imply double-length storage. All linear operations normalize
 * mod 2p; no R48 carry offset, lazy bound, or 16-to-12 digit projection is used.
 * Reduction commutes with the graph's remaining linear combinations mod p.
 */
typedef __m512i fp2_4x2x1w[8];
typedef __m256i fp2_2x2x1w[8];
typedef __m512i fp2_8x1x1w[2][8];
typedef fp2_4x2x1w fp2x2_4x2x1w;
typedef fp2_2x2x1w fp2x2_2x2x1w;
typedef fp2_8x1x1w fp2x2_8x1x1w;
typedef fp2_4x2x1w fp4_2x2x2x1w;
typedef fp2_2x2x1w fp4_1x2x2x1w;
typedef fp2_4x2x1w fp4x2_2x2x2x1w;
typedef fp2_2x2x1w fp4x2_1x2x2x1w;
typedef struct { fp2_4x2x1w x,y,z; } point2_2x_packed_local;
typedef struct { fp2_4x2x1w l0,l1,l2; } linefp6_2x_packed_local;
#define NWORDS 8
/* In the old packing-only bridge SWORDS meant six 64-bit words. Here the
 * bridge transports eight already-scaled digits; both conversions are copy. */
#define SWORDS 8
#define VSET _mm512_set_epi64
#define VPERMV _mm512_permutexvar_epi64
#define vec_copy memmove

/* Same arithmetic schedules as the replaced split kernels; only the layout differs. */
extern void avxpos4_r52_fp2_2x2x1_mul_longa_fused_comba_separate(uint64_t *,const uint64_t *,const uint64_t *);
extern void avxpos4_r52_fp2_2x2x1_sqr_two_product_accumulator_double_os_separate(uint64_t *,const uint64_t *,const uint64_t *);
extern void avxpos4_r52_fp2_8x1x1_mul_outer_karatsuba_comba_separate(uint64_t *,const uint64_t *,const uint64_t *);
extern void avxpos4_r52_fp_8x1_mul_base_comba_separate(uint64_t *,const uint64_t *,const uint64_t *);
extern void avxpos4_r52_fp_4x1_mul_base_comba_separate(uint64_t *,const uint64_t *,const uint64_t *);
extern void avxpos4_r52_fp_4x1_mul_base_os_separate(uint64_t *,const uint64_t *,const uint64_t *);
extern void avxpos4_r52_fp2_2x4x1_mul_post_reduction_four_product_os_separate(uint64_t *,const uint64_t *,const uint64_t *);
typedef uint64_t r52_layout_word __attribute__((__may_alias__));
#define U(a) ((r52_layout_word *)(void *)(a))
#define C(a) ((const r52_layout_word *)(const void *)(a))

/* Mixed add/sub lanes: R48's single-pass assa/asx4 structure (see
 * pairing_r52_linear.h); bitwise equal to full add + full sub + select. */
static inline void d_linear(__m512i *o,const __m512i *a,const __m512i *b,unsigned add)
{ r52_mixed8(U(o),C(a),C(b),(uint8_t)add); }
static inline void add_fp2_4x2x1w(__m512i *o,const __m512i *a,const __m512i *b)
{ f8_add(U(o),C(a),C(b)); }
static inline void sub_fp2_4x2x1w(__m512i *o,const __m512i *a,const __m512i *b)
{ f8_sub(U(o),C(a),C(b)); }
static inline void aass_fp2_4x2x1w(__m512i *o,const __m512i *a,const __m512i *b)
{ d_linear(o,a,b,0xf0); }
static inline void sass_fp2_4x2x1w(__m512i *o,const __m512i *a,const __m512i *b)
{ d_linear(o,a,b,0x30); }
static inline void ssaa_fp2_4x2x1w(__m512i *o,const __m512i *a,const __m512i *b)
{ d_linear(o,a,b,0x0f); }
static inline void assa_fp2_4x2x1w(__m512i *o,const __m512i *a,const __m512i *b)
{ d_linear(o,a,b,0xc3); }
static inline void sax2_fp2x2_4x2x1w(__m512i *o,const __m512i *a,const __m512i *b)
{ d_linear(o,a,b,0x33); }
static inline void asax6_fp_8x1w(__m512i *o,const __m512i *a,const __m512i *b)
{ d_linear(o,a,b,0xbf); }
static inline void assx6_fp_8x1w(__m512i *o,const __m512i *a,const __m512i *b)
{ d_linear(o,a,b,0x80); }

/* Y linear operations: four independent normalized Fp lanes, like D. */
static inline void y_linear(__m256i *o,const __m256i *a,const __m256i *b,unsigned add)
{ r52_mixed4(U(o),C(a),C(b),(uint8_t)add); }
static inline void add_fp2_2x2x1w(__m256i *o,const __m256i *a,const __m256i *b)
{ f4_add(U(o),C(a),C(b)); }
static inline void sub_fp2_2x2x1w(__m256i *o,const __m256i *a,const __m256i *b)
{ f4_sub(U(o),C(a),C(b)); }
static inline void as_fp2_2x2x1w(__m256i *o,const __m256i *a,const __m256i *b)
{ y_linear(o,a,b,0xc); }
static inline void sa_fp2_2x2x1w(__m256i *o,const __m256i *a,const __m256i *b)
{ y_linear(o,a,b,0x3); }
static inline void mul_fp2_4x2x1w(__m512i *o,const __m512i *a,const __m512i *b)
{ F2_MUL(U(o),C(a),C(b)); }
static inline void sqr_fp2_4x2x1w(__m512i *o,const __m512i *a)
{ F2_SQR(U(o),C(a)); }
static inline void mul_fp2_2x2x1w(__m256i *o,const __m256i *a,const __m256i *b)
{ avxpos4_r52_fp2_2x2x1_mul_longa_fused_comba_separate(U(o),C(a),C(b)); }
static inline void sqr_fp2_2x2x1w(__m256i *o,const __m256i *a)
{ avxpos4_r52_fp2_2x2x1_sqr_two_product_accumulator_double_os_separate(U(o),C(a),C(a)); }
static inline void mul_fpx2_8x1w(__m512i *o,const __m512i *a,const __m512i *b)
{ avxpos4_r52_fp_8x1_mul_base_comba_separate(U(o),C(a),C(b)); }
static inline void mul_fpx2_4x1w(__m256i *o,const __m256i *a,const __m256i *b)
{ avxpos4_r52_fp_4x1_mul_base_comba_separate(U(o),C(a),C(b)); }
static inline void mul_by_u_plus_1_fp2_4x2x1w(__m512i *o,const __m512i *a)
{
    fp2_4x2x1w swapped;
    for (unsigned i=0;i<8;++i) swapped[i]=_mm512_permutex_epi64(a[i],0xb1);
    d_linear(o,a,swapped,0xaa);
}
static inline void mul_by_u_plus_1_fp2x2_2x2x1w(__m256i *o,const __m256i *a)
{
    fp2_2x2x1w swapped;
    for (unsigned i=0;i<8;++i) swapped[i]=_mm256_permute4x64_epi64(a[i],0xb1);
    y_linear(o,a,swapped,0xa);
}

/* Same original consumed coefficients: upper Fp2 of each four-qword group.
 * The existing four-real-product field kernels expose sparse field operands;
 * these shuffles only adapt their real/imag slots, not the Fp4 pairing. */
static inline void mul_fp2x2_2x4x1w(__m512i *o,const __m512i *a,const __m512i *b)
{
    fp2_4x2x1w aa,bb,t;
    for (unsigned i=0;i<8;++i) {
        aa[i]=_mm512_permutex_epi64(a[i],0xfe);
        bb[i]=_mm512_permutex_epi64(b[i],0xfe);
    }
    avxpos4_r52_fp2_2x4x1_mul_post_reduction_four_product_os_separate(U(t),C(aa),C(bb));
    for (unsigned i=0;i<8;++i) o[i]=_mm512_maskz_mov_epi64(0xcc,_mm512_permutex_epi64(t[i],0x80));
}
/* Non-split form of the original one-Fp2 four-product (1x4x2): the upper
 * slot of a and b gives four Fp products [re*re,im*im,re*im,im*re] in one
 * fp_4x1 call, then x-y / x+y post-reduction recombination into the upper
 * slot. The lower input slot is ignored; the lower output slot is zero. */
static inline void mul_fp2x2_1x4x1w(__m256i *o,const __m256i *a,const __m256i *b)
{
    fp2_2x2x1w aa,bb,t,x,y;
    const __m256i ia=_mm256_setr_epi64x(2,3,2,3),ib=_mm256_setr_epi64x(2,3,3,2);
    const __m256i ix=_mm256_setr_epi64x(0,0,0,2),iy=_mm256_setr_epi64x(1,1,1,3);
    for (unsigned i=0;i<8;++i) {
        aa[i]=_mm256_permutexvar_epi64(ia,a[i]);bb[i]=_mm256_permutexvar_epi64(ib,b[i]);
    }
    avxpos4_r52_fp_4x1_mul_base_os_separate(U(t),C(aa),C(bb));
    for (unsigned i=0;i<8;++i) {
        x[i]=_mm256_permutexvar_epi64(ix,t[i]);y[i]=_mm256_permutexvar_epi64(iy,t[i]);
    }
    y_linear(o,x,y,0x8);
    for (unsigned i=0;i<8;++i) o[i]=_mm256_maskz_mov_epi64(0xc,o[i]);
}

static inline void add_fp2_8x1x1w(fp2_8x1x1w o,const fp2_8x1x1w a,const fp2_8x1x1w b)
{ f8_add(U(o[0]),C(a[0]),C(b[0]));f8_add(U(o[1]),C(a[1]),C(b[1])); }
static inline void sub_fp2x2_8x1x1w(fp2_8x1x1w o,const fp2_8x1x1w a,const fp2_8x1x1w b)
{ f8_sub(U(o[0]),C(a[0]),C(b[0]));f8_sub(U(o[1]),C(a[1]),C(b[1])); }
static inline void sax4_fp2x2_8x1x1w(fp2_8x1x1w o,const fp2_8x1x1w a,const fp2_8x1x1w b)
{ d_linear(o[0],a[0],b[0],0x55);d_linear(o[1],a[1],b[1],0x55); }
static inline void mul_fp2x2_8x1x1w(fp2_8x1x1w o,const fp2_8x1x1w a,const fp2_8x1x1w b)
{ avxpos4_r52_fp2_8x1x1_mul_outer_karatsuba_comba_separate(U(o),C(a),C(b)); }
static inline void mul_by_u_plus_1_fp2x2_8x1x1w(fp2_8x1x1w o,const fp2_8x1x1w a)
{
    fp2_8x1x1w t;f8_sub(U(t[0]),C(a[0]),C(a[1]));f8_add(U(t[1]),C(a[0]),C(a[1]));
    memmove(o,t,sizeof(t));
}

#define D_BLEND(name,mask,n) static inline void name(__m512i *o,const __m512i *a,const __m512i *b) \
{ for(unsigned i=0;i<(n);++i) o[i]=_mm512_mask_blend_epi64(mask,a[i],b[i]); }
D_BLEND(blend_0x03,0x03,8)
D_BLEND(blend_0x0F,0x0f,8)
D_BLEND(blend_0x30,0x30,8)
D_BLEND(blend_0x33,0x33,8)
D_BLEND(blend_0xC0,0xc0,8)
D_BLEND(blend_0xC3,0xc3,8)
static inline void blend_0x55_fp2_8x1x1w(fp2_8x1x1w o,const fp2_8x1x1w a,const fp2_8x1x1w b)
{ for(unsigned c=0;c<2;++c) for(unsigned i=0;i<8;++i) o[c][i]=_mm512_mask_blend_epi64(0x55,a[c][i],b[c][i]); }
#define D_PERM(name,imm,mask) static inline void name(__m512i *o,const __m512i *a) \
{ for(unsigned i=0;i<8;++i) o[i]=_mm512_maskz_mov_epi64(mask,_mm512_permutex_epi64(a[i],imm)); }
D_PERM(perm_1010,0x44,0xff)
D_PERM(perm_1032,0x4e,0xff)
D_PERM(perm_3232_dl,0xee,0xff)
D_PERM(perm_1100_dl,0x50,0xff)
D_PERM(perm_10zz,0x44,0xcc)
D_PERM(perm_zz32_dl,0xee,0x33)
static inline void perm_var(__m512i *o,const __m512i *a,const __m512i idx)
{ for(unsigned i=0;i<8;++i) o[i]=_mm512_permutexvar_epi64(idx,a[i]); }
static inline void blend_0x03_y(__m256i *o,const __m256i *a,const __m256i *b)
{ for(unsigned i=0;i<8;++i) o[i]=_mm256_mask_blend_epi64(0x03,a[i],b[i]); }
static inline void perm_var_y(__m256i *o,const __m256i *a,const __m256i idx)
{ for(unsigned i=0;i<8;++i) o[i]=_mm256_permutexvar_epi64(idx,a[i]); }
#define E_PERM(name,imm) static inline void name(fp2_8x1x1w o,const fp2_8x1x1w a) \
{ for(unsigned c=0;c<2;++c) for(unsigned i=0;i<8;++i) o[c][i]=_mm512_permutex_epi64(a[c][i],imm); }
E_PERM(shuf_00_fp2x2_8x1x1w,0xa0)
E_PERM(shuf_01_fp2_8x1x1w,0xb1)
E_PERM(shuf_11_fp2x2_8x1x1w,0xf5)
/* The graph duplicates each component, [re0,re0,im0,im0,re1,re1,im1,im1],
 * before this conversion; take one copy of each. Not the R48 projection. */
static inline void conv_dtoy(__m256i *o,const __m512i *a)
{
    const __m512i idx=_mm512_setr_epi64(0,2,4,6,0,2,4,6);
    for(unsigned i=0;i<8;++i) o[i]=_mm512_castsi512_si256(_mm512_permutexvar_epi64(idx,a[i]));
}
static inline void redc_fpx2_8x1w(__m512i *o,const __m512i *a)
{ memmove(o,a,8*sizeof(*o)); }
static inline void redc_fp2x2_2x2x1w(__m256i *o,const __m256i *a)
{ memmove(o,a,8*sizeof(*o)); }
static inline void carryp_fp_8x1w_local(__m512i *a) { (void)a; }

/* Y versions of the three original adapters that addressed split S lanes
 * (src/fp12_2x_avx.c:1107, :1149, :1227; pinned in the reference JSON).
 * Resident accumulator: D r0=[a02|a01|a10|a11], Y r1=[a00|a12]. Every D
 * output lane, including lanes the consumers ignore, receives the same value
 * as the original; tests compare them bitwise with the pinned originals. */
static inline __m512i y_widen(__m256i a) { return _mm512_zextsi256_si512(a); }
static inline void sparse_acc_to_sqr_inputs_local(fp2_4x2x1w a0, fp2_4x2x1w a1,
                                                  const fp2_4x2x1w r0, const fp2_2x2x1w r1)
{
    /* a0=[a00|a01|a02|(a12.re,a12.re)], a1=[a10|a11|a12|(a12.im,a12.im)]. */
    const __m512i m2 = VSET(3, 2, 1, 0, 7, 6, 5, 4);
    const __m512i m5 = VSET(0, 0, 1, 0, 3, 2, 0, 0);
    const __m512i y6 = _mm512_setr_epi64(0, 1, 0, 0, 0, 0, 2, 2);
    const __m512i y8 = _mm512_setr_epi64(0, 0, 0, 0, 2, 3, 3, 3);
    fp2_4x2x1w t0, t1;
    perm_var(a0, r0, m5);
    perm_var(a1, r0, m2);
    for (unsigned i = 0; i < NWORDS; i++)
    {
        t0[i] = _mm512_permutexvar_epi64(y6, y_widen(r1[i]));
        t1[i] = _mm512_permutexvar_epi64(y8, y_widen(r1[i]));
    }
    blend_0xC3(a0, a0, t0);
    blend_0x0F(a1, t1, a1);
}
static inline void sparse_acc_to_mul_inputs_local(fp2_4x2x1w a01, fp2_4x2x1w a2,
                                                  const fp2_4x2x1w r0, const fp2_2x2x1w r1)
{
    /* a01=[a00|a01|a10|a11], a2=[a02|a02|a12|a12]. */
    const __m512i idx_a2_lo = VSET(0, 0, 0, 0, 1, 0, 1, 0);
    const __m512i y_a01 = _mm512_setr_epi64(0, 1, 0, 0, 0, 0, 0, 0);
    const __m512i y_a2 = _mm512_setr_epi64(0, 0, 0, 0, 2, 3, 2, 3);
    for (unsigned i = 0; i < NWORDS; i++)
    {
        __m512i y = y_widen(r1[i]);
        a01[i] = _mm512_mask_blend_epi64(0xFC, _mm512_permutexvar_epi64(y_a01, y), r0[i]);
        a2[i] = _mm512_mask_blend_epi64(0xF0, VPERMV(idx_a2_lo, r0[i]), _mm512_permutexvar_epi64(y_a2, y));
    }
}
static inline void line_sparse_to_sparse_acc_2x_local(fp2_4x2x1w r0[2], fp2_2x2x1w r1[2],
                                                      const linefp6_2x_packed_local *line)
{
    /* Pairing i is D slot i of the line: r0=[0|l1|0|l2], r1=[l0|0]. */
    for (unsigned i = 0; i < 2; i++)
    {
        const unsigned c0 = 2 * i, c1 = c0 + 1;
        for (unsigned j = 0; j < NWORDS; j++)
        {
            r52_layout_word *dst = (r52_layout_word *)&r0[i][j];
            const r52_layout_word *s1 = (const r52_layout_word *)&line->l1[j];
            const r52_layout_word *s2 = (const r52_layout_word *)&line->l2[j];
            dst[0] = 0; dst[1] = 0; dst[2] = s1[c0]; dst[3] = s1[c1];
            dst[4] = 0; dst[5] = 0; dst[6] = s2[c0]; dst[7] = s2[c1];
        }
        for (unsigned j = 0; j < NWORDS; j++)
        {
            r52_layout_word *dst = (r52_layout_word *)&r1[i][j];
            const r52_layout_word *lo = (const r52_layout_word *)&line->l0[j];
            dst[0] = lo[c0]; dst[1] = lo[c1]; dst[2] = 0; dst[3] = 0;
        }
    }
}
#define conv_48to64_fp_8x1w redc_fpx2_8x1w
#define conv_64to48_fp_8x1w redc_fpx2_8x1w

#define add_fp2x2_4x2x1w add_fp2_4x2x1w
#define sub_fp2x2_4x2x1w sub_fp2_4x2x1w
#define add_fp2x2_2x2x1w add_fp2_2x2x1w
#define sub_fp2x2_2x2x1w sub_fp2_2x2x1w
#define add_fp2x2_8x1x1w add_fp2_8x1x1w
#define mul_fp2x2_4x2x1w mul_fp2_4x2x1w
#define sqr_fp2x2_4x2x1w sqr_fp2_4x2x1w
#define mul_fp2x2_2x2x1w mul_fp2_2x2x1w
#define sqr_fp2x2_2x2x1w sqr_fp2_2x2x1w
#define mul_by_u_plus_1_fp2x2_4x2x1w mul_by_u_plus_1_fp2_4x2x1w
#define asax6_fp_8x1w_local asax6_fp_8x1w
#define assx6_fp_8x1w_local assx6_fp_8x1w
#define blend_0x03_dl blend_0x03
#define blend_0x0F_dl blend_0x0F
#define blend_0x33_dl blend_0x33
#define blend_0x55_fp2x2_8x1x1w blend_0x55_fp2_8x1x1w
#define perm_1010_dl perm_1010
#define perm_1032_dl perm_1032
#define perm_var_dl perm_var
#define shuf_01_fp2x2_8x1x1w shuf_01_fp2_8x1x1w
#define redc_fp2x2_4x2x1w redc_fpx2_8x1w
#define redc_fpx2_4x1w redc_fp2x2_2x2x1w
#undef D_BLEND
#undef D_PERM
#undef E_PERM
#endif
