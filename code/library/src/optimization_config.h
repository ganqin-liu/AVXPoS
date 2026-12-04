#ifndef AVXPOS4_OPTIMIZATION_CONFIG_H
#define AVXPOS4_OPTIMIZATION_CONFIG_H

/* Independently selectable audit candidates. Defaults follow the measured
 * R52 arithmetic selections. Pairing uses R52 arithmetic at every width,
 * with the original grouping decisions and BLST context multiplication.
 * -D overrides retain exact arithmetic/schedule controls. */
#ifndef AVXPOS4_OPT_BATCH_HASH_AFFINE
#define AVXPOS4_OPT_BATCH_HASH_AFFINE 1
#endif
/* Seven-round audit follow-up selection; scalar and R384-join controls stay
 * callable. HASH1_SWU2: 0 scalar, 1 R384 E-prime join, 2 native E-prime join.
 * Chunk normalization is confined to the final mixed RO-hash route. */
#ifndef AVXPOS4_OPT_HASH1_SWU2
#define AVXPOS4_OPT_HASH1_SWU2 2
#endif
#ifndef AVXPOS4_OPT_HASH_AFFINE_CHUNK
#define AVXPOS4_OPT_HASH_AFFINE_CHUNK 1
#endif
#ifndef AVXPOS4_OPT_SQRT_VERIFY
#define AVXPOS4_OPT_SQRT_VERIFY 1
#endif
#ifndef AVXPOS4_OPT_COFACTOR_PSI
#define AVXPOS4_OPT_COFACTOR_PSI 0
#endif
/* The legacy combined override still controls both groups unless a narrower
 * override is supplied. Defaults are selected independently per group. */
#ifndef AVXPOS4_OPT_PMUL_GATHER_G1
#ifdef AVXPOS4_OPT_PMUL_GATHER
#define AVXPOS4_OPT_PMUL_GATHER_G1 AVXPOS4_OPT_PMUL_GATHER
#else
#define AVXPOS4_OPT_PMUL_GATHER_G1 1
#endif
#endif
#ifndef AVXPOS4_OPT_PMUL_GATHER_G2
#ifdef AVXPOS4_OPT_PMUL_GATHER
#define AVXPOS4_OPT_PMUL_GATHER_G2 AVXPOS4_OPT_PMUL_GATHER
#else
#define AVXPOS4_OPT_PMUL_GATHER_G2 0
#endif
#endif

/* Four-point complete R52 sum/export: selected by the seven-round stage
 * comparison against materialized R384 products plus complete BLST sum. */
#ifndef AVXPOS4_OPT_PMUL_SUM4
#define AVXPOS4_OPT_PMUL_SUM4 1
#endif

/* Two-point complete R52 sum/export: 1.90% fewer cycles in the selected
 * 64-bit/window4/row stage, all seven paired rounds. */
#ifndef AVXPOS4_OPT_PMUL_SUM2
#define AVXPOS4_OPT_PMUL_SUM2 1
#endif

/* Front-end tail widths re-selected by measurement on the R52 kernels (paper revision,
 * revision-20261112/exp1-api/parsed/frontend.md): G2 subgroup 5 -> 4+1, 6 -> 4+2; G1 pmul 5 -> 4+1;
 * RO hash 6 -> 4+2. Production route only (scripts/gen_vms8_route.py measured_tails). */
#ifndef AVXPOS4_OPT_MEASURED_TAILS
#define AVXPOS4_OPT_MEASURED_TAILS 1
#endif

#endif
