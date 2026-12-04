#ifndef AVXPOS4_HOST_PROFILE_H
#define AVXPOS4_HOST_PROFILE_H
/* Host profile for measured schedule tables and kernel choices (paper revision).
 * The schedules and kernel variants are selected by measurement per host; one code base carries the tables of every
 * measured host and picks one at run time:
 *   AVXPOS4_HOST_DEFAULT : Intel AVX-512IFMA cores (measured on Ice Lake), also used for any unknown host;
 *   AVXPOS4_HOST_ZEN5    : AMD family 1Ah (Zen 5), whose 256- and 128-bit IFMA forms cost the same per instruction
 *                          as the 512-bit form.
 * The environment variable AVXPOS4_HOST_PROFILE=default|zen5 overrides detection (tests and cross-host measurement).
 * The choice depends only on public CPU identification, never on secret data. */
#include <cpuid.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>

enum { AVXPOS4_HOST_DEFAULT = 0, AVXPOS4_HOST_ZEN5 = 1 };

static inline int avxpos4_host_detect(void)
{
    const char *e = getenv("AVXPOS4_HOST_PROFILE");
    if (e && !strcmp(e, "zen5")) return AVXPOS4_HOST_ZEN5;
    if (e && !strcmp(e, "default")) return AVXPOS4_HOST_DEFAULT;
    unsigned a, b, c, d;
    if (!__get_cpuid(0, &a, &b, &c, &d)) return AVXPOS4_HOST_DEFAULT;
    /* "AuthenticAMD" */
    if (!(b == 0x68747541u && d == 0x69746e65u && c == 0x444d4163u)) return AVXPOS4_HOST_DEFAULT;
    if (!__get_cpuid(1, &a, &b, &c, &d)) return AVXPOS4_HOST_DEFAULT;
    unsigned family = (a >> 8) & 0xf;
    if (family == 0xf) family += (a >> 20) & 0xff;
    return family == 0x1a ? AVXPOS4_HOST_ZEN5 : AVXPOS4_HOST_DEFAULT;
}

static inline int avxpos4_host_profile(void)
{
    static _Atomic int cached = -1;
    int v = atomic_load_explicit(&cached, memory_order_relaxed);
    if (v < 0) { v = avxpos4_host_detect(); atomic_store_explicit(&cached, v, memory_order_relaxed); }
    return v;
}
#endif
