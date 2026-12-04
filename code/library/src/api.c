#include "avxpos4.h"

int avxpos4_cpu_supports_ifma(void)
{
#if defined(__GNUC__) && (defined(__x86_64__) || defined(__i386__))
    __builtin_cpu_init();
    return __builtin_cpu_supports("avx512f") &&
           __builtin_cpu_supports("avx512dq") &&
           __builtin_cpu_supports("avx512vl") &&
           __builtin_cpu_supports("avx512ifma");
#else
    return 0;
#endif
}

size_t avxpos4_word(const avxpos4_kernel *k, unsigned instance,
                  unsigned component, unsigned limb)
{
    if (k->limb_split)
        return (size_t)(limb % 4) * (k->vector_bits / 64) +
               instance * (k->components * k->component_stride) +
               component * k->component_stride + limb / 4;
    if (k->paired)
        return (size_t)limb * (k->vector_bits / 64) +
               instance * (k->components * k->component_stride) + component * k->component_stride;
    return (size_t)component * (8 * k->instances) + limb * k->instances + instance;
}
