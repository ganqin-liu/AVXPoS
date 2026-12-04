#ifndef AVXPOS4_POINT1_H
#define AVXPOS4_POINT1_H
#include "avxpos4_point8.h"

/* Exactly ONE useful point. R52 Montgomery R=2^416, normalized digits
 * <2^52, each coordinate component in [0,2p). Jacobian a=0 curves:
 * x=X/Z^2,y=Y/Z^3. Any X/Y with Z=0 modulo p represents infinity.
 * G1 XMM: xy[limb][Y,X], zz[limb][Z,Z].
 * G2 YMM: xy[limb][Y.re,Y.im,X.re,X.im], zz duplicates the Fp2 Z.
 * Quad schedules compute four Fp/Fp2 operations of this SAME point in
 * YMM/ZMM, then narrow dependency tails. Fused schedules pair two operations.
 * The two Z copies must agree modulo p, not necessarily as integers.
 * Complete ADD/DBL accept all on-curve points, including torsion. Unequal
 * ADD requires distinct finite points; inverses and infinity are allowed.
 * Exact aliases out==a/out==b/a==b supported, no partial overlap.
 * uint64 alignment only. No CPU, range, curve or subgroup validation.
 * Formulas do NOT apply to the nonzero-a SWU isogenous curve.
 */
enum avxpos4_point1_layout { AVXPOS4_P1_PACKED=1, AVXPOS4_P1_FUSED=2 };
typedef struct {
    const char *name,*coordinates,*operation,*formula,*schedule;
    unsigned group,layout,words;
    avxpos4_fn run;
} avxpos4_point1_kernel;
extern const avxpos4_point1_kernel avxpos4_point1_kernels[];
extern const size_t avxpos4_point1_kernel_count;

/* Field profiles: G1 two/four Fp XMM/YMM, G2 two/four Fp2 YMM/ZMM,
 * or a lone Fp2 XMM.
 * words/(8*group) is the number of field operations, NOT point instances.
 * M/SOP component inputs <256p; S component inputs <16p; output <2p.
 * Normalized digits and exact aliases required/supported as above.
 */
typedef struct {
    const char *name;
    unsigned group,layout,words;
    avxpos4_fn mul,sqr;
    avxpos4_sop_fn sop;
} avxpos4_point1_field;
extern const avxpos4_point1_field avxpos4_point1_fields[];
extern const size_t avxpos4_point1_field_count;

typedef struct { uint64_t xy[16],zz[16]; } avxpos4_g1_jac1;
typedef struct { uint64_t xy[32],zz[32]; } avxpos4_g2_jac1;
const avxpos4_point1_kernel *avxpos4_point1_select(unsigned group,
    const char *coordinates,const char *operation);
#define AVXPOS4_POINT1_DECLARE(g) \
void avxpos4_g##g##_jac1_add(avxpos4_g##g##_jac1 *,const avxpos4_g##g##_jac1 *,const avxpos4_g##g##_jac1 *); \
void avxpos4_g##g##_jac1_double(avxpos4_g##g##_jac1 *,const avxpos4_g##g##_jac1 *); \
void avxpos4_g##g##_jac1_add_unequal(avxpos4_g##g##_jac1 *,const avxpos4_g##g##_jac1 *,const avxpos4_g##g##_jac1 *);
AVXPOS4_POINT1_DECLARE(1)
AVXPOS4_POINT1_DECLARE(2)
#undef AVXPOS4_POINT1_DECLARE

/* Exactly one R384 point: [X,Y,Z][component][6 words], canonical
 * residues. Export accepts native [0,2p) and emits canonical R384.
 * Coordinate-preserving transport; no affine normalization/inversion.
 * Exact alias allowed with storage for the larger representation.
 * Invalid descriptor/null pointer -> -1, output unchanged; success -> 0.
 */
int avxpos4_point1_from_mont384(uint64_t *,const uint64_t *,const avxpos4_point1_kernel *);
int avxpos4_point1_to_mont384(uint64_t *,const uint64_t *,const avxpos4_point1_kernel *);
#endif
