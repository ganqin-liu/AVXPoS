#include "pairing_r52_internal.h"
#include "field4_internal.h"
#define W 8
#define MAX_GROUPS 8
#define W_ENTRY r52_miller_8
#define W_LANES r52_miller_8_lanes
#define W_INDEX(limb,lane,c) ((c)*64+(limb)*8+(lane))
extern void avxpos4_r52_fp_8x1_mul_base_lk_carry_separate(uint64_t *,const uint64_t *,const uint64_t *);
extern void avxpos4_r52_fp2_8x1x1_mul_outer_karatsuba_comba_separate(uint64_t *,const uint64_t *,const uint64_t *);
extern void avxpos4_r52_fp2_8x1x1_sqr_two_product_accumulator_double_comba_separate(uint64_t *,const uint64_t *,const uint64_t *);
#define W_MUL(o,a,b) avxpos4_r52_fp2_8x1x1_mul_outer_karatsuba_comba_separate((o),(a),(b))
#define W_SQR(o,a) avxpos4_r52_fp2_8x1x1_sqr_two_product_accumulator_double_comba_separate((o),(a),(a))
static void w_add_words(uint64_t *o,const uint64_t *a,const uint64_t *b)
{ f8_add(o,a,b);f8_add(o+64,a+64,b+64); }
static void w_sub_words(uint64_t *o,const uint64_t *a,const uint64_t *b)
{ f8_sub(o,a,b);f8_sub(o+64,a+64,b+64); }
static void w_neg_words(uint64_t *o,const uint64_t *a)
{ f8_neg(o,a);f8_neg(o+64,a+64); }
static void w_select_words(uint64_t *o,const uint64_t *a,const uint64_t *b,uint8_t m)
{ f8_select(o,a,b,m);f8_select(o+64,a+64,b+64,m); }
static void w_component_mul(uint64_t *o,const uint64_t *a,const uint64_t *b)
{
    avxpos4_r52_fp_8x1_mul_base_lk_carry_separate(o,a,b);
    avxpos4_r52_fp_8x1_mul_base_lk_carry_separate(o+64,a+64,b);
}
static void w_one_words(uint64_t *o)
{
    memset(o,0,128*sizeof(*o));
    for (unsigned i=0;i<8;++i) for (unsigned lane=0;lane<8;++lane) o[8*i+lane]=f4_one[4*i];
}
#define W_ADD(o,a,b) w_add_words((o),(a),(b))
#define W_SUB(o,a,b) w_sub_words((o),(a),(b))
#define W_NEG(o,a) w_neg_words((o),(a))
#define W_SELECT(o,a,b,m) w_select_words((o),(a),(b),(m))
#define W_COMPONENT_MUL(o,a,b) w_component_mul((o),(a),(b))
#define W_ONE(o) w_one_words(o)
static void w_import_words(uint64_t *o,const blst_fp2 in[W]);
#include "pairing_r52_wide_impl.h"
static void w_import_words(uint64_t *o,const blst_fp2 in[W])
{
    uint64_t words[W][6];
    for (unsigned c=0;c<2;++c) {
        for (unsigned lane=0;lane<W;++lane) memcpy(words[lane],in[lane].fp[c].l,sizeof(words[lane]));
        (void)avxpos4_from_mont384(o+64*c,(const uint64_t (*)[6])words,52);
    }
}
