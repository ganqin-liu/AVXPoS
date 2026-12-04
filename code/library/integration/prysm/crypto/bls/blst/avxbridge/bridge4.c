#include "bridge4.h"
#include "avxpos4_verify.h"
#include "avxpos4_vms8.h"
#include "avxpos4_frontend1.h"
#include "avxpos4_frontend2.h"
#include "avxpos4_frontend4.h"
#ifdef AVXPOS4_BRIDGE_TEST
#include <stdatomic.h>
static _Atomic uint64_t trace[128];
static _Atomic unsigned fail_next_accumulator,live_accumulators;
void opt_test_fail_next_accumulator(void) { atomic_store(&fail_next_accumulator,1); }
unsigned opt_test_live_accumulators(void) { return atomic_load(&live_accumulators); }
static void count(unsigned i,uint64_t n) { if (i<128) atomic_fetch_add_explicit(trace+i,n,memory_order_relaxed); }
void opt_test_event(unsigned slot) { count(slot,1); }
void opt_trace_reset(void) { for (unsigned i=0;i<128;++i) atomic_store_explicit(trace+i,0,memory_order_relaxed); }
uint64_t opt_trace_get(unsigned i) { return i<128?atomic_load_explicit(trace+i,memory_order_relaxed):0; }
#else
#define count(i,n) ((void)0)
void opt_trace_reset(void) { }
uint64_t opt_trace_get(unsigned i) { (void)i;return 0; }
#endif
int opt_verify_affine(const blst_p1_affine *p,const blst_p2_affine *s,const uint8_t *m,size_t ml,const uint8_t *d,size_t dl)
{
    count(0,1);
    return avxpos4_single_verify_pk_in_g1(p,s,m,ml,d,dl,NULL,0)==BLST_SUCCESS;
}
int opt_fav_affine(const blst_p1_affine *p,size_t n,const blst_p2_affine *s,const uint8_t *m,size_t ml,const uint8_t *d,size_t dl)
{
    count(2,1);
    return avxpos4_fast_aggregate_verify_pk_in_g1(p,n,s,m,ml,d,dl,NULL,0)==BLST_SUCCESS;
}
int opt_sum_p1(const blst_p1_affine *p,size_t n,blst_p1_affine *out)
{ count(1,1);return avxpos4_p1s_add_affine_r52(out,p,n); }
void *opt_p1_accumulator_new(const blst_p1_affine *p,size_t n)
{
    count(1,1);
#ifdef AVXPOS4_BRIDGE_TEST
    if (atomic_exchange(&fail_next_accumulator,0)) return NULL;
#endif
    void *state=avxpos4_p1_accumulator_new(p,n);
#ifdef AVXPOS4_BRIDGE_TEST
    if (state) atomic_fetch_add(&live_accumulators,1);
#endif
    return state;
}
int opt_p1_accumulator_merge(void *out,const void *rhs)
{ return avxpos4_p1_accumulator_merge(out,rhs); }
int opt_p1_accumulator_finish(blst_p1_affine *out,const void *state)
{ return avxpos4_p1_accumulator_to_affine(out,state); }
void opt_p1_accumulator_free(void *state) {
#ifdef AVXPOS4_BRIDGE_TEST
    if (state) atomic_fetch_sub(&live_accumulators,1);
#endif
    avxpos4_p1_accumulator_free(state);
}
int opt_accumulate(void *ctx,const blst_p1_affine *p,const uint8_t *s,const uint8_t *m,const uint8_t *r,size_t n)
{
    count(3,1);count(6,n);count(n<=65?16+(unsigned)n:15,1);
    int ok=avxpos4_vms8_accumulate(ctx,p,0,s,1,m,r,n)==BLST_SUCCESS;
    if (!ok) count(10,1);
    return ok;
}
/* AggregateVerify range on the opt route (counter 104). */
int opt_aggregate_range(void *ctx,const blst_p1_affine *p,const blst_p2_affine *s,const uint8_t *m,size_t n)
{
    if (!ctx) return 0;
    count(104,1);
    return avxpos4_vms8_aggregate_range(ctx,p,s,m,n);
}
int opt_commit(void *ctx)
{ if (!ctx) return 0;count(4,1);avxpos4_vms8_commit(ctx);return 1; }
int opt_finalverify(void *ctx)
{
    if (!ctx) return 0;
    count(5,1);avxpos4_vms8_commit(ctx);return avxpos4_vms8_finalverify(ctx);
}

/* opt decompression / subgroup checks for 1..8 points, dispatched like
 * src/verify.c check_pk_batch: 5..8 -> eight-way, 3..4 -> four-way,
 * 2 -> two-way, 1 -> singleton. These are long continuous computations
 * (square root, subgroup chain), so the R384<->R416 conversion inside each
 * call is amortized. Single-point decompression stays BLST. Contracts match
 * the avx batch entries they replace: canonical R384 affine output,
 * infinity decodes to zero, no subgroup test in decode; the group checks
 * return 1 iff every point is a non-infinity subgroup member. */
int opt_p2_uncompress_upto8(blst_p2_affine *out,const uint8_t *in,size_t n)
{
    if (!out || !in || !n || n>8) return 0;
    count(100,1);
    if (n>=5) return avxpos4_p2s_uncompress_batch8_v8x(out,in,n)!=0;
    if (n>=3) return avxpos4_p2s_uncompress_batch4_v4x(out,in,n)!=0;
    if (n==2) return avxpos4_p2s_uncompress_batch2_v2x(out,in,n)!=0;
    return blst_p2_uncompress(out,in)==BLST_SUCCESS;
}
int opt_p2_groupcheck_upto8(const blst_p2_affine *in,size_t n)
{
    if (!in || !n || n>8) return 0;
    count(101,1);
    if (n>=5) return avxpos4_p2_affines_groupcheck_batch8(in,n)!=0;
    if (n>=3) return avxpos4_p2_affines_groupcheck_batch4(in,n)!=0;
    if (n==2) return avxpos4_p2_affines_groupcheck_batch2(in,n)!=0;
    return avxpos4_p2_affine_groupcheck1(in)!=0;
}
int opt_p1_groupcheck_upto8(const blst_p1_affine *in,size_t n)
{
    if (!in || !n || n>8) return 0;
    count(102,1);
    if (n>=5) return avxpos4_p1_affines_groupcheck_batch8(in,n)!=0;
    if (n>=3) return avxpos4_p1_affines_groupcheck_batch4(in,n)!=0;
    if (n==2) return avxpos4_p1_affines_groupcheck_batch2(in,n)!=0;
    return avxpos4_p1_affine_groupcheck1(in)!=0;
}
/* BLST SigValidate(false) semantics on an already-decoded, on-curve point:
 * infinity is accepted; otherwise the strict opt subgroup check (as the
 * checked Single/FAV path, src/verify.c). */
int opt_p2_sig_in_group(const blst_p2_affine *s)
{
    if (!s) return 0;
    count(103,1);
    return blst_p2_affine_is_inf(s) || avxpos4_p2_affine_groupcheck1(s)!=0;
}
