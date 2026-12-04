#ifndef AVXPOS4_PRYSM_BRIDGE_H
#define AVXPOS4_PRYSM_BRIDGE_H
#include "bridge.h"
int opt_verify_affine(const blst_p1_affine *,const blst_p2_affine *,const uint8_t *,size_t,const uint8_t *,size_t);
int opt_fav_affine(const blst_p1_affine *,size_t,const blst_p2_affine *,const uint8_t *,size_t,const uint8_t *,size_t);
int opt_sum_p1(const blst_p1_affine *,size_t,blst_p1_affine *);
void *opt_p1_accumulator_new(const blst_p1_affine *,size_t);
int opt_p1_accumulator_merge(void *,const void *);
int opt_p1_accumulator_finish(blst_p1_affine *,const void *);
void opt_p1_accumulator_free(void *);
#ifdef AVXPOS4_BRIDGE_TEST
void opt_test_fail_next_accumulator(void);
unsigned opt_test_live_accumulators(void);
#endif
int opt_accumulate(void *,const blst_p1_affine *,const uint8_t *,const uint8_t *,const uint8_t *,size_t);
int opt_p2_uncompress_upto8(blst_p2_affine *,const uint8_t *,size_t);
int opt_p2_groupcheck_upto8(const blst_p2_affine *,size_t);
int opt_p1_groupcheck_upto8(const blst_p1_affine *,size_t);
int opt_p2_sig_in_group(const blst_p2_affine *);
int opt_aggregate_range(void *,const blst_p1_affine *,const blst_p2_affine *,const uint8_t *,size_t);
int opt_commit(void *);
int opt_finalverify(void *);
void opt_trace_reset(void);
uint64_t opt_trace_get(unsigned);
#endif
