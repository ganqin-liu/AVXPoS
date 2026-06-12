#ifndef BATCH_AVX_H
#define BATCH_AVX_H

#include "blst.h"
#include "fp12_avx.h"

typedef blst_p1 blst_p1_2x[2];
typedef blst_p1 blst_p1_4x[4];
typedef blst_p1 blst_p1_8x[8];
typedef blst_p2 blst_p2_2x[2];
typedef blst_p2 blst_p2_4x[4];
typedef blst_p2 blst_p2_8x[8];

typedef struct
{
    fp_4x2w xy, zz;
} pointe1_2x;

typedef struct
{
    fp2_4x2x1w xy, zz;
} pointe2_2x;

typedef struct
{
    fp2_2x2x2w x;
    fp2_2x2x2w y;
    fp2_2x2x2w z;
} pointe2_2x2x2;

typedef struct
{
    fp_8x1w xy, zz;
} pointe1_4x;

typedef struct
{
    fp2_4x2x1w x;
    fp2_4x2x1w y;
    fp2_4x2x1w z;
} pointe2_4x;
typedef struct
{
    fp_8x1w x;
    fp_8x1w y;
    fp_8x1w z;
} pointe1_8x;

typedef struct
{
    fp_8x1w x;
    fp_8x1w y;
} pointe1_affine_8x;

typedef struct
{
    fp2_8x1x1w x;
    fp2_8x1x1w y;
    fp2_8x1x1w z;
} pointe2_8x;

typedef struct
{
    fp2_8x1x1w x;
    fp2_8x1x1w y;
} pointe2_affine_8x;
void blstp1_8x_to_vec8x(pointe1_8x *r, const blst_p1_8x *in);
void vec8x_to_blstp1_8x(blst_p1_8x *out, const pointe1_8x *in);
void vec8x1_to_p1_4x(blst_p1_4x *out, const fp_8x1w xy, const fp_8x1w zz);
void p1_4x_to_vec8x1(fp_8x1w xy, fp_8x1w zz, const blst_p1_4x *in);
void vec4x2_to_p1_2x(blst_p1_2x *out, const fp_4x2w xy, const fp_4x2w zz);
void p1_2x_to_vec4x2(fp_4x2w xy, fp_4x2w zz, const blst_p1_2x *in);
void blstp1_affines_to_proj_vec8x_n(pointe1_8x *r, const blst_p1_affine *in, size_t n);
void blstp1_affines_to_vec8x_n(pointe1_affine_8x *r, const blst_p1_affine *in, size_t n);
void pointe1_8x_lane_to_2x2w(pointe1_2x2w *out, const pointe1_8x *in, int lane);
void pointe1_8x_reduce_421_to_p1(blst_p1 *out, const pointe1_8x *in);
void pointe1_add_2x(pointe1_2x *r, const pointe1_2x *p1, const pointe1_2x *p2);
void pointe1_double_2x(pointe1_2x *r, const pointe1_2x *p);
void pointe1_dadd_2x(pointe1_2x *r, const pointe1_2x *p1, const pointe1_2x *p2);
void pointe1_2x_mult_w5(pointe1_2x *out, const pointe1_2x *in,
                        const byte *scalars[2], size_t bits);
void pointe1_dadd_4x(pointe1_4x *r, const pointe1_4x *p1, const pointe1_4x *p2);
void pointe1_add_4x(pointe1_4x *r, const pointe1_4x *p1, const pointe1_4x *p2);
void pointe1_double_4x(pointe1_4x *r, const pointe1_4x *p);
void pointe1_4x_mult_w5(pointe1_4x *out, const pointe1_4x *in,
                        const byte *scalars[4], size_t bits);
bool_t groupcheck_g1_4x(const blst_p1 in[4], uint8_t out_mask[4]);
void blstp2_8x_to_vec8x(pointe2_8x *r, const blst_p2_8x *in);
void vec8x_to_blstp2_8x(blst_p2_8x *out, const pointe2_8x *in);
void vec4x2x1_to_p2_4x(blst_p2_4x *out, const fp2_4x2x1w x, const fp2_4x2x1w y, const fp2_4x2x1w z);
void p2_4x_to_vec4x2x1(fp2_4x2x1w x, fp2_4x2x1w y, fp2_4x2x1w z, const blst_p2_4x *in);
void vec4x2x1_to_p2_2x(blst_p2_2x *out, const fp2_4x2x1w xy, const fp2_4x2x1w zz);
void p2_2x_to_vec4x2x1(fp2_4x2x1w xy, fp2_4x2x1w zz, const blst_p2_2x *in);
void map_to_isogenous_e2_pointe2_4x(pointe2_4x *out, const vec384x u[4]);
void map_to_isogenous_e2_pair_pointe2_4x(pointe2_4x *out0, pointe2_4x *out1,
                                         const vec384x u0[4], const vec384x u1[4]);
