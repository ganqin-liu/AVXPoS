#include "pairing_r52_internal.h"
#include "field2_internal.h"
#define W 2
#define MAX_GROUPS 8
#define W_ENTRY r52_miller_2
#define W_LANES r52_miller_2_lanes
#define W_INDEX(limb,lane,c) ((limb)*4+(lane)*2+(c))
#define W_ADD(o,a,b) p2v_add((o),(a),(b))
#define W_SUB(o,a,b) p2v_sub((o),(a),(b))
#define W_NEG(o,a) p2v_neg((o),(a))
#define W_MUL(o,a,b) P2_FP2_MUL((o),(a),(b))
#define W_SQR(o,a) P2_FP2_SQR((o),(a))
#define W_SELECT(o,a,b,m) p2c_select((o),(a),(b),(m))
#define W_ONE(o) memcpy((o),p2c_one,sizeof(p2c_one))
extern void avxpos4_p4_g1vl_comba_mul(uint64_t *,const uint64_t *,const uint64_t *);
#define W_COMPONENT_MUL(o,a,b) avxpos4_p4_g1vl_comba_mul((o),(a),(b))
static void w_import_words(uint64_t *o,const blst_fp2 in[W]);
#include "pairing_r52_wide_impl.h"
static void w_import_words(uint64_t *o,const blst_fp2 in[W])
{
    uint64_t words[W][2][6];
    for (unsigned lane=0;lane<W;++lane) for (unsigned c=0;c<2;++c)
        memcpy(words[lane][c],in[lane].fp[c].l,sizeof(words[lane][c]));
    p2c_from_mont384(o,(const uint64_t (*)[2][6])words);
}
