#include "pairing_r52_internal.h"
#include "host_profile.h"

/* Measured Miller-loop grouping (paper revision), one table per measured host (experiments/miller-schedule.json):
 * every kernel's cost was measured on each host and the cheapest grouping of each n was chosen by dynamic
 * programming. plan[n] lists the blocks run for n pairs, in order; block products are combined with
 * r52_fp12_mul_layout. Kernels: narrow (<=3 pairs), 2-way and 4-way (<=16), 8-way (<=64). Every block is native
 * R52, before any context boundary; the product equals the product of the per-pair Miller values for any grouping. */
enum { R52_PLAN_NARROW, R52_PLAN_W2, R52_PLAN_W4, R52_PLAN_W8 };
typedef struct { unsigned char kind, len; } r52_plan_block;
typedef struct { unsigned char count; r52_plan_block block[2]; } r52_plan;
static const r52_plan plan_default[65] = {
    /*  0 */ {0,{{0,0}}},
    /*  1 */ {1,{{R52_PLAN_NARROW,1}}},
    /*  2 */ {1,{{R52_PLAN_NARROW,2}}},
    /*  3 */ {1,{{R52_PLAN_NARROW,3}}},
    /*  4 */ {1,{{R52_PLAN_W2,4}}},
    /*  5 */ {2,{{R52_PLAN_NARROW,1}, {R52_PLAN_W2,4}}},
    /*  6 */ {1,{{R52_PLAN_W2,6}}},
    /*  7 */ {2,{{R52_PLAN_NARROW,1}, {R52_PLAN_W2,6}}},
    /*  8 */ {1,{{R52_PLAN_W4,8}}},
    /*  9 */ {2,{{R52_PLAN_NARROW,1}, {R52_PLAN_W4,8}}},
    /* 10 */ {1,{{R52_PLAN_W2,10}}},
    /* 11 */ {1,{{R52_PLAN_W4,11}}},
    /* 12 */ {1,{{R52_PLAN_W4,12}}},
    /* 13 */ {2,{{R52_PLAN_NARROW,1}, {R52_PLAN_W4,12}}},
    /* 14 */ {1,{{R52_PLAN_W2,14}}},
    /* 15 */ {1,{{R52_PLAN_W4,15}}},
    /* 16 */ {1,{{R52_PLAN_W4,16}}},
    /* 17 */ {2,{{R52_PLAN_NARROW,1}, {R52_PLAN_W4,16}}},
    /* 18 */ {2,{{R52_PLAN_NARROW,2}, {R52_PLAN_W4,16}}},
    /* 19 */ {2,{{R52_PLAN_NARROW,3}, {R52_PLAN_W4,16}}},
    /* 20 */ {2,{{R52_PLAN_W2,4}, {R52_PLAN_W4,16}}},
    /* 21 */ {1,{{R52_PLAN_W8,21}}},
    /* 22 */ {1,{{R52_PLAN_W8,22}}},
    /* 23 */ {1,{{R52_PLAN_W8,23}}},
    /* 24 */ {1,{{R52_PLAN_W8,24}}},
    /* 25 */ {2,{{R52_PLAN_NARROW,1}, {R52_PLAN_W8,24}}},
    /* 26 */ {2,{{R52_PLAN_NARROW,2}, {R52_PLAN_W8,24}}},
    /* 27 */ {2,{{R52_PLAN_NARROW,3}, {R52_PLAN_W8,24}}},
    /* 28 */ {2,{{R52_PLAN_W2,4}, {R52_PLAN_W8,24}}},
    /* 29 */ {1,{{R52_PLAN_W8,29}}},
    /* 30 */ {1,{{R52_PLAN_W8,30}}},
    /* 31 */ {1,{{R52_PLAN_W8,31}}},
    /* 32 */ {1,{{R52_PLAN_W8,32}}},
    /* 33 */ {2,{{R52_PLAN_NARROW,1}, {R52_PLAN_W8,32}}},
    /* 34 */ {2,{{R52_PLAN_NARROW,2}, {R52_PLAN_W8,32}}},
    /* 35 */ {2,{{R52_PLAN_NARROW,3}, {R52_PLAN_W8,32}}},
    /* 36 */ {2,{{R52_PLAN_W2,4}, {R52_PLAN_W8,32}}},
    /* 37 */ {1,{{R52_PLAN_W8,37}}},
    /* 38 */ {1,{{R52_PLAN_W8,38}}},
    /* 39 */ {1,{{R52_PLAN_W8,39}}},
    /* 40 */ {1,{{R52_PLAN_W8,40}}},
    /* 41 */ {2,{{R52_PLAN_NARROW,1}, {R52_PLAN_W8,40}}},
    /* 42 */ {2,{{R52_PLAN_NARROW,2}, {R52_PLAN_W8,40}}},
    /* 43 */ {2,{{R52_PLAN_NARROW,3}, {R52_PLAN_W8,40}}},
    /* 44 */ {2,{{R52_PLAN_W2,4}, {R52_PLAN_W8,40}}},
    /* 45 */ {1,{{R52_PLAN_W8,45}}},
    /* 46 */ {1,{{R52_PLAN_W8,46}}},
    /* 47 */ {1,{{R52_PLAN_W8,47}}},
    /* 48 */ {1,{{R52_PLAN_W8,48}}},
    /* 49 */ {2,{{R52_PLAN_NARROW,1}, {R52_PLAN_W8,48}}},
    /* 50 */ {2,{{R52_PLAN_NARROW,2}, {R52_PLAN_W8,48}}},
    /* 51 */ {2,{{R52_PLAN_NARROW,3}, {R52_PLAN_W8,48}}},
    /* 52 */ {2,{{R52_PLAN_W2,4}, {R52_PLAN_W8,48}}},
    /* 53 */ {1,{{R52_PLAN_W8,53}}},
    /* 54 */ {1,{{R52_PLAN_W8,54}}},
    /* 55 */ {1,{{R52_PLAN_W8,55}}},
    /* 56 */ {1,{{R52_PLAN_W8,56}}},
    /* 57 */ {2,{{R52_PLAN_NARROW,1}, {R52_PLAN_W8,56}}},
    /* 58 */ {2,{{R52_PLAN_NARROW,2}, {R52_PLAN_W8,56}}},
    /* 59 */ {2,{{R52_PLAN_NARROW,3}, {R52_PLAN_W8,56}}},
    /* 60 */ {2,{{R52_PLAN_W2,4}, {R52_PLAN_W8,56}}},
    /* 61 */ {1,{{R52_PLAN_W8,61}}},
    /* 62 */ {1,{{R52_PLAN_W8,62}}},
    /* 63 */ {1,{{R52_PLAN_W8,63}}},
    /* 64 */ {1,{{R52_PLAN_W8,64}}},
};
static const r52_plan plan_zen5[65] = {
    /*  0 */ {0,{{0,0}}},
    /*  1 */ {1,{{R52_PLAN_NARROW,1}}},
    /*  2 */ {1,{{R52_PLAN_NARROW,2}}},
    /*  3 */ {1,{{R52_PLAN_NARROW,3}}},
    /*  4 */ {1,{{R52_PLAN_W4,4}}},
    /*  5 */ {2,{{R52_PLAN_NARROW,1}, {R52_PLAN_W4,4}}},
    /*  6 */ {1,{{R52_PLAN_W2,6}}},
    /*  7 */ {1,{{R52_PLAN_W4,7}}},
    /*  8 */ {1,{{R52_PLAN_W4,8}}},
    /*  9 */ {2,{{R52_PLAN_NARROW,1}, {R52_PLAN_W4,8}}},
    /* 10 */ {1,{{R52_PLAN_W2,10}}},
    /* 11 */ {1,{{R52_PLAN_W4,11}}},
    /* 12 */ {1,{{R52_PLAN_W4,12}}},
    /* 13 */ {2,{{R52_PLAN_NARROW,1}, {R52_PLAN_W4,12}}},
    /* 14 */ {2,{{R52_PLAN_NARROW,2}, {R52_PLAN_W4,12}}},
    /* 15 */ {1,{{R52_PLAN_W4,15}}},
    /* 16 */ {1,{{R52_PLAN_W4,16}}},
    /* 17 */ {2,{{R52_PLAN_NARROW,1}, {R52_PLAN_W4,16}}},
    /* 18 */ {2,{{R52_PLAN_NARROW,2}, {R52_PLAN_W4,16}}},
    /* 19 */ {2,{{R52_PLAN_NARROW,3}, {R52_PLAN_W4,16}}},
    /* 20 */ {2,{{R52_PLAN_W4,4}, {R52_PLAN_W4,16}}},
    /* 21 */ {1,{{R52_PLAN_W8,21}}},
    /* 22 */ {1,{{R52_PLAN_W8,22}}},
    /* 23 */ {1,{{R52_PLAN_W8,23}}},
    /* 24 */ {1,{{R52_PLAN_W8,24}}},
    /* 25 */ {2,{{R52_PLAN_NARROW,1}, {R52_PLAN_W8,24}}},
    /* 26 */ {2,{{R52_PLAN_NARROW,2}, {R52_PLAN_W8,24}}},
    /* 27 */ {2,{{R52_PLAN_NARROW,3}, {R52_PLAN_W8,24}}},
    /* 28 */ {2,{{R52_PLAN_W4,4}, {R52_PLAN_W8,24}}},
    /* 29 */ {1,{{R52_PLAN_W8,29}}},
    /* 30 */ {1,{{R52_PLAN_W8,30}}},
    /* 31 */ {1,{{R52_PLAN_W8,31}}},
    /* 32 */ {1,{{R52_PLAN_W8,32}}},
    /* 33 */ {2,{{R52_PLAN_NARROW,1}, {R52_PLAN_W8,32}}},
    /* 34 */ {2,{{R52_PLAN_NARROW,2}, {R52_PLAN_W8,32}}},
    /* 35 */ {2,{{R52_PLAN_NARROW,3}, {R52_PLAN_W8,32}}},
    /* 36 */ {2,{{R52_PLAN_W4,4}, {R52_PLAN_W8,32}}},
    /* 37 */ {1,{{R52_PLAN_W8,37}}},
    /* 38 */ {1,{{R52_PLAN_W8,38}}},
    /* 39 */ {1,{{R52_PLAN_W8,39}}},
    /* 40 */ {1,{{R52_PLAN_W8,40}}},
    /* 41 */ {2,{{R52_PLAN_NARROW,1}, {R52_PLAN_W8,40}}},
    /* 42 */ {2,{{R52_PLAN_NARROW,2}, {R52_PLAN_W8,40}}},
    /* 43 */ {2,{{R52_PLAN_NARROW,3}, {R52_PLAN_W8,40}}},
    /* 44 */ {2,{{R52_PLAN_W4,4}, {R52_PLAN_W8,40}}},
    /* 45 */ {1,{{R52_PLAN_W8,45}}},
    /* 46 */ {1,{{R52_PLAN_W8,46}}},
    /* 47 */ {1,{{R52_PLAN_W8,47}}},
    /* 48 */ {1,{{R52_PLAN_W8,48}}},
    /* 49 */ {2,{{R52_PLAN_NARROW,1}, {R52_PLAN_W8,48}}},
    /* 50 */ {2,{{R52_PLAN_NARROW,2}, {R52_PLAN_W8,48}}},
    /* 51 */ {2,{{R52_PLAN_NARROW,3}, {R52_PLAN_W8,48}}},
    /* 52 */ {2,{{R52_PLAN_W4,4}, {R52_PLAN_W8,48}}},
    /* 53 */ {1,{{R52_PLAN_W8,53}}},
    /* 54 */ {1,{{R52_PLAN_W8,54}}},
    /* 55 */ {1,{{R52_PLAN_W8,55}}},
    /* 56 */ {1,{{R52_PLAN_W8,56}}},
    /* 57 */ {2,{{R52_PLAN_NARROW,1}, {R52_PLAN_W8,56}}},
    /* 58 */ {2,{{R52_PLAN_NARROW,2}, {R52_PLAN_W8,56}}},
    /* 59 */ {2,{{R52_PLAN_NARROW,3}, {R52_PLAN_W8,56}}},
    /* 60 */ {2,{{R52_PLAN_W4,4}, {R52_PLAN_W8,56}}},
    /* 61 */ {1,{{R52_PLAN_W8,61}}},
    /* 62 */ {1,{{R52_PLAN_W8,62}}},
    /* 63 */ {1,{{R52_PLAN_W8,63}}},
    /* 64 */ {1,{{R52_PLAN_W8,64}}},
};

