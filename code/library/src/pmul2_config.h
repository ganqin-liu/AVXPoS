#ifndef AVXPOS4_PMUL2_CONFIG_H
#define AVXPOS4_PMUL2_CONFIG_H
/* Seven paired operator rounds on GCC/Ice Lake. Native and R384 boundary
 * drivers rank G1 scans differently; keep independently scoped policies.
 * Only 64-bit timing is selected. All other bit lengths use window5/row.
 * See experiments/pmul2-selection.json; explicit mode entries remain. */
#ifndef AVXPOS4_PMUL2_G1_WINDOW64
#define AVXPOS4_PMUL2_G1_WINDOW64 4
#endif
#ifndef AVXPOS4_PMUL2_G2_WINDOW64
#define AVXPOS4_PMUL2_G2_WINDOW64 4
#endif
#ifndef AVXPOS4_PMUL2_G1_SCAN
#define AVXPOS4_PMUL2_G1_SCAN 1
#endif
#ifndef AVXPOS4_PMUL2_G2_SCAN
#define AVXPOS4_PMUL2_G2_SCAN 0
#endif
#ifndef AVXPOS4_PMUL2_G1_BOUNDARY_SCAN
#define AVXPOS4_PMUL2_G1_BOUNDARY_SCAN 0
#endif
#ifndef AVXPOS4_PMUL2_G2_BOUNDARY_SCAN
#define AVXPOS4_PMUL2_G2_BOUNDARY_SCAN 0
#endif
#endif
