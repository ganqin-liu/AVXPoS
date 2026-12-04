#ifndef PRYSM_AVXBRIDGE_BRIDGE_H
#define PRYSM_AVXBRIDGE_BRIDGE_H

#include <stddef.h>
#include <stdint.h>

#include "blst.h"
#include "batch_avx.h"
#include "fp12_avx.h"

#ifdef __cplusplus
extern "C" {
#endif

int avx_cgo_noop(void);

int avx_verify_pk_in_g1(const uint8_t *pk, size_t pk_len,
                        const uint8_t *sig, size_t sig_len,
                        const uint8_t *msg, size_t msg_len,
                        const uint8_t *dst, size_t dst_len);

int avx_verify_pk_in_g1_affine(const blst_p1_affine *pk_aff,
                               const blst_p2_affine *sig_aff,
                               const uint8_t *msg, size_t msg_len,
                               const uint8_t *dst, size_t dst_len);

void *avx_pairing_new_ctx(const uint8_t *dst, size_t dst_len);
void avx_pairing_free_ctx(void *ctx_mem);
int avx_pairing_commit_ctx(void *ctx_mem);
int avx_pairing_finalverify_ctx(void *ctx_mem);
int avx_pairing_set_sig_in_g1_ctx(void *ctx_mem, const blst_p2_affine *sig_aff);
int avx_pairing_merge_ctx(void *ctx_mem, void *other_ctx_mem);
int avx_pairing_merge_committed_ctx(void *ctx_mem, void *other_ctx_mem);

int avx_pairing_chk_n_aggr_pk_in_g1_batch8_ctx(void *ctx_mem,
                                                const blst_p1_affine *pks_aff,
                                                const blst_p2_affine *sig_aff,
                                                const uint8_t *msgs32);
int avx_pairing_chk_n_aggr_pk_in_g1_vec_ctx(void *ctx_mem,
                                             const blst_p1_affine *pk_aff,
                                             const blst_p2_affine *sig_aff,
                                             const uint8_t *msg, size_t msg_len);
int avx_pairing_chk_n_aggr_pk_in_g1_range_ctx(void *ctx_mem,
                                               const blst_p1_affine *pks_aff,
                                               const blst_p2_affine *sig_aff,
                                               const uint8_t *msgs32,
                                               size_t n);

int avx_pairing_chk_n_mul_n_aggr_pk_in_g1_sig8_batch8_ctx(void *ctx_mem,
                                                           const blst_p1_affine *pks_aff,
                                                           const blst_p2_affine *sigs_aff,
                                                           const uint8_t *msgs32,
                                                           const uint8_t *scalars64);
int avx_pairing_chk_n_mul_n_aggr_pk_in_g1_vec_ctx(void *ctx_mem,
                                                   const blst_p1_affine *pk_aff,
                                                   const blst_p2_affine *sig_aff,
                                                   const uint8_t *msg, size_t msg_len,
                                                   const uint8_t *scalar, size_t scalar_nbits);
int avx_pairing_chk_n_mul_n_aggr_pk_in_g1_range_ctx(void *ctx_mem,
                                                     const blst_p1_affine *pks_aff,
                                                     const blst_p2_affine *sigs_aff,
                                                     const uint8_t *msgs32,
                                                     const uint8_t *scalars64,
                                                     size_t n);
int avx_pairing_chk_n_mul_n_aggr_compressed_sig_pk_in_g1_range_ctx(void *ctx_mem,
                                                                    const blst_p1_affine *pks_aff,
                                                                    const uint8_t *sigs96,
                                                                    const uint8_t *msgs32,
                                                                    const uint8_t *scalars64,
                                                                    size_t n);

int avx_p1s_add_affine(const blst_p1_affine *pks_aff, size_t n,
                       blst_p1_affine *out_aff);
int avx_p1s_uncompress_batch8(const uint8_t *pks, size_t n,
                              blst_p1_affine *out_aff);
void *avx_p1_accum_new(void);
void avx_p1_accum_free(void *acc_mem);
int avx_p1_accum_add_affine_batch8(void *acc_mem,
                                   const blst_p1_affine *pks_aff,
                                   size_t n);
int avx_p1_accum_merge(void *dst_mem, void *src_mem);
int avx_p1_accum_to_affine(void *acc_mem, blst_p1_affine *out_aff);
int avx_p2s_uncompress_batch8(const uint8_t *sigs, size_t n,
                              blst_p2_affine *out_aff);
int avx_p2s_uncompress_batch8_fast(const uint8_t *sigs, size_t n,
                                   blst_p2_affine *out_aff);
void *avx_p2_accum_new(void);
void avx_p2_accum_free(void *acc_mem);
int avx_p2_accum_add_affine_batch8(void *acc_mem,
                                   const blst_p2_affine *sigs_aff,
                                   size_t n);
int avx_p2_accum_merge(void *dst_mem, void *src_mem);
int avx_p2_accum_to_affine(void *acc_mem, blst_p2_affine *out_aff);
int avx_p1_affines_groupcheck_batch8(const blst_p1_affine *pks_aff, size_t n);
int avx_p2_affines_groupcheck_batch8(const blst_p2_affine *sigs_aff, size_t n);

int avx_aggregate_verify_pk_in_g1(const uint8_t *sig, size_t sig_len,
                                  const uint8_t *const *pks, const size_t *pk_lens,
                                  const uint8_t *const *msgs, const size_t *msg_lens,
                                  size_t n,
                                  const uint8_t *dst, size_t dst_len);

int avx_aggregate_verify_pk_in_g1_affine(const blst_p2_affine *sig_aff,
                                         const blst_p1_affine *pks_aff,
                                         const uint8_t *msgs32,
                                         size_t n,
                                         const uint8_t *dst, size_t dst_len);

int avx_fast_aggregate_verify_pk_in_g1(const uint8_t *sig, size_t sig_len,
                                       const uint8_t *const *pks, const size_t *pk_lens,
                                       size_t n,
                                       const uint8_t *msg, size_t msg_len,
                                       const uint8_t *dst, size_t dst_len);

int avx_fast_aggregate_verify_pk_in_g1_affine(const blst_p2_affine *sig_aff,
                                              const blst_p1_affine *pks_aff,
                                              size_t n,
                                              const uint8_t *msg, size_t msg_len,
                                              const uint8_t *dst, size_t dst_len);

int avx_multiple_aggregate_verify_pk_in_g1(const uint8_t *const *sigs, const size_t *sig_lens,
                                           const uint8_t *const *pks, const size_t *pk_lens,
                                           const uint8_t *const *msgs, const size_t *msg_lens,
                                           const uint8_t *const *scalars,
                                           const size_t *scalar_nbits,
                                           size_t n,
                                           const uint8_t *dst, size_t dst_len);

int avx_multiple_aggregate_verify_pk_in_g1_affine(const blst_p2_affine *sigs_aff,
                                                  const blst_p1_affine *pks_aff,
                                                  const uint8_t *msgs32,
                                                  const uint8_t *scalars64,
                                                  size_t n,
                                                  const uint8_t *dst, size_t dst_len);

#ifdef __cplusplus
}
#endif

#endif
