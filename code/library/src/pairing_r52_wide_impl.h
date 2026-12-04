#include "pairing_r52_linear.h"
/* Instantiated in the width-specific translation units. All coefficients
 * are normalized R416 [0,2p). Widths 2/4 use adjacent real/imaginary lanes;
 * width 8 uses separate real/imaginary vectors. No scalar pairing fallback
 * is hidden in these loops: each Fp2 kernel operates on W instances. */
#include "pairing_r52_internal.h"
#include <string.h>

typedef struct { uint64_t v[16*W]; } w_fp2;
typedef struct { w_fp2 c[3]; } w_fp6;
typedef struct { w_fp6 c[2]; } w_fp12;
typedef struct { w_fp2 x,y,z; } w_g2;
#if W == 2
typedef w_fp2 w_coord; /* Generic differential control only. */
#else
/* G1 coordinate storage: W4 non-split fp_4x1 [limb][lane] (the original
 * used limb-split fp_4x2), W8 one SoA plane. */
typedef struct { uint64_t v[8*W]; } w_coord;
#endif

static inline void w_f2_add(w_fp2 *o,const w_fp2 *a,const w_fp2 *b)
{ W_ADD(o->v,a->v,b->v); }
static inline void w_f2_sub(w_fp2 *o,const w_fp2 *a,const w_fp2 *b)
{ W_SUB(o->v,a->v,b->v); }
static inline void w_f2_neg(w_fp2 *o,const w_fp2 *a)
{ W_NEG(o->v,a->v); }
static inline void w_f2_mul(w_fp2 *o,const w_fp2 *a,const w_fp2 *b)
{ W_MUL(o->v,a->v,b->v); }
static inline void w_f2_sqr(w_fp2 *o,const w_fp2 *a)
{ W_SQR(o->v,a->v); }
static inline void w_f2_double(w_fp2 *o,const w_fp2 *a)
{ w_f2_add(o,a,a); }
static inline void w_f2_triple(w_fp2 *o,const w_fp2 *a)
{ w_fp2 t;w_f2_double(&t,a);w_f2_add(o,&t,a); }
static inline void w_f2_octuple(w_fp2 *o,const w_fp2 *a)
{ w_f2_double(o,a);w_f2_double(o,o);w_f2_double(o,o); }
static inline void w_f2_xi(w_fp2 *o,const w_fp2 *a)
{
#if W == 8
    /* Separate component planes need no cross-lane permutation. Form both
     * results before storing, since o may alias a. */
    w_fp2 result;f8_sub(result.v,a->v,a->v+64);
    f8_add(result.v+64,a->v,a->v+64);*o=result;
#else
    /* Swap re/im within each lane, then one single-pass mixed add/sub
     * (R48 structure, pairing_r52_linear.h): re-im on real lanes, im+re on
     * imaginary lanes. Both operands are read before o is written. */
    w_fp2 swapped;
    for (unsigned i=0;i<8;++i) {
#if W == 2
        __m256i x=_mm256_loadu_si256((const __m256i *)(const void *)(a->v+4*i));
        _mm256_storeu_si256((__m256i *)(void *)(swapped.v+4*i),_mm256_permute4x64_epi64(x,0xb1));
#else
        __m512i x=_mm512_loadu_si512(a->v+8*i);
        _mm512_storeu_si512(swapped.v+8*i,_mm512_permutex_epi64(x,0xb1));
#endif
    }
#if W == 2
    r52_mixed4(o->v,a->v,swapped.v,0x0a);
#else
    r52_mixed8(o->v,a->v,swapped.v,0xaa);
#endif
#endif
}
static void w_f2_one(w_fp2 *o)
{ W_ONE(o->v); }
static void w_one(w_fp12 *o)
{ memset(o,0,sizeof(*o));w_f2_one(&o->c[0].c[0]); }

#include "generated/pairing_r52_wide_formulas.h"

static void w_tower_sqr(w_fp12 *o,const w_fp12 *a,int coefficients)
{
    (void)coefficients;
    w_fp12_sqr(o,a);
}
static void w_tower_sparse(w_fp12 *o,const w_fp12 *a,const w_fp6 *line,int coefficients)
{
    (void)coefficients;
    w_fp12_sparse(o,a,line);
}

typedef struct {
    w_g2 t;
    w_fp2 q[2];w_coord px2[2];
    uint8_t active;
} w_state;

