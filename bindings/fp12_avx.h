#ifndef _FP12_AVX_H
#define _FP12_AVX_H

#include <stdint.h>
#include <stdio.h>
#include "intrin.h"
#include "fields.h"
#include "blst.h"


// ----------------------------------------------------------------------------
// 48-bit-per-limb representation: 8 * 48-bit = 384-bit

#define BRADIX 48
#define NWORDS 8
#define VWORDS 4 // NWORDS / 2
#define SWORDS 6
#define BMASK 0xFFFFFFFFFFFFULL
#define FMASK 0xFFFFFFFFFFFFFFFFULL
#define BALIGN 4 // 52 (AVX-512IFMA) - 48 (BRADIX) = 4

// G2 MULTIPLICATION WINDOW SIZE
#ifndef WINDOWSIZEGLS
#define WINDOWSIZEGLS 5
#endif
// G1 MULTIPLICATION WINDOW SIZE
#ifndef WINDOWSIZEGLV
#define WINDOWSIZEGLV 5
#endif
#ifndef WINDOWSIZEGLV_1X
#define WINDOWSIZEGLV_1X WINDOWSIZEGLV
#endif
#ifndef WINDOWSIZEGLS_1X
#define WINDOWSIZEGLS_1X WINDOWSIZEGLS
#endif

// Width-8 E2 scalar-multiplication window. Guarded so that the window
// tuning script can override it with -DPOINTE2_8X_WBITS=<w>; the default
// is the measured selection.
#ifndef POINTE2_8X_WBITS
#define POINTE2_8X_WBITS 4
#endif
// Width-one G1 doubling is platform-sensitive. The Zen 5 reference build
// keeps the scalar blst path, while secondary-platform experiments can select
// the vector formula with -DPOINTE1_1X_DBLVEC=1.
#ifndef POINTE1_1X_DBLVEC
#define POINTE1_1X_DBLVEC 0
#endif

// Fp element
typedef __m512i fp_8x1w[NWORDS];
typedef __m512i fpx2_8x1w[2 * NWORDS];
typedef __m512i fp_4x2w[VWORDS];
typedef __m512i fpx2_4x2w[3 * VWORDS];
typedef __m512i fp_2x4w[VWORDS / 2];
typedef __m512i fpx2_2x4w[2 * VWORDS];
typedef __m256i fp_2x2w[VWORDS];
typedef __m256i fpx2_2x2w[3 * VWORDS];
// Fp2 element
typedef fp_8x1w fp2_8x1x1w[2];
typedef fpx2_8x1w fp2x2_8x1x1w[2];
typedef __m512i fp2_4x2x1w[NWORDS];
typedef __m512i fp2x2_4x2x1w[2 * NWORDS];
typedef __m512i fp2_2x4x1w[NWORDS];
typedef __m512i fp2x2_2x4x1w[2 * NWORDS];
typedef __m512i fp2_2x2x2w[VWORDS];
typedef __m512i fp2x2_2x2x2w[3 * VWORDS];
typedef __m512i fp2_1x4x2w[VWORDS];
typedef __m512i fp2x2_1x4x2w[3 * VWORDS];
// Fp4 element
typedef __m512i fp4_2x2x2x1w[NWORDS];
typedef __m512i fp4x2_2x2x2x1w[2 * NWORDS];
typedef __m512i fp4_1x2x2x2w[VWORDS];
typedef __m512i fp4x2_1x2x2x2w[3 * VWORDS];

typedef byte pow256[256 / 8];
// #define NLIMBS(bits)   (bits/LIMB_T_BITS)

typedef limb_t vec256[4];
#if !defined(__clang__) && !defined(__builtin_assume)
#if defined(__GNUC__) && __GNUC__ >= 5
#define __builtin_assume(condition) \
  if (!(condition))                 \
  __builtin_unreachable()
#elif defined(_MSC_VER)
#define __builtin_assume(condition) __assume(condition)
#else
#define __builtin_assume(condition) (void)(condition)
#endif
#endif

static uint64_t frobenius_x48i[NWORDS] = {
    0xC9E4867545C3ULL,
    0x3285A5D5890DULL,
    0x7E2C2AF32253ULL,
    0x50880866309BULL,
    0x1B8C7E881024ULL,
    0xE2DB9068A20DULL,
    0x853A14E4F04FULL,
    0x14E56D3F1564ULL};
static uint64_t frobenius_y48[NWORDS] = {
    0x585DA55C9AD1ULL,
    0x86C181833E2FULL,
    0x37324294213DULL,
    0x382844C88B62ULL,
    0x2AFD19103E18ULL,
    0xAC7CF0B992ADULL,
    0x5EC81D794E4FULL,
    0xBD592FC7D82ULL};
static uint64_t frobenius_y48i[NWORDS] = {
    0xA7A25AA30FDAULL,
    0x2A927E7C7BCFULL,
    0xBEF1DC17DEC1ULL,
    0x2F088DD86B4EULL,
    0x2087DA74D4A7ULL,
    0x96CEBC1DD1CAULL,
    0x87D22DA25966ULL,
    0xE2B7EEDBBFDULL};

extern const uint64_t P52[NWORDS];
extern const uint64_t dP52[NWORDS];
extern const uint64_t tP52[NWORDS];
extern const uint64_t frobenius_x52i[NWORDS];
extern const uint64_t frobenius_y52[NWORDS];
extern const uint64_t frobenius_y52i[NWORDS];

typedef struct
{
  fp_2x2w xy, zz;
} pointe1_2x2w;
typedef struct
{
  fp2_2x2x2w xy, zz;
} pointe2_2x2x2w;

