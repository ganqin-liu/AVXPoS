#ifndef AVXPOS4_BACKEND_CONFIG_H
#define AVXPOS4_BACKEND_CONFIG_H
/* Seven-round final-stage experiment: keep resident-stage fusion available,
 * but its full-VMS gain was not stable. Complete sum8 is selected. */
#ifndef AVXPOS4_OPT_STAGE_FUSION
#define AVXPOS4_OPT_STAGE_FUSION 0
#endif
#ifndef AVXPOS4_OPT_PMUL_SUM8
#define AVXPOS4_OPT_PMUL_SUM8 1
#endif
#endif