static void w_state_init(w_state *o,const blst_p2_affine *q,
                         const blst_p1_affine *p,size_t n)
{
    /* n=1..W. Dummy lanes duplicate a finite point, so incomplete line
     * formulas retain the subgroup preconditions even for inactive lanes. */
    blst_fp2 words[W];
    for (unsigned c=0;c<2;++c) {
        for (unsigned lane=0;lane<W;++lane) {
            size_t i=lane<n?lane:0;
            words[lane]=c?q[i].y:q[i].x;
        }
        w_import_words(o->q[c].v,words);
    }
    /* Import distinct X/Y once, then arrange the original coordinate layout
     * in R416. No duplicate Montgomery conversion of a coordinate. */
    w_fp2 xy;
    for (unsigned lane=0;lane<W;++lane) {
        size_t i=lane<n?lane:0;words[lane].fp[0]=p[i].x;words[lane].fp[1]=p[i].y;
    }
    w_import_words(xy.v,words);
    for (unsigned i=0;i<8;++i) for (unsigned lane=0;lane<W;++lane) {
#if W == 4
        /* fp_4x1 [limb][lane]: the four G1 lanes, non-split. */
        o->px2[0].v[4*i+lane]=xy.v[W_INDEX(i,lane,0)];o->px2[1].v[4*i+lane]=xy.v[W_INDEX(i,lane,1)];
#elif W == 8
        o->px2[0].v[8*i+lane]=xy.v[W_INDEX(i,lane,0)];o->px2[1].v[8*i+lane]=xy.v[W_INDEX(i,lane,1)];
#else
        for (unsigned c=0;c<2;++c) {
        o->px2[0].v[W_INDEX(i,lane,c)]=xy.v[W_INDEX(i,lane,0)];
        o->px2[1].v[W_INDEX(i,lane,c)]=xy.v[W_INDEX(i,lane,1)];
        }
#endif
    }
#if W == 4
    f4_add(o->px2[0].v,o->px2[0].v,o->px2[0].v);f4_neg(o->px2[0].v,o->px2[0].v);
    f4_add(o->px2[1].v,o->px2[1].v,o->px2[1].v);
#elif W == 8
    f8_add(o->px2[0].v,o->px2[0].v,o->px2[0].v);f8_neg(o->px2[0].v,o->px2[0].v);
    f8_add(o->px2[1].v,o->px2[1].v,o->px2[1].v);
#else
    w_f2_double(&o->px2[0],&o->px2[0]);w_f2_double(&o->px2[1],&o->px2[1]);
    w_f2_neg(&o->px2[0],&o->px2[0]);
#endif
    o->t.x=o->q[0];o->t.y=o->q[1];w_f2_one(&o->t.z);
    o->active=(uint8_t)((1u<<n)-1u);
}
static void w_line_evaluate(w_fp6 *line,const w_state *state)
{
    W_COMPONENT_MUL(line->c[1].v,line->c[1].v,state->px2[0].v);
    W_COMPONENT_MUL(line->c[2].v,line->c[2].v,state->px2[1].v);
    /* Mask the LINE to (1,0,0), never the accumulated product. A lane that
     * is inactive in the last group may contain earlier groups' work. */
    uint8_t inactive=(uint8_t)(((1u<<W)-1u)^state->active);
    if (!inactive) return; /* active count is public; full groups need no mask. */
    const w_fp2 zero={{0}};w_fp2 one;w_f2_one(&one);
    W_SELECT(line->c[0].v,line->c[0].v,one.v,inactive);
    W_SELECT(line->c[1].v,line->c[1].v,zero.v,inactive);
    W_SELECT(line->c[2].v,line->c[2].v,zero.v,inactive);
}
static void w_step(w_fp12 *acc,w_state *state,int add,int first,int coefficients)
{
    w_fp6 line;
    if (add) w_line_add(&line,&state->t,&state->t,state->q);
    else w_line_double(&line,&state->t,&state->t);
    w_line_evaluate(&line,state);
    if (first) {
        memset(acc,0,sizeof(*acc));acc->c[0].c[0]=line.c[0];
        acc->c[0].c[1]=line.c[1];acc->c[1].c[1]=line.c[2];
    } else w_tower_sparse(acc,acc,&line,coefficients);
}
static void w_loop(w_fp12 *out,const blst_p2_affine *q,const blst_p1_affine *p,size_t n,int coefficients)
{
    w_one(out);if (!n) return;
    w_state states[MAX_GROUPS];size_t groups=(n+W-1)/W;
    for (size_t g=0;g<groups;++g) {
        size_t count=n-g*W;if (count>W) count=W;
        w_state_init(&states[g],q+g*W,p+g*W,count);
        w_step(out,&states[g],0,g==0,coefficients);
    }
    static const unsigned counts[]={2,3,9,32,16};
    for (unsigned k=0;k<5;++k) {
        for (size_t g=0;g<groups;++g) w_step(out,&states[g],1,0,coefficients);
        for (unsigned j=0;j<counts[k];++j) {
            /* One W-instance square, shared across groups: for each lane l,
             * acc_l <- acc_l^2 * product_g line_(g,l). */
            w_tower_sqr(out,out,coefficients);
            for (size_t g=0;g<groups;++g) w_step(out,&states[g],0,0,coefficients);
        }
    }
    w_fp12_conj(out,out);
}
static void w_extract(r52_fp12 *out,const w_fp12 *a,unsigned lane)
{
    for (unsigned h=0;h<2;++h) for (unsigned j=0;j<3;++j)
        for (unsigned i=0;i<8;++i) for (unsigned c=0;c<2;++c)
            out->c[h].c[j].v[2*i+c]=a->c[h].c[j].v[W_INDEX(i,lane,c)];
}
static inline void w_permute(w_fp12 *out,const w_fp12 *a,unsigned stride)
{
#if W == 2
    (void)stride; /* The only reduction stride is one. */
    for (unsigned h=0;h<2;++h) for (unsigned j=0;j<3;++j) for (unsigned i=0;i<8;++i) {
        __m256i x=_mm256_loadu_si256((const __m256i *)(const void *)(a->c[h].c[j].v+4*i));
        _mm256_storeu_si256((__m256i *)(void *)(out->c[h].c[j].v+4*i),_mm256_permute4x64_epi64(x,0x4e));
    }
#else
#if W == 4
    const __m512i idx=stride==1?_mm512_setr_epi64(2,3,0,1,6,7,4,5):
                                   _mm512_setr_epi64(4,5,6,7,0,1,2,3);
#else
    const __m512i idx=stride==1?_mm512_setr_epi64(1,0,3,2,5,4,7,6):
                      stride==2?_mm512_setr_epi64(2,3,0,1,6,7,4,5):
                                   _mm512_setr_epi64(4,5,6,7,0,1,2,3);
#endif
    for (unsigned h=0;h<2;++h) for (unsigned j=0;j<3;++j) for (unsigned i=0;i<16*W;i+=8)
        _mm512_storeu_si512(out->c[h].c[j].v+i,
            _mm512_permutexvar_epi64(idx,_mm512_loadu_si512(a->c[h].c[j].v+i)));
#endif
}
static void w_reduce(r52_fp12 *out,const w_fp12 *a)
{
    w_fp12 product=*a,other;
    /* XOR butterfly: after stride s, each lane contains a product over
     * 2s distinct original lanes. Every lane contains the full product at
     * the end. No R384 boundary or BLST multiplication occurs here. */
    w_permute(&other,&product,1);w_fp12_mul(&product,&product,&other);
#if W >= 4
    w_permute(&other,&product,2);w_fp12_mul(&product,&product,&other);
#endif
#if W == 8
    w_permute(&other,&product,4);w_fp12_mul(&product,&product,&other);
#endif
    w_extract(out,&product,0);
}
int W_ENTRY(r52_fp12 *out,const blst_p2_affine *q,const blst_p1_affine *p,size_t n)
{
    if (!out || n>W*MAX_GROUPS || (n && (!q || !p))) return -1;
#if W == 2
    r52_fp12 lanes[2];(void)r52_miller_2_layout_lanes(lanes,q,p,n);
    r52_fp12_mul_layout(out,&lanes[0],&lanes[1]);return 0;
#else
    w_fp12 acc;w_loop(&acc,q,p,n,1);
#if W == 4
    if (n==4) {
        /* Original exact-four route: (lane0*lane1)*(lane2*lane3), using
         * coefficient SIMD. Batch/padded routes retain their butterfly. */
        r52_fp12 lanes[4],p01,p23;
        for(unsigned lane=0;lane<4;++lane) w_extract(&lanes[lane],&acc,lane);
        r52_fp12_mul_layout(&p01,&lanes[0],&lanes[1]);r52_fp12_mul_layout(&p23,&lanes[2],&lanes[3]);
        r52_fp12_mul_layout(out,&p01,&p23);return 0;
    }
#endif
    w_reduce(out,&acc);return 0;
#endif
}
int W_LANES(r52_fp12 *out,const blst_p2_affine *q,const blst_p1_affine *p,size_t n)
{
    if (!out || n>W*MAX_GROUPS || (n && (!q || !p))) return -1;
#if W == 2
    return r52_miller_2_layout_lanes(out,q,p,n);
#else
    w_fp12 acc;w_loop(&acc,q,p,n,1);
    for (unsigned lane=0;lane<W;++lane) w_extract(out+lane,&acc,lane);
    return 0;
#endif
}
#if W == 2
/* Internal differential controls retain the generic two-instance tower. */
int r52_miller_2_control(r52_fp12 *out,const blst_p2_affine *q,const blst_p1_affine *p,size_t n)
{
    if (!out || n>W*MAX_GROUPS || (n && (!q || !p))) return -1;
    w_fp12 acc;w_loop(&acc,q,p,n,0);w_reduce(out,&acc);return 0;
}
int r52_miller_2_lanes_control(r52_fp12 *out,const blst_p2_affine *q,const blst_p1_affine *p,size_t n)
{
    if (!out || n>W*MAX_GROUPS || (n && (!q || !p))) return -1;
    w_fp12 acc;w_loop(&acc,q,p,n,0);
    for (unsigned lane=0;lane<W;++lane) w_extract(out+lane,&acc,lane);
    return 0;
}
#endif
