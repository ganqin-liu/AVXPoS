#include "pairing_r52_internal.h"
#include "pairing_r52_layout_field.h"
#define W 4
#define MAX_GROUPS 4
#define W_ENTRY r52_miller_4
#define W_LANES r52_miller_4_lanes
#define W_INDEX(limb,lane,c) ((limb)*8+(lane)*2+(c))
#define W_ADD(o,a,b) f8_add((o),(a),(b))
#define W_SUB(o,a,b) f8_sub((o),(a),(b))
#define W_NEG(o,a) f8_neg((o),(a))
#define W_MUL(o,a,b) F2_MUL((o),(a),(b))
#define W_SQR(o,a) F2_SQR((o),(a))
#define W_SELECT(o,a,b,m) f2_select((o),(a),(b),(m))
#define W_ONE(o) memcpy((o),f2_one,sizeof(f2_one))
static void w_component_mul(uint64_t *o,const uint64_t *a,const uint64_t *p)
{
    /* Original fp2_mul_fp_4x2x1w_local: split real/imag into four Fp, two
     * native four-Fp products, then join. The four Fp use the non-split YMM
     * fp_4x1 layout ([limb][lane], as four-way scalar multiplication), not
     * the original j/j+4 split fp_4x2. Same base Comba schedule. */
    uint64_t re[32],im[32],rr[32],ii[32];
    const __m512i ri=_mm512_setr_epi64(0,2,4,6,0,2,4,6);
    const __m512i ci=_mm512_setr_epi64(1,3,5,7,1,3,5,7);
    for(unsigned j=0;j<8;++j) {
        __m512i x=_mm512_loadu_si512(a+8*j);
        _mm256_storeu_si256((__m256i *)(void *)(re+4*j),_mm512_castsi512_si256(_mm512_permutexvar_epi64(ri,x)));
        _mm256_storeu_si256((__m256i *)(void *)(im+4*j),_mm512_castsi512_si256(_mm512_permutexvar_epi64(ci,x)));
    }
    avxpos4_r52_fp_4x1_mul_base_comba_separate(rr,re,p);
    avxpos4_r52_fp_4x1_mul_base_comba_separate(ii,im,p);
    const __m512i join=_mm512_setr_epi64(0,8,1,9,2,10,3,11);
    for(unsigned j=0;j<8;++j) {
        __m512i r=_mm512_zextsi256_si512(_mm256_loadu_si256((const __m256i *)(const void *)(rr+4*j)));
        __m512i s=_mm512_zextsi256_si512(_mm256_loadu_si256((const __m256i *)(const void *)(ii+4*j)));
        _mm512_storeu_si512(o+8*j,_mm512_permutex2var_epi64(r,join,s));
    }
}
#define W_COMPONENT_MUL(o,a,b) w_component_mul((o),(a),(b))
static void w_import_words(uint64_t *o,const blst_fp2 in[W]);
#include "pairing_r52_wide_impl.h"
static void w_import_words(uint64_t *o,const blst_fp2 in[W])
{
    uint64_t words[W][2][6];
    for (unsigned lane=0;lane<W;++lane) for (unsigned c=0;c<2;++c)
        memcpy(words[lane][c],in[lane].fp[c].l,sizeof(words[lane][c]));
    f2_from_mont384(o,(const uint64_t (*)[2][6])words);
}
