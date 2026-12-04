#ifndef AVXPOS4_POINT4_H
#define AVXPOS4_POINT4_H
#include "avxpos4_point8.h"

/* Four useful points, radix 52, Montgomery R=2^416. Each component has
 * eight normalized digits and lies in [0,2p). No CPU dispatch or validation.
 * VL: [coordinate][component][limb][point], four qwords per vector.
 * PACKED: G2 [coordinate][limb][point][real,imaginary], eight qwords.
 * FUSED: G1 [xy,z][limb][Y0..Y3,X0..X3], with Z duplicated in both halves.
 * FUSED is two operations on four points, not eight independent points.
 * Homogeneous: x=X/Z,y=Y/Z, infinity (0:Y:0), Y nonzero.
 * Jacobian: x=X/Z^2,y=Y/Z^3, any Z=0 with arbitrary X/Y is infinity.
 * Complete ADD/DBL support all curve points. ADD_UNEQUAL requires unequal
 * finite inputs, allowing opposite points and arbitrary infinity sentinels.
 * Exact out==a/out==b/a==b supported; no partial overlap. uint64 alignment.
 */
enum avxpos4_point4_layout { AVXPOS4_P4_VL=0, AVXPOS4_P4_PACKED=1,
                           AVXPOS4_P4_FUSED=2 };
typedef struct {
    const char *name, *coordinates, *operation, *formula, *schedule;
    unsigned group, layout, words;
    avxpos4_fn run;
} avxpos4_point4_kernel;
/* Native field helpers: M/SOP inputs <256p, S inputs <16p; every output <2p.
 * Input/output digits are normalized. SOP computes (ab+cd)/R over Fp/Fp2.
 * Exact output/input aliases and repeated inputs are supported.
 */
typedef struct {
    const char *name;
    unsigned group, layout, words;
    avxpos4_fn mul, sqr;
    avxpos4_sop_fn sop;
} avxpos4_point4_field;
extern const avxpos4_point4_kernel avxpos4_point4_kernels[];
extern const size_t avxpos4_point4_kernel_count;
extern const avxpos4_point4_field avxpos4_point4_fields[];
extern const size_t avxpos4_point4_field_count;

/* Returns the measured selection, or NULL for an unsupported combination.
 * The descriptor specifies its native state layout; choose it once per chain.
 */
const avxpos4_point4_kernel *avxpos4_point4_select(unsigned group,
    const char *coordinates, const char *operation);

/* Measured native API: G1 VL layout; G2 adjacent real/imaginary layout.
 * The homogeneous and Jacobian types deliberately have distinct semantics.
 * Fixed radix 52, no CPU or curve validation, exact aliases supported.
 */
typedef struct { uint64_t x[32],y[32],z[32]; } avxpos4_g1_4;
typedef struct { uint64_t x[64],y[64],z[64]; } avxpos4_g2_4;
typedef struct { uint64_t x[32],y[32],z[32]; } avxpos4_g1_jac4;
typedef struct { uint64_t x[64],y[64],z[64]; } avxpos4_g2_jac4;
#define AVXPOS4_POINT4_DECLARE(g) \
void avxpos4_g##g##_4_add(avxpos4_g##g##_4 *,const avxpos4_g##g##_4 *,const avxpos4_g##g##_4 *); \
void avxpos4_g##g##_4_double(avxpos4_g##g##_4 *,const avxpos4_g##g##_4 *); \
void avxpos4_g##g##_jac4_add(avxpos4_g##g##_jac4 *,const avxpos4_g##g##_jac4 *,const avxpos4_g##g##_jac4 *); \
void avxpos4_g##g##_jac4_double(avxpos4_g##g##_jac4 *,const avxpos4_g##g##_jac4 *); \
void avxpos4_g##g##_jac4_add_unequal(avxpos4_g##g##_jac4 *,const avxpos4_g##g##_jac4 *,const avxpos4_g##g##_jac4 *);
AVXPOS4_POINT4_DECLARE(1)
AVXPOS4_POINT4_DECLARE(2)
#undef AVXPOS4_POINT4_DECLARE

/* Native four-Fp canonical R384 boundary. No input validation. Inputs to
 * from are canonical R384 residues; to accepts normalized R52 [0,2p).
 * out and in do not overlap. Each function reads/writes exactly four Fp.
 */
void avxpos4_fp4_from_mont384(uint64_t out[32], const uint64_t in[4][6]);
void avxpos4_fp4_to_mont384(uint64_t out[4][6], const uint64_t in[32]);

/* Coordinate-preserving boundaries, not affine conversion. R384 input/output
 * is [point][X,Y,Z][component][6 words], exactly four points. Coordinates must
 * already use the descriptor's homogeneous/Jacobian semantics. Exact buffer
 * alias is supported; the R52 side needs descriptor.words words. Return -1
 * for NULL pointers or unsupported group/layout/word counts, without writing
 * out, otherwise 0.
 */
int avxpos4_point4_from_mont384(uint64_t *out, const uint64_t *in,
                             const avxpos4_point4_kernel *kernel);
int avxpos4_point4_to_mont384(uint64_t *out, const uint64_t *in,
                           const avxpos4_point4_kernel *kernel);
#endif
