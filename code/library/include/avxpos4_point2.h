#ifndef AVXPOS4_POINT2_H
#define AVXPOS4_POINT2_H
#include "avxpos4_point8.h"

/* Exactly two useful points, radix 52, Montgomery R=2^416. Each Fp
 * coordinate has eight normalized digits and an integer value in [0,2p).
 * VL: G1 [coordinate][limb][point], two XMM qwords per limb.
 * PACKED: G2 [coordinate][limb][point][real,imag], four YMM qwords.
 * FUSED: [xy,z][limb][Y0,Y1,X0,X1] for G1, each slot an Fp;
 *        same order with adjacent real/imaginary pairs for G2 (eight qwords).
 *        Z halves must be equal modulo p. Two products on two
 *        points occupy every lane; these are not four independent points.
 * Homogeneous x=X/Z,y=Y/Z: infinity (0:Y:0), Y nonzero.
 * Jacobian x=X/Z^2,y=Y/Z^3: arbitrary X/Y when Z=0 modulo p.
 * Complete ADD/DBL accept every on-curve input. ADD_UNEQUAL requires
 * unequal finite inputs; opposite points and arbitrary infinity are allowed.
 * Exact out==a/out==b/a==b supported, no partial overlaps. uint64 alignment.
 * No CPU dispatch, canonical-input check, on-curve check or subgroup check.
 */
enum avxpos4_point2_layout { AVXPOS4_P2_VL=0, AVXPOS4_P2_PACKED=1,
                           AVXPOS4_P2_FUSED=2 };
typedef struct {
    const char *name, *coordinates, *operation, *formula, *schedule;
    unsigned group, layout, words;
    avxpos4_fn run;
} avxpos4_point2_kernel;

/* Wide M/SOP: component input <256p; S: input <16p. Output <2p.
 * All digits are normalized; exact output/input aliases supported.
 * FUSED field profiles describe four useful field operations, arranged as
 * two operation groups on two points. words/(8*group) is the field count.
 * G2 PACKED/FUSED field slots use [limb][field][real,imag].
 */
typedef struct {
    const char *name;
    unsigned group, layout, words;
    avxpos4_fn mul, sqr;
    avxpos4_sop_fn sop;
} avxpos4_point2_field;
extern const avxpos4_point2_kernel avxpos4_point2_kernels[];
extern const size_t avxpos4_point2_kernel_count;
extern const avxpos4_point2_field avxpos4_point2_fields[];
extern const size_t avxpos4_point2_field_count;

/* Measured selection; unsupported group/coordinates/operation returns NULL.
 * Choose once per native chain. Homogeneous and Jacobian use distinct
 * coordinate semantics AND physical layouts; do not cast between them.
 */
const avxpos4_point2_kernel *avxpos4_point2_select(unsigned group,
    const char *coordinates,const char *operation);

/* Homogeneous: G1 XMM, G2 packed YMM. Jacobian: paired-product G1 YMM,
 * G2 ZMM; xy stores Y0,Y1,X0,X1 (Fp or adjacent Fp2 slots), zz duplicates
 * Z0,Z1 in both halves. All types require only uint64 alignment.
 */
typedef struct { uint64_t x[16],y[16],z[16]; } avxpos4_g1_2;
typedef struct { uint64_t x[32],y[32],z[32]; } avxpos4_g2_2;
typedef struct { uint64_t xy[32],zz[32]; } avxpos4_g1_jac2;
typedef struct { uint64_t xy[64],zz[64]; } avxpos4_g2_jac2;
#define AVXPOS4_POINT2_DECLARE(g) \
void avxpos4_g##g##_2_add(avxpos4_g##g##_2 *,const avxpos4_g##g##_2 *,const avxpos4_g##g##_2 *); \
void avxpos4_g##g##_2_double(avxpos4_g##g##_2 *,const avxpos4_g##g##_2 *); \
void avxpos4_g##g##_jac2_add(avxpos4_g##g##_jac2 *,const avxpos4_g##g##_jac2 *,const avxpos4_g##g##_jac2 *); \
void avxpos4_g##g##_jac2_double(avxpos4_g##g##_jac2 *,const avxpos4_g##g##_jac2 *); \
void avxpos4_g##g##_jac2_add_unequal(avxpos4_g##g##_jac2 *,const avxpos4_g##g##_jac2 *,const avxpos4_g##g##_jac2 *);
AVXPOS4_POINT2_DECLARE(1)
AVXPOS4_POINT2_DECLARE(2)
#undef AVXPOS4_POINT2_DECLARE

/* Native two-Fp R384 boundary. No validation. from reads canonical R384;
 * to reads normalized R52 [0,2p). Buffers disjoint, exactly two Fp values. */
void avxpos4_fp2lane_from_mont384(uint64_t out[16],const uint64_t in[2][6]);
void avxpos4_fp2lane_to_mont384(uint64_t out[2][6],const uint64_t in[16]);

/* Coordinate-preserving transport, not affine normalization. R384 layout
 * [point][X,Y,Z][component][six words], exactly two points. Coordinates
 * must already have the descriptor's homogeneous/Jacobian semantics.
 * Exact buffer alias is supported; native storage needs kernel.words.
 * Unsupported descriptor or null pointer: -1 with output unchanged.
 */
int avxpos4_point2_from_mont384(uint64_t *,const uint64_t *,const avxpos4_point2_kernel *);
int avxpos4_point2_to_mont384(uint64_t *,const uint64_t *,const avxpos4_point2_kernel *);
#endif