// vector transfer
void vec2x2x2_to_p2(blst_p2 *r, const fp2_2x2x2w pa, const fp2_2x2x2w paz);
void p2_to_vec2x2x2(fp2_2x2x2w r, fp2_2x2x2w rz, const blst_p2 *p);
void vec2x2_to_p1(blst_p1 *r, const fp_2x2w pa, const fp_2x2w paz);
void p1_to_vec2x2(fp_2x2w r, fp_2x2w rz, const blst_p1 *p1);
void fp_4x2_to_2x4(fp_2x4w r1, fp_2x4w r2, const fp_4x2w a);
void fp_2x4_to_4x2(fp_4x2w r, const fp_2x4w a, const fp_2x4w b);
void fp_4x2to2x2(fp_2x2w r1, fp_2x2w r2, const fp_4x2w a);
void fp_2x2to4x2(fp_4x2w r, const fp_2x2w a, const fp_2x2w b);

// e2 op
void print_p2(const blst_p2 *p);
void pointe2_dadd_v2(pointe2_2x2x2w *r, const pointe2_2x2x2w *pa, const pointe2_2x2x2w *pb);
void pointe2_dadd_v3(pointe2_2x2x2w *r, const pointe2_2x2x2w *p1, const pointe2_2x2x2w *p2);
void pointe2_double_v1(pointe2_2x2x2w *r, const pointe2_2x2x2w *pa);
void pointe2_double_v2(pointe2_2x2x2w *r, const pointe2_2x2x2w *pa);
void pointe2_double_v3(pointe2_2x2x2w *r, const pointe2_2x2x2w *pa);
void pointe2_add_v1(pointe2_2x2x2w *r, const pointe2_2x2x2w *pa, const pointe2_2x2x2w *pb);
void pointe2_add_v2(pointe2_2x2x2w *r, const pointe2_2x2x2w *p1, const pointe2_2x2x2w *p2);
void pointe2_add_v3(pointe2_2x2x2w *r, const pointe2_2x2x2w *p1, const pointe2_2x2x2w *p2);
void pointe2_mult_gls_vec(pointe2_2x2x2w *out, const pointe2_2x2x2w *in, const pow256 SK);
void pointe2_mult_w5_vec(pointe2_2x2x2w *ret, const pointe2_2x2x2w *P, const byte *scalar, size_t nbits);
void pointe2_sign_vec(blst_p2 *out, const blst_p2 *in, const pow256 SK);
void isogeny_map_to_e2_vec_v1(pointe2_2x2x2w *out, const blst_p2 *p);
void clear_cofactor_vec(pointe2_2x2x2w *r, const pointe2_2x2x2w *in);
void map_to_g2_vec(blst_p2 *out, const vec384x u, const vec384x v);
bool_t groupcheck_g2_vec(const blst_p2 *p);
void hash_to_g2_vec(blst_p2 *p, const unsigned char *msg, size_t msg_len, const unsigned char *DST, size_t DST_len, const unsigned char *aug, size_t aug_len);
void encode_to_g2_vec(blst_p2 *p, const unsigned char *msg, size_t msg_len,
                      const unsigned char *DST, size_t DST_len, const unsigned char *aug, size_t aug_len);
bool_t groupcheck_g2_8x(const blst_p2 in[8], uint8_t out_mask[8]);
void hash_to_g2_2x(blst_p2 out[2],
                   const unsigned char *const msg[2], const size_t msg_len[2],
                   const unsigned char *DST, size_t DST_len,
                   const unsigned char *const aug[2], const size_t aug_len[2]);
void hash_to_g2_4x(blst_p2 out[4],
                   const unsigned char *const msg[4], const size_t msg_len[4],
                   const unsigned char *DST, size_t DST_len,
                   const unsigned char *const aug[4], const size_t aug_len[4]);
void hash_to_g2_8x(blst_p2 out[8],
                   const unsigned char *const msg[8], const size_t msg_len[8],
                   const unsigned char *DST, size_t DST_len,
                   const unsigned char *const aug[8], const size_t aug_len[8]);
void encode_to_g2_8x(blst_p2 out[8],
                     const unsigned char *const msg[8], const size_t msg_len[8],
                     const unsigned char *DST, size_t DST_len,
                     const unsigned char *const aug[8], const size_t aug_len[8]);
void sign_in_g2_vec(blst_p2 *sig, const unsigned char *msg, size_t msg_len,
                    const unsigned char *DST, size_t DST_len, const unsigned char *aug, size_t aug_len, const pow256 SK);

// e1 op
void print_p1(const blst_p1 *p);
void pointe1_dadd_v1(pointe1_2x2w *r, const pointe1_2x2w *p1, const pointe1_2x2w *p2);
void pointe1_double_v1(pointe1_2x2w *r, const pointe1_2x2w *pa);
void pointe1_double_v2(pointe1_2x2w *r, const pointe1_2x2w *pa);
void pointe1_add_v1(pointe1_2x2w *r, const pointe1_2x2w *p1, const pointe1_2x2w *p2);
void pointe1_times_minus_z_vec(pointe1_2x2w *out, const pointe1_2x2w *in);
void pointe1_mult_glv_vec(blst_p1 *out, const blst_p1 *in, const pow256 SK);
void pointe1_mult_w5_vec(pointe1_2x2w *ret, const pointe1_2x2w *P, const byte *scalar, size_t nbits);
void pointe1_sign_vec(blst_p1 *out, const blst_p1 *in, const pow256 SK);
void isogeny_map_to_e1_vec_v1(pointe1_2x2w *out, const blst_p1 *p);
void map_to_g1_vec(blst_p1 *out, const vec384 u, const vec384 v);
bool_t groupcheck_g1_vec(const blst_p1 *p);
bool_t groupcheck_g1_2x(const blst_p1 in[2], uint8_t out_mask[2]);
bool_t groupcheck_g1_4x(const blst_p1 in[4], uint8_t out_mask[4]);
bool_t groupcheck_g1_8x(const blst_p1 in[8], uint8_t out_mask[8]);
bool_t groupcheck_g2_2x(const blst_p2 in[2], uint8_t out_mask[2]);
bool_t groupcheck_g2_4x(const blst_p2 in[4], uint8_t out_mask[4]);
void hash_to_g1_8x(blst_p1 out[8],
                   const unsigned char *const msg[8], const size_t msg_len[8],
                   const unsigned char *DST, size_t DST_len,
                   const unsigned char *const aug[8], const size_t aug_len[8]);
