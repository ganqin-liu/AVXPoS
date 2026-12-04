#ifdef __BLST_PORTABLE__
/* Portable host BLST supplies these generic symbols itself. Keep the pinned
 * batch source's compatibility implementations private to this translation
 * unit instead of defining a second copy of the host API. */
#define from_mont_384 avxbridge_legacy_from_mont_384
#define sgn0_pty_mont_384 avxbridge_legacy_sgn0_pty_mont_384
#define sgn0_pty_mont_384x avxbridge_legacy_sgn0_pty_mont_384x
#endif
#include "../../../../../src/e1batch_avx.c"