void isogeny_map_to_e2_pointe2_4x(pointe2_4x *out, const pointe2_4x *in);
void isogeny_map_to_e2_pointe2_2x(pointe2_2x2x2 *out, const blst_p2 in[2]);
void blstp2_affines_to_proj_vec8x_n(pointe2_8x *r, const blst_p2_affine *in, size_t n);
void blstp2_affines_to_vec8x_n(pointe2_affine_8x *r, const blst_p2_affine *in, size_t n);
void pointe2_8x_lane_to_2x2x2w(pointe2_2x2x2w *out, const pointe2_8x *in, int lane);
void pointe2_8x_reduce_421_to_p2(blst_p2 *out, const pointe2_8x *in);
void pointe2_dadd_4x(pointe2_4x *r, const pointe2_4x *p1, const pointe2_4x *p2);
void pointe2_dadd_a4_4x(pointe2_4x *r, const pointe2_4x *p1, const pointe2_4x *p2,
                        const fp2_4x2x1w a4);
void pointe2_add_4x(pointe2_4x *r, const pointe2_4x *p1, const pointe2_4x *p2);
void pointe2_double_4x(pointe2_4x *r, const pointe2_4x *p);
void pointe2_4x_mult_w5(pointe2_4x *out, const pointe2_4x *in,
                        const byte *scalars[4], size_t bits);
void clear_cofactor_g2_pointe2_4x(pointe2_4x *out, const pointe2_4x *in);
bool_t groupcheck_g2_4x(const blst_p2 in[4], uint8_t out_mask[4]);
void pointe2_dadd_2x(pointe2_2x *r, const pointe2_2x *p1, const pointe2_2x *p2);
void pointe2_add_2x(pointe2_2x *r, const pointe2_2x *p1, const pointe2_2x *p2);
void pointe2_double_2x(pointe2_2x *r, const pointe2_2x *p);
void pointe2_2x_mult_w5(pointe2_2x *out, const pointe2_2x *in,
                        const byte *scalars[2], size_t bits);
void clear_cofactor_g2_pointe2_2x(pointe2_2x *out, const pointe2_2x *in);
bool_t groupcheck_g2_2x(const blst_p2 in[2], uint8_t out_mask[2]);
void map_to_isogenous_e2_pointe2_v8x(pointe2_8x *out, const vec384x u[8]);
void map_to_isogenous_e2_pair_pointe2_v8x(pointe2_8x *out0, pointe2_8x *out1,
                                          const vec384x u0[8], const vec384x u1[8]);
void map_to_isogenous_e2_pointe2_v8x_fp2(pointe2_8x *out, const fp2_8x1x1w u);
void map_to_isogenous_e2_pair_pointe2_v8x_fp2(pointe2_8x *out0, pointe2_8x *out1,
                                              const fp2_8x1x1w u0, const fp2_8x1x1w u1);
void pointe2_v8x_dadd(pointe2_8x *out, const pointe2_8x *p1, const pointe2_8x *p2);
void pointe2_v8x_dadd_affine(pointe2_8x *out, const pointe2_8x *p1, const pointe2_affine_8x *p2);
void pointe2_v8x_dadd_a4(pointe2_8x *out, const pointe2_8x *p1, const pointe2_8x *p2,
                         const fp2_8x1x1w a4);