void encode_to_g1_8x(blst_p1 out[8],
                     const unsigned char *const msg[8], const size_t msg_len[8],
                     const unsigned char *DST, size_t DST_len,
                     const unsigned char *const aug[8], const size_t aug_len[8]);
void hash_to_g1_vec(blst_p1 *p, const unsigned char *msg, size_t msg_len,
                    const unsigned char *DST, size_t DST_len, const unsigned char *aug, size_t aug_len);
void encode_to_g1_vec(blst_p1 *p, const unsigned char *msg, size_t msg_len,
                      const unsigned char *DST, size_t DST_len, const unsigned char *aug, size_t aug_len);
void sign_in_g1_vec(blst_p1 *sig, const unsigned char *msg, size_t msg_len,
                    const unsigned char *DST, size_t DST_len, const unsigned char *aug, size_t aug_len, const pow256 SK);

// aggregation interface
BLST_ERROR pairing_chk_n_aggr_pk_in_g1_vec(blst_pairing *ctx,
                                                const blst_p1_affine *PK,
                                                size_t pk_grpchk,
                                                const blst_p2_affine *signature,
                                                size_t sig_grpchk,
                                                const void *msg, size_t msg_len,
                                                const void *aug, size_t aug_len);

BLST_ERROR pairing_chk_n_mul_n_aggr_pk_in_g1_vec(blst_pairing *ctx,
                                                      const blst_p1_affine *PK,
                                                      size_t pk_grpchk,
                                                      const blst_p2_affine *sig,
                                                      size_t sig_grpchk,
                                                      const byte *scalar,
                                                      size_t nbits,
                                                      const void *msg,
                                                      size_t msg_len,
                                                      const void *aug,
                                                      size_t aug_len);

BLST_ERROR pairing_chk_n_aggr_pk_in_g1_batch8_vec(blst_pairing *ctx,
                                                       const blst_p1_affine PK[8],
                                                       size_t pk_grpchk,
                                                       const blst_p2_affine *signature,
                                                       size_t sig_grpchk,
                                                       const void *const msg[8],
                                                       const size_t msg_len[8],
                                                       const void *const aug[8],
                                                       const size_t aug_len[8]);

BLST_ERROR pairing_chk_n_mul_n_aggr_pk_in_g1_batch8_vec(blst_pairing *ctx,
                                                             const blst_p1_affine PK[8],
                                                             size_t pk_grpchk,
                                                             const blst_p2_affine *signature,
                                                             size_t sig_grpchk,
                                                             const byte *const scalars[8],
                                                             const size_t scalar_nbits[8],
                                                             const void *const msg[8],
                                                             const size_t msg_len[8],
                                                             const void *const aug[8],
                                                             const size_t aug_len[8]);

BLST_ERROR pairing_chk_n_mul_n_aggr_pk_in_g1_sig8_batch8_vec(blst_pairing *ctx,
                                                                  const blst_p1_affine PK[8],
                                                                  size_t pk_grpchk,
                                                                  const blst_p2_affine signature[8],
                                                                  size_t sig_grpchk,
                                                                  const byte *const scalars[8],
                                                                  const size_t scalar_nbits[8],
                                                                  const void *const msg[8],
                                                                  const size_t msg_len[8],
                                                                  const void *const aug[8],
                                                                  const size_t aug_len[8]);

BLST_ERROR pairing_chk_n_aggr_pk_in_g1_mloop_n_msg32_vec(blst_pairing *ctx,
                                                              const blst_p1_affine *PK,
                                                              size_t pk_grpchk,
                                                              const blst_p2_affine *signature,
                                                              size_t sig_grpchk,
                                                              const uint8_t *msgs32,
                                                              size_t n);

BLST_ERROR pairing_chk_n_mul_n_aggr_pk_in_g1_mloop_n_msg32_scalar64_vec(blst_pairing *ctx,
                                                                             const blst_p1_affine *PK,
                                                                             size_t pk_grpchk,
                                                                             const blst_p2_affine *signature,
                                                                             size_t sig_grpchk,
                                                                             const uint8_t *msgs32,
                                                                             const uint8_t *scalars64,
                                                                             size_t n);

BLST_ERROR pairing_chk_n_mul_n_aggr_compressed_sig_pk_in_g1_mloop_n_msg32_scalar64_vec(blst_pairing *ctx,
                                                                                            const blst_p1_affine *PK,
                                                                                            size_t pk_grpchk,
                                                                                            const uint8_t *sigs96,
                                                                                            size_t sig_grpchk,
                                                                                            const uint8_t *msgs32,
                                                                                            const uint8_t *scalars64,
                                                                                            size_t n);

BLST_ERROR pairing_chk_n_aggr_pk_in_g2_vec(blst_pairing *ctx,
                                                const blst_p2_affine *PK,
                                                size_t pk_grpchk,
                                                const blst_p1_affine *signature,
                                                size_t sig_grpchk,
                                                const void *msg, size_t msg_len,
                                                const void *aug, size_t aug_len);

