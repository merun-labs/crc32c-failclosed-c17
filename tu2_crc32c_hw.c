/*
 * tu2_crc32c_hw.c — Isolated Hardware SSE4.2 CRC32C Translation Unit (ZND-17 + ZND-08)
 * Compiled separately with -msse4.2 (GCC/Clang) or intrinsic support (MSVC x64).
 * Dispatched strictly after runtime CPUID ECX bit 20 check.
 */

#include "crc32c_frame.h"
#include <string.h>

#if defined(_MSC_VER)
  #include <intrin.h>
  #include <nmmintrin.h>
  #define NOINLINE __declspec(noinline)
#else
  #include <cpuid.h>
  #include <nmmintrin.h>
  #define NOINLINE __attribute__((noinline))
#endif

NOINLINE int cpu_has_sse42_crc32(void) {
#if defined(_MSC_VER)
    int regs[4] = {0, 0, 0, 0};
    __cpuid(regs, 1);
    return (regs[2] & (1 << 20)) ? 1 : 0;
#else
    unsigned int eax = 0, ebx = 0, ecx = 0, edx = 0;
    if (!__get_cpuid(1, &eax, &ebx, &ecx, &edx)) return 0;
    return (ecx & (1u << 20)) ? 1 : 0;
#endif
}

NOINLINE uint32_t crc32c_hw_sse42(const uint8_t *data, size_t len) {
    uint64_t crc = 0xFFFFFFFFULL;
    size_t i = 0;
    while (i + 8u <= len) {
        uint64_t w;
        memcpy(&w, data + i, 8u);
        crc = _mm_crc32_u64(crc, w);
        i += 8u;
    }
    uint32_t crc32 = (uint32_t)crc;
    while (i < len) {
        crc32 = _mm_crc32_u8(crc32, data[i]);
        ++i;
    }
    return ~crc32;
}