void pointe2_v8x_add(pointe2_8x *out, const pointe2_8x *p1, const pointe2_8x *p2);
void pointe2_v8x_double(pointe2_8x *p3, const pointe2_8x *p1);
void pointe2_v8x_times_minus_z(pointe2_8x *out, const pointe2_8x *in);
void pointe2_v8x_psi(pointe2_8x *out, const pointe2_8x *in);
void pointe2_v8x_neg_y(pointe2_8x *out, const pointe2_8x *in);
void isogeny_map_to_e2_pointe2_v8x(pointe2_8x *out, const pointe2_8x *in);
__mmask8 pointe2_v8x_is_inf_mask(const pointe2_8x *p);
__mmask8 pointe2_v8x_eq_proj_mask(const pointe2_8x *a, const pointe2_8x *b);
__mmask8 pointe2_v8x_oncurve_mask(const pointe2_8x *p);
__mmask8 subgroup_test_g2_pointe2_v8x(const pointe2_8x *in);
void clear_cofactor_g2_pointe2_v8x(pointe2_8x *out, const pointe2_8x *in);
void pointe2_v8x_mult_w5(pointe2_8x *out, const pointe2_8x *in,
                         const byte *scalars[8], size_t bits);

void pointe1_v8x_dadd(pointe1_8x *out, const pointe1_8x *p1, const pointe1_8x *p2
                      //   , const fp_8x1w *a4
);
void pointe1_v8x_dadd_a4(pointe1_8x *out, const pointe1_8x *p1, const pointe1_8x *p2,
                         const fp_8x1w a4);
void pointe1_v8x_add(pointe1_8x *out, const pointe1_8x *p1, const pointe1_8x *p2);
void pointe1_v8x_double(pointe1_8x *p3, const pointe1_8x *p1);
void pointe1_v8x_neg_y(pointe1_8x *out, const pointe1_8x *in);
void pointe1_v8x_sigma(pointe1_8x *out, const pointe1_8x *in);
void pointe1_v8x_times_minus_z(pointe1_8x *out, const pointe1_8x *in);
void map_to_isogenous_e1_pointe1_v8x(pointe1_8x *out, const vec384 u[8]);
void map_to_isogenous_e1_pair_pointe1_v8x(pointe1_8x *out0, pointe1_8x *out1,
                                          const vec384 u0[8], const vec384 u1[8]);
void isogeny_map_to_e1_pointe1_v8x(pointe1_8x *out, const pointe1_8x *in);
void clear_cofactor_g1_pointe1_v8x(pointe1_8x *out, const pointe1_8x *in);
__mmask8 pointe1_v8x_is_inf_mask(const pointe1_8x *p);
__mmask8 pointe1_v8x_eq_proj_mask(const pointe1_8x *a, const pointe1_8x *b);
__mmask8 pointe1_v8x_oncurve_mask(const pointe1_8x *p);
__mmask8 subgroup_test_g1_pointe1_v8x(const pointe1_8x *in);
bool_t groupcheck_g1_2x(const blst_p1 in[2], uint8_t out_mask[2]);
bool_t groupcheck_g1_8x(const blst_p1 in[8], uint8_t out_mask[8]);
void pointe1_v8x_mult_w5(pointe1_8x *out, const pointe1_8x *in,
                         const byte *scalars[8], size_t bits);
void pointe1_v8x_dadd_affine(pointe1_8x *out, const pointe1_8x *p1, const pointe1_affine_8x *p2);
bool_t blst_p1s_add_affine_batch8_sum_v8x(pointe1_8x *out, const blst_p1_affine *in, size_t n);
bool_t blst_p1s_add_affine_batch8_proj_v8x(blst_p1 *out, const blst_p1_affine *in, size_t n);
bool_t blst_p1s_add_affine_batch8_v8x(blst_p1_affine *out, const blst_p1_affine *in, size_t n);
bool_t blst_p1s_uncompress_batch4_v4x(blst_p1_affine *out, const byte *in, size_t n);
bool_t blst_p1s_uncompress_batch8_v8x(blst_p1_affine *out, const byte *in, size_t n);
bool_t blst_p2s_add_affine_batch8_sum_v8x(pointe2_8x *out, const blst_p2_affine *in, size_t n);
bool_t blst_p2s_add_affine_batch8_proj_v8x(blst_p2 *out, const blst_p2_affine *in, size_t n);
bool_t blst_p2s_add_affine_batch8_v8x(blst_p2_affine *out, const blst_p2_affine *in, size_t n);
bool_t blst_p2s_uncompress_batch4_v4x(blst_p2_affine *out, const byte *in, size_t n);
bool_t blst_p2s_uncompress_batch8_v8x(blst_p2_affine *out, const byte *in, size_t n);

#endif