BLST_ERROR pairing_chk_n_mul_n_aggr_pk_in_g2_vec(blst_pairing *ctx,
                                                      const blst_p2_affine *PK,
                                                      size_t pk_grpchk,
                                                      const blst_p1_affine *sig,
                                                      size_t sig_grpchk,
                                                      const byte *scalar,
                                                      size_t nbits,
                                                      const void *msg,
                                                      size_t msg_len,
                                                      const void *aug,
                                                      size_t aug_len);

BLST_ERROR pairing_chk_n_aggr_pk_in_g2_batch8_vec(blst_pairing *ctx,
                                                       const blst_p2_affine PK[8],
                                                       size_t pk_grpchk,
                                                       const blst_p1_affine *signature,
                                                       size_t sig_grpchk,
                                                       const void *const msg[8],
                                                       const size_t msg_len[8],
                                                       const void *const aug[8],
                                                       const size_t aug_len[8]);

BLST_ERROR pairing_chk_n_mul_n_aggr_pk_in_g2_batch8_vec(blst_pairing *ctx,
                                                             const blst_p2_affine PK[8],
                                                             size_t pk_grpchk,
                                                             const blst_p1_affine *signature,
                                                             size_t sig_grpchk,
                                                             const byte *const scalars[8],
                                                             const size_t scalar_nbits[8],
                                                             const void *const msg[8],
                                                             const size_t msg_len[8],
                                                             const void *const aug[8],
                                                             const size_t aug_len[8]);

int pairing_finalverify_vec(const blst_pairing *ctx, const vec384fp12 GTsig);

BLST_ERROR core_verify_pk_in_g1_vec(const blst_p1_affine *pk,
                                    const blst_p2_affine *signature,
                                    int hash_or_encode,
                                    const void *msg, size_t msg_len,
                                    const void *DST, size_t DST_len,
                                    const void *aug, size_t aug_len);
BLST_ERROR core_verify_pk_in_g1_v2(const blst_p1_affine *pk,
                                   const blst_p2_affine *signature,
                                   int hash_or_encode,
                                   const void *msg, size_t msg_len,
                                   const void *DST, size_t DST_len,
                                   const void *aug, size_t aug_len);

// ----------------------------------------------------------------------------
// p := 0x1a0111ea397fe69a4b1ba7b6434bacd764774b84f38512bf6730d2a0f6b0f6241eabfffeb153ffffb9feffffffffaaab;

// prime p of the base field
static uint64_t P48[NWORDS] = {
    0xFFFFFFFFAAABULL,
    0xB153FFFFB9FEULL,
    0xF6241EABFFFEULL,
    0x6730D2A0F6B0ULL,
    0x4B84F38512BFULL,
    0x434BACD76477ULL,
    0xE69A4B1BA7B6ULL,
    0x1A0111EA397FULL,
};
// 2p
static uint64_t dp48[NWORDS] = {0xffffffff5556ULL, 0x62a7ffff73fdULL, 0xec483d57fffdULL, 0xce61a541ed61ULL, 0x9709e70a257eULL, 0x869759aec8eeULL, 0xcd3496374f6cULL, 0x340223d472ffULL};
// 3p
static uint64_t tp48[NWORDS] = {0xffffffff0001ULL, 0x13fbffff2dfcULL, 0xe26c5c03fffcULL, 0x359277e2e412ULL, 0xe28eda8f383eULL, 0xc9e306862d65ULL, 0xb3cee152f722ULL, 0x4e0335beac7fULL};

// R = 2^384 mod p
#define ONE_MONT_P_R48                                                        \
  0x00000002FFFDULL, 0xC40C00027609ULL, 0x58BAEBF4000BULL, 0x5F48985753C7ULL, \
      0x585370525745ULL, 0xA256EC6D77CEULL, 0xE4935C071A97ULL, 0x15F65EC3FA80ULL

// w = -1/p: constant in Montgomery reduction
#define MONT_W_R48 0xFFFCFFFCFFFDULL

// ----------------------------------------------------------------------------
// prototypes: Fp single-length operations

// ----------------------------------------------------------------------------
// prototypes: Fp double-length operations

#define mul_fpx2_8x1w mul_fpx2_8x1w_v2
#define mul_fpx2_4x2w mul_fpx2_4x2w_v1

// ----------------------------------------------------------------------------
// prototypes: Fp4 operations

void sqr_fp4_2x2x2x1w_v1(fp4_2x2x2x1w r, const fp4_2x2x2x1w a);
void sqr_fp4_1x2x2x2w_v1(fp4_1x2x2x2w r, const fp4_1x2x2x2w a);

// ----------------------------------------------------------------------------
// prototypes: Fp6 operations

void mul_fp6x2_2x2x2x1w(fp2x2_4x2x1w r01, fp2x2_4x2x1w r2, const fp2_4x2x1w ab0, const fp2_4x2x1w ab1, const fp2_4x2x1w ab2);
void mul_fp6x2_1x2x2x2w(fp2x2_2x2x2w r01, fp2x2_2x2x2w r2, const fp2_2x2x2w ab0, const fp2_2x2x2w ab1, const fp2_2x2x2w ab2);

// ----------------------------------------------------------------------------
// prototypes: Fp12 and line operations

void cyclotomic_sqr_fp12_vec_v1(fp4_1x2x2x2w ra, fp4_2x2x2x1w rbc,
                                const fp4_1x2x2x2w a, const fp4_2x2x2x1w bc);