static int run_block(r52_fp12 *out,const blst_p2_affine *q,const blst_p1_affine *p,const r52_plan_block *b)
{
    switch (b->kind) {
    case R52_PLAN_NARROW: return r52_miller_narrow(out,q,p,b->len);
    case R52_PLAN_W2: return r52_miller_2(out,q,p,b->len);
    case R52_PLAN_W4: return r52_miller_4(out,q,p,b->len);
    default: return r52_miller_8(out,q,p,b->len);
    }
}

int r52_miller_scheduled(r52_fp12 *out,const blst_p2_affine *q,
                        const blst_p1_affine *p,size_t n)
{
    if (!out || n>64 || (n && (!q || !p))) return -1;
    if (n==0) return r52_miller_narrow(out,q,p,0);
    const r52_plan *plan=avxpos4_host_profile()==AVXPOS4_HOST_ZEN5?plan_zen5:plan_default;
    size_t off=0;
    for (unsigned i=0;i<plan[n].count;++i) {
        const r52_plan_block *b=&plan[n].block[i];
        if (i==0) { if (run_block(out,q,p,b)) return -1; }
        else {
            r52_fp12 part,acc;
            if (run_block(&part,q+off,p+off,b)) return -1;
            r52_fp12_mul_layout(&acc,out,&part);*out=acc;
        }
        off+=b->len;
    }
    return off==n ? 0 : -1;
}
