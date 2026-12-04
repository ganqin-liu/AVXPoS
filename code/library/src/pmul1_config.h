#ifndef AVXPOS4_PMUL1_CONFIG_H
#define AVXPOS4_PMUL1_CONFIG_H
/* Seven paired GCC/Ice Lake operator rounds select window4/row for both
 * groups and phases. Window5 is a near tie; all modes remain callable.
 * Other bit lengths keep window5/row without a timing claim.
 * See experiments/pmul1-selection.json. */
#ifndef AVXPOS4_PMUL1_G1_WINDOW64
#define AVXPOS4_PMUL1_G1_WINDOW64 4
#endif
#ifndef AVXPOS4_PMUL1_G2_WINDOW64
#define AVXPOS4_PMUL1_G2_WINDOW64 4
#endif
#ifndef AVXPOS4_PMUL1_G1_BOUNDARY_WINDOW64
#define AVXPOS4_PMUL1_G1_BOUNDARY_WINDOW64 4
#endif
#ifndef AVXPOS4_PMUL1_G2_BOUNDARY_WINDOW64
#define AVXPOS4_PMUL1_G2_BOUNDARY_WINDOW64 4
#endif
#ifndef AVXPOS4_PMUL1_G1_SCAN
#define AVXPOS4_PMUL1_G1_SCAN 0
#endif
#ifndef AVXPOS4_PMUL1_G2_SCAN
#define AVXPOS4_PMUL1_G2_SCAN 0
#endif
#ifndef AVXPOS4_PMUL1_G1_BOUNDARY_SCAN
#define AVXPOS4_PMUL1_G1_BOUNDARY_SCAN 0
#endif
#ifndef AVXPOS4_PMUL1_G2_BOUNDARY_SCAN
#define AVXPOS4_PMUL1_G2_BOUNDARY_SCAN 0
#endif
#endif