void cyclotomic_sqr_fp12_vec_v2(fp4_1x2x2x2w ra, fp4_2x2x2x1w rbc,
                                const fp4_1x2x2x2w a, const fp4_2x2x2x1w bc);
void mul_fp12_vec_v1(fp2_4x2x1w r01, fp2_4x2x1w r2,
                     const fp2_8x1x1w ab0, const fp2_8x1x1w ab1,
                     const fp2_8x1x1w ab2);
void mul_fp12_vec_v2(fp2_4x2x1w r01, fp2_2x2x2w r2,
                     const fp2_8x1x1w ab0, const fp2_8x1x1w ab1,
                     const fp2_8x1x1w ab2);
void mul_fp12_vec_v3(fp2_2x2x2w r001, fp2_2x2x2w r101, fp2_2x2x2w r2,
                     const fp2_4x2x1w ab0, const fp2_4x2x1w ab1,
                     const fp2_4x2x1w ab2);
void mul_fp12_vec_v4(fp2_4x2x1w r0, fp2_2x2x2w r101, fp2_2x2x2w r12,
                     const fp2_4x2x1w ab0, const fp2_4x2x1w ab1,
                     const fp2_4x2x1w ab2);

void mul_by_xy00z0_fp12_vec_v1(fp2_4x2x1w r0, fp2_2x2x2w r1,
                               const fp2_4x2x1w a01, const fp2_4x2x1w a2,
                               const fp2_4x2x1w b01, const fp2_4x2x1w b4);
void mul_by_xy00z0_fp12_vec_v2(fp2_4x2x1w r0, fp2_2x2x2w r1,
                               const fp2_8x1x1w a, const fp2_8x1x1w b);
void mul_by_xy00z0_fp12_2x(fp2_4x2x1w r0[2], fp2_2x2x2w r1[2],
                           const fp2_4x2x1w a01[2], const fp2_4x2x1w a2[2],
                           const fp2_4x2x1w b01[2], const fp2_4x2x1w b4[2]);

void sqr_fp12_vec_v1(fp2_4x2x1w r0, fp2_4x2x1w r1,
                     const fp2_4x2x1w a0, const fp2_4x2x1w a1);
void asax6_fp_8x1w(fp_8x1w r, const fp_8x1w a, const fp_8x1w b);
void assx6_fp_8x1w(fp_8x1w r, const fp_8x1w a, const fp_8x1w b);
void add_fpx2_4x2w(fp_4x2w r, const fp_4x2w a, const fp_4x2w b);
void asx2_fpx2_4x2w(fpx2_4x2w r, const fpx2_4x2w a, const fpx2_4x2w b);

void line_dbl_vec_v1(fp2_2x2x2w l0Y3, fp2_2x2x2w l1, fp2_2x2x2w l2,
                     fp2_2x2x2w X3, fp2_2x2x2w Z3,
                     const fp2_2x2x2w X1Y1, const fp2_2x2x2w Z1);
void line_dbl_vec_v2(fp2_4x2x1w l0, fp2_4x2x1w l12,
                     fp2_4x2x1w X3, fp2_4x2x1w Y3, fp2_4x2x1w Z3,
                     const fp2_4x2x1w X1Y1Z1);

void line_add_vec_v1(fp2_2x2x2w l0Y3, fp2_2x2x2w l1,
                     fp2_2x2x2w X3, fp2_2x2x2w Z3,
                     const fp2_2x2x2w X1Y1, const fp2_2x2x2w Z1Y2,
                     const fp2_2x2x2w X2);

void line_by_Px2_4x2x1w(fp2_4x2x1w r, const fp2_4x2x1w a, const fp2_4x2x1w Px2);
void line_by_Px2_2x2x2w(fp2_2x2x2w r, const fp2_2x2x2w a, const fp2_2x2x2w Px2);
void line_add_2x(vec384fp6 line[2], POINTonE23 T[2], const POINTonE23 R[2],
                 const POINTonE23_affine Q[2]);
void line_dbl_2x(vec384fp6 line[2], POINTonE23 T[2], const POINTonE23 Q[2]);
void sqr_fp12_2x(vec384fp12 ret[2], const vec384fp12 a[2]);
void redc_fp2x2_4x2x1w(fp2_4x2x1w r, const fp2x2_4x2x1w a);
void line_dbl_vector(vec384fp6 line, POINTonE23 *T, const POINTonE23 *Q);
void line_add_vector(vec384fp6 line, POINTonE23 *T, const POINTonE23 *R,
                     const POINTonE23_affine *Q);
void line_dbl_4x(vec384fp6 line[4], POINTonE23 T[4], const POINTonE23 Q[4]);
void line_add_4x(vec384fp6 line[4], POINTonE23 T[4], const POINTonE23 R[4],
                 const POINTonE23_affine Q[4]);
void line_dbl_8x(vec384fp6 line[8], POINTonE23 T[8], const POINTonE23 Q[8]);
void line_add_8x(vec384fp6 line[8], POINTonE23 T[8], const POINTonE23 R[8],
                 const POINTonE23_affine Q[8]);
void miller_loop_n_vec(vec384fp12 ret, const POINTonE23_affine Q[],
                       const POINTonE13_affine P[], size_t n);
void miller_loop_mav_scheduled_vec(vec384fp12 ret, const POINTonE23_affine Q[],
                                   const POINTonE13_affine P[], size_t n);
void miller_loop_2x(vec384fp12 ret, const POINTonE23_affine Q[2],
                    const POINTonE13_affine P[2]);
void miller_loop_2x_unmerged(vec384fp12 ret[2], const POINTonE23_affine Q[2],
                             const POINTonE13_affine P[2]);
void miller_loop_batch2xn_vec(vec384fp12 ret, const POINTonE23_affine Q[],
                              const POINTonE13_affine P[], size_t groups);
void miller_loop_n_4x(vec384fp12 ret, const POINTonE23_affine Q[4],
                      const POINTonE13_affine P[4]);
void miller_loop_batch4xn_vec(vec384fp12 ret, const POINTonE23_affine Q[],
                              const POINTonE13_affine P[], size_t groups);
void miller_loop_4xn_4x_padded(vec384fp12 ret, const POINTonE23_affine Q[],
                               const POINTonE13_affine P[], size_t n);
void miller_loop_n_8x(vec384fp12 ret, const POINTonE23_affine Q[8],
                      const POINTonE13_affine P[8]);
void miller_loop_8xn_8x(vec384fp12 ret, const POINTonE23_affine Q[],
                        const POINTonE13_affine P[], size_t n);
void miller_loop_8xn_8x_padded(vec384fp12 ret, const POINTonE23_affine Q[],
                               const POINTonE13_affine P[], size_t n);
void bench_hash_to_field2_8x(vec384 u[8][2],
                             const unsigned char *const msg[8], const size_t msg_len[8],
                             const unsigned char *DST, size_t DST_len,
                             const unsigned char *const aug[8], const size_t aug_len[8]);
void bench_hash_to_field4_8x(vec384x u0[8], vec384x u1[8],
                             const unsigned char *const msg[8], const size_t msg_len[8],
                             const unsigned char *DST, size_t DST_len,
                             const unsigned char *const aug[8], const size_t aug_len[8]);
void bench_expand_message_xmd_8x(size_t len_in_bytes, unsigned char out[8][len_in_bytes],
                                 const unsigned char *const aug[8], const size_t aug_len[8],
                                 const unsigned char *const msg[8], const size_t msg_len[8],
                                 const unsigned char *DST, size_t DST_len);
void fp2_adlr_8x1(fp2_8x1x1w *r, const fp2_8x1x1w *a, const fp2_8x1x1w *b);
void fp2_mul_8x1(fp2_8x1x1w r, const fp2_8x1x1w a, const fp2_8x1x1w b);
void fp2_sqr_8x1(fp2_8x1x1w r, const fp2_8x1x1w a);
void fp12_mul_8x1(blst_fp12 *ret, const blst_fp12 *a, const blst_fp12 *b);
void fp12_sqr_8x1(blst_fp12 *ret, const blst_fp12 *a);
void fp12_sqr_4x(blst_fp12 ret[4], const blst_fp12 a[4]);
void fp12_mul_by_line_2x(blst_fp12 ret[2], const blst_fp12 a[2],
                         const vec384fp6 line[2]);
void fp12_mul_by_line_4x(blst_fp12 ret[4], const blst_fp12 a[4],
                         const vec384fp6 line[4]);
void fp12_mul_by_line_8x(blst_fp12 ret[8], const blst_fp12 a[8],
                         const vec384fp6 line[8]);
uint8_t blst_fp_sqrt_4x(blst_fp ret[4], const blst_fp a[4]);
uint8_t blst_fp_sqrt_8x(blst_fp ret[8], const blst_fp a[8]);
void fp6_sqr_8x1(blst_fp6 *ret, const blst_fp6 *a);
void miller_loop_vec(vec384fp12 ret, const POINTonE23_affine Q[],
                     const POINTonE13_affine P[], size_t n);
void final_exp_vec(vec384fp12 ret, const vec384fp12 f);

// ----------------------------------------------------------------------------
// vector transformation

#include "fp_avx_shuffle.h"

// ----------------------------------------------------------------------------
// utils

#include "fp_avx_utils.h"

// ----------------------------------------------------------------------------

typedef __UINTPTR_TYPE__ uptr_t;

static inline void le_bytes_from_limbs(unsigned char *out, const limb_t *in,
                                       size_t n)
{
  const union
  {
    long one;
    char little;
  } is_endian = {1};
  limb_t limb;
  size_t i, j, r;

  if ((uptr_t)out == (uptr_t)in && is_endian.little)
    return;

  r = n % sizeof(limb_t);
  n /= sizeof(limb_t);

  for (i = 0; i < n; i++)
  {
    for (limb = in[i], j = 0; j < sizeof(limb_t); j++, limb >>= 8)
      *out++ = (unsigned char)limb;
  }
  if (r)
  {
    for (limb = in[i], j = 0; j < r; j++, limb >>= 8)
      *out++ = (unsigned char)limb;
  }
}
static inline void limbs_from_le_bytes(limb_t *restrict ret,
                                       const unsigned char *in, size_t n)
{
  limb_t limb = 0;

  while (n--)
  {
    limb <<= 8;
    limb |= in[n];
    /*
     * 'if (n % sizeof(limb_t) == 0)' is omitted because it's cheaper
     * to perform redundant stores than to pay penalty for
     * mispredicted branch. Besides, some compilers unroll the
     * loop and remove redundant stores to 'restrict'-ed storage...
     */
    ret[n / sizeof(limb_t)] = limb;
  }
}

extern uint64_t div_3_limbs(uint64_t div_top[2], uint64_t d_lo, uint64_t d_hi);
extern uint64_t quot_rem_128(limb_t *quot_rem, const limb_t *divisor, limb_t quotient);
extern limb_t quot_rem_64(limb_t *quot_rem, const limb_t *divisor, limb_t quotient);
static void div_by_zz(limb_t val[])
{
  static const uint64_t zz[2] = {TO_LIMB_T(0x0000000100000000ULL),
                                 TO_LIMB_T(0xac45a4010001a402ULL)};
  int loop, zz_len = sizeof(zz) / sizeof(zz[0]);
  uint64_t d_lo, d_hi;
  uint64_t q = 0;

  d_lo = zz[zz_len - 2];
  d_hi = zz[zz_len - 1];

  for (loop = zz_len, zz_len--; loop--;)
  {
    q = div_3_limbs(val + loop + zz_len, d_lo, d_hi);
    (void)quot_rem_128(val + loop, zz, q);
  }
  /* remainder is in low half of val[], quotient is in high */
}

/*
 * Divide 128-bit |val| by z yielding 64-bit quotient and remainder in place.
 */
static void div_by_z(limb_t val[])
{
  static const limb_t z[] = {TO_LIMB_T(0xd201000000010000)};
  size_t loop, z_len = sizeof(z) / sizeof(z[0]);
  limb_t d_lo, d_hi;

  d_lo = (sizeof(z) == sizeof(limb_t)) ? 0 : z[z_len - 2];
  d_hi = z[z_len - 1];
  for (loop = z_len, z_len--; loop--;)
  {
    limb_t q = div_3_limbs(val + loop + z_len, d_lo, d_hi);
    (void)quot_rem_64(val + loop, z, q);
  }
  /* remainder is in low half of val[], quotient is in high */
}

static void dump_mem(const uint8_t *a, int len)
{
  int i;
  printf("------dump start-----\n");
  for (i = 0; i < len; i++)
    printf("%02X", a[i]);
  printf("\n------dump end-----\n");
}

void print_e1_2x2w(pointe1_2x2w *r);
void print_e2_2x2x2w(pointe2_2x2x2w *r);
void print_4x2x1w(fp2_4x2x1w *r, int n);
void print_2x2w(fp_2x2w *r);
void print_8x1w(fp_8x1w *r, int n);
void print_fp2_2x2x2(fp2_2x2x2w r);

void mul_fp2_2x2x2w(fp2_2x2x2w r, const fp2_2x2x2w a, const fp2_2x2x2w b);
void sa_fp2_2x2x2w(fp2_2x2x2w r, const fp2_2x2x2w a, const fp2_2x2x2w b);
void as_fp2_2x2x2w(fp2_2x2x2w r, const fp2_2x2x2w a, const fp2_2x2x2w b);
void add_fp2_2x2x2w(fp2_2x2x2w r, const fp2_2x2x2w a, const fp2_2x2x2w b);
void adlr_fp2_2x2x2w(fp2_2x2x2w r, const fp2_2x2x2w a, const fp2_2x2x2w b);
void sub_fp2_2x2x2w(fp2_2x2x2w r, const fp2_2x2x2w a, const fp2_2x2x2w b);
void sblr_fp2_2x2x2w(fp2_2x2x2w r, const fp2_2x2x2w a, const fp2_2x2x2w b);
void sqr_fp2_2x2x2w(fp2_2x2x2w r, const fp2_2x2x2w a);
void mul_fpx2_4x2w_v1(fpx2_4x2w r, const fp_4x2w a, const fp_4x2w b);
void redc_fpx2_4x2w(fp_4x2w r, const fpx2_4x2w a);
void mul_fp2_1x4x2w(fp2_1x4x2w r, const fp2_1x4x2w a, const fp2_1x4x2w b);

void sqr_fp2_4x2x1w(fp2x2_4x2x1w r, const fp2_4x2x1w a);
void mul_fp2_4x2x1w(fp2_4x2x1w r, const fp2_4x2x1w a, const fp2_4x2x1w b);
void mulnr_fp2_4x2x1w(fp2_4x2x1w r, const fp2_4x2x1w a, const fp2_4x2x1w b);
void add_fp2_4x2x1w(fp2_4x2x1w r, const fp2_4x2x1w a, const fp2_4x2x1w b);
void sub_fp2_4x2x1w(fp2_4x2x1w r, const fp2_4x2x1w a, const fp2_4x2x1w b);
void adlr_fp2_4x2x1w(fp2_4x2x1w r, const fp2_4x2x1w a, const fp2_4x2x1w b);
void sblr_fp2_4x2x1w(fp2_4x2x1w r, const fp2_4x2x1w a, const fp2_4x2x1w b);
void aaas_fp2_4x2x1w(fp2_4x2x1w r, const fp2_4x2x1w a, const fp2_4x2x1w b);
void aass_fp2_4x2x1w(fp2_4x2x1w r, const fp2_4x2x1w a, const fp2_4x2x1w b);
void saas_fp2_4x2x1w(fp2_4x2x1w r, const fp2_4x2x1w a, const fp2_4x2x1w b);
void asaa_fp2_4x2x1w(fp2_4x2x1w r, const fp2_4x2x1w a, const fp2_4x2x1w b);
void ssaa_fp2_4x2x1w(fp2_4x2x1w r, const fp2_4x2x1w a, const fp2_4x2x1w b);
void mul_fp2x2_4x2x1w(fp2x2_4x2x1w r, const fp2_4x2x1w a, const fp2_4x2x1w b);
void add_fp2x2_4x2x1w(fp2x2_4x2x1w r, const fp2x2_4x2x1w a, const fp2x2_4x2x1w b);
void sub_fp2x2_4x2x1w(fp2x2_4x2x1w r, const fp2x2_4x2x1w a, const fp2x2_4x2x1w b);
void mul_by_u_plus_1_fp2_4x2x1w(fp2_4x2x1w r, const fp2_4x2x1w a);
void mul_by_u_plus_1_fp2x2_4x2x1w(fp2x2_4x2x1w r, const fp2x2_4x2x1w a);

void add_fp_4x2w(fp_4x2w r, const fp_4x2w a, const fp_4x2w b);
void adlr_fp_4x2w(fp_4x2w r, const fp_4x2w a, const fp_4x2w b);
void sub_fp_4x2w(fp_4x2w r, const fp_4x2w a, const fp_4x2w b);
void sblr_fp_4x2w(fp_4x2w r, const fp_4x2w a, const fp_4x2w b);
void s2p_fp_4x2w(fp_4x2w r, const fp_4x2w a, const fp_4x2w b);
void s3p_fp_4x2w(fp_4x2w r, const fp_4x2w a, const fp_4x2w b);
void mul_fp_4x2w(fp_4x2w r, const fp_4x2w a, const fp_4x2w b);
void mul_fp_4x2w_lr(fp_4x2w r, const fp_4x2w a, const fp_4x2w b);
void sqr_fp_4x2w(fp_4x2w r, const fp_4x2w a);
void sqr_fp_4x2w_lr(fp_4x2w r, const fp_4x2w a);
void aaas_fp_2x2x2w(fp_4x2w r, const fp_4x2w a, const fp_4x2w b);
void asaa_fp_2x2x2w(fp_4x2w r, const fp_4x2w a, const fp_4x2w b);
void saas_fp_2x2x2w(fp_4x2w r, const fp_4x2w a, const fp_4x2w b);
void asaac_fp_2x2x2w(fp_4x2w r, const fp_4x2w a, const fp_4x2w b);
void saasc_fp_2x2x2w(fp_4x2w r, const fp_4x2w a, const fp_4x2w b);

void add_fp_2x2w(fp_2x2w r, const fp_2x2w a, const fp_2x2w b);
void adlr_fp_2x2w(fp_2x2w r, const fp_2x2w a, const fp_2x2w b);
void sub_fp_2x2w(fp_2x2w r, const fp_2x2w a, const fp_2x2w b);
void sblr_fp_2x2w(fp_2x2w r, const fp_2x2w a, const fp_2x2w b);
void s2p_fp_2x2w(fp_2x2w r, const fp_2x2w a, const fp_2x2w b);
void s3p_fp_2x2w(fp_2x2w r, const fp_2x2w a, const fp_2x2w b);
void neg2p_fp_2x2w(fp_2x2w r, const fp_2x2w a);
void mul_fp_2x2w(fp_2x2w r, const fp_2x2w a, const fp_2x2w b);
void sqr_fp_2x2w(fp_2x2w r, const fp_2x2w a);
void as_fp_2x2w(fp_2x2w r, const fp_2x2w a, const fp_2x2w b);
void sa_fp_2x2w(fp_2x2w r, const fp_2x2w a, const fp_2x2w b);

void add_fp_8x1w(fp_8x1w r, const fp_8x1w a, const fp_8x1w b);
void sub_fp_8x1w(fp_8x1w r, const fp_8x1w a, const fp_8x1w b);
void adlr_fp_8x1w(fp_8x1w r, const fp_8x1w a, const fp_8x1w b);
void sblr_fp_8x1w(fp_8x1w r, const fp_8x1w a, const fp_8x1w b);
void s2p_fp_8x1w(fp_8x1w r, const fp_8x1w a, const fp_8x1w b);
void sa_fp_8x1w(fp_8x1w r, const fp_8x1w a, const fp_8x1w b);
void mul_fp_8x1w(fp_8x1w r, const fp_8x1w a, const fp_8x1w b);
void sqr_fp_8x1w(fp_8x1w r, const fp_8x1w a);
void mul_fpx2_8x1w_v2(fpx2_8x1w r, const fp_8x1w a, const fp_8x1w b);
void redc_fpx2_8x1w(fp_8x1w r, const fpx2_8x1w a);

void add_fp2x2_8x1x1w(fp2x2_8x1x1w r, const fp2x2_8x1x1w a, const fp2x2_8x1x1w b);
void sub_fp2x2_8x1x1w(fp2x2_8x1x1w r, const fp2x2_8x1x1w a, const fp2x2_8x1x1w b);
void asx4_fp2x2_8x1x1w(fp2x2_8x1x1w r, const fp2x2_8x1x1w a, const fp2x2_8x1x1w b);
void mul_by_u_plus_1_fp2x2_8x1x1w(fp2x2_8x1x1w r, const fp2x2_8x1x1w a);
void mul_fp2x2_8x1x1w(fp2x2_8x1x1w r, const fp2_8x1x1w a, const fp2_8x1x1w b);

void carryp_mpi52(uint64_t *a);
void conv_64to52_mpi(uint64_t *r, const uint64_t *a, int rlen, int alen);
void conv_52to64_mpi(uint64_t *r, const uint64_t *a, int rlen, int alen);

void mul_fp_8x1w_sos(fp_8x1w r, const fp_8x1w a, const fp_8x1w b);

static inline void conv_mont48_to_active_mpi(uint64_t *r, const uint64_t *a)
{
  for (int i = 0; i < NWORDS; i++)
    r[i] = a[i];
}

static inline void conv_u64_mont48_to_active_mpi(uint64_t *r, const uint64_t *a)
{
  uint64_t a48[NWORDS];

  conv_64to48_mpi(a48, a, NWORDS, SWORDS);
  conv_mont48_to_active_mpi(r, a48);
}

static inline void conv_active_to_mont48_mpi(uint64_t *r, const uint64_t *a)
{
  for (int i = 0; i < NWORDS; i++)
    r[i] = a[i];
}

static inline void conv_active_to_u64_mont48_mpi(uint64_t *r, const uint64_t *a)
{
  uint64_t r48[NWORDS];

  conv_active_to_mont48_mpi(r48, a);
  conv_48to64_mpi(r, r48, SWORDS, NWORDS);
}


#endif
