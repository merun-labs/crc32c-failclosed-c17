/*
 * crc32c_bench.c — Reproducible ISO C17 Artifact for ZND-17
 * "Fail-Closed Compact Binary Framing & RFC 3720 CRC32C: Z3 Bounds Proofs
 *  and Multi-TU Hardware Dispatch Across Windows and Linux"
 *
 * Author:  R. Morbeck (Merun Labs, Brasilia, DF, Brazil)
 * ORCID:   0009-0009-8291-4263
 * License: MIT
 */

#ifndef _GNU_SOURCE
#define _GNU_SOURCE
#endif
#ifndef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#endif
#define _CRT_SECURE_NO_WARNINGS

#include "crc32c_frame.h"
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
  #define WIN32_LEAN_AND_MEAN
  #include <windows.h>
#else
  #include <pthread.h>
  #include <sched.h>
  #include <time.h>
#endif

static volatile uint64_t g_sink = 0;

/* --- Portable Timer + Core-2 Pinning --- */
#ifdef _WIN32
static double g_qpc_ns = 0.0;
static void timer_init(void) {
    LARGE_INTEGER f; QueryPerformanceFrequency(&f);
    g_qpc_ns = 1e9 / (double)f.QuadPart;
}
static inline double now_ns(void) {
    LARGE_INTEGER c; QueryPerformanceCounter(&c);
    return (double)c.QuadPart * g_qpc_ns;
}
static int pin_core2(void) {
    DWORD_PTR pm = 0, sm = 0;
    if (GetProcessAffinityMask(GetCurrentProcess(), &pm, &sm) && (pm & ((DWORD_PTR)1u << 2)))
        return SetThreadAffinityMask(GetCurrentThread(), (DWORD_PTR)1u << 2) != 0 ? 2 : -1;
    return SetThreadAffinityMask(GetCurrentThread(), (DWORD_PTR)1u) != 0 ? 0 : -1;
}
#else
static void timer_init(void) {}
static inline double now_ns(void) {
    struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec * 1e9 + (double)ts.tv_nsec;
}
static int pin_core2(void) {
    cpu_set_t s; CPU_ZERO(&s); CPU_SET(2, &s);
    if (pthread_setaffinity_np(pthread_self(), sizeof(s), &s) == 0) return 2;
    CPU_ZERO(&s); CPU_SET(0, &s);
    return pthread_setaffinity_np(pthread_self(), sizeof(s), &s) == 0 ? 0 : -1;
}
#endif

/* --- Non-Parametric Stats --- */
static int cmp_dbl(const void *a, const void *b) {
    double da = *(const double *)a, db = *(const double *)b;
    return (da > db) - (da < db);
}
static double pct_sorted(const double *s, size_t n, double p) {
    double idx = p * (double)(n - 1u);
    size_t lo = (size_t)idx, hi = (lo + 1u < n) ? lo + 1u : lo;
    double frac = idx - (double)lo;
    return s[lo] * (1.0 - frac) + s[hi] * frac;
}
static uint64_t splitmix64(uint64_t *st) {
    uint64_t z = (*st += 0x9e3779b97f4a7c15ULL);
    z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ULL;
    z = (z ^ (z >> 27)) * 0x94d049bb133111ebULL;
    return z ^ (z >> 31);
}
static void boot_ci95(const double *vals, size_t n, double *lo, double *hi) {
    enum { B = 4000 };
    static double meds[B];
    double tmp[64];
    uint64_t rng = 0x243f6a8885a308d3ULL;
    for (int b = 0; b < B; ++b) {
        for (size_t i = 0; i < n; ++i) tmp[i] = vals[splitmix64(&rng) % n];
        qsort(tmp, n, sizeof(double), cmp_dbl);
        meds[b] = pct_sorted(tmp, n, 0.50);
    }
    qsort(meds, B, sizeof(double), cmp_dbl);
    *lo = pct_sorted(meds, B, 0.025);
    *hi = pct_sorted(meds, B, 0.975);
}
static double exact_wilcoxon_p(const double *ratios, size_t n) {
    double d[32], ranks[32], absd[32];
    for (size_t i = 0; i < n; ++i) {
        d[i] = log(ratios[i] > 1e-12 ? ratios[i] : 1e-12);
        absd[i] = fabs(d[i]);
    }
    for (size_t i = 0; i < n; ++i) {
        int lt = 0, eq = 0;
        for (size_t j = 0; j < n; ++j) {
            if (absd[j] < absd[i]) lt++;
            else if (absd[j] == absd[i]) eq++;
        }
        ranks[i] = (double)lt + 0.5 * (double)(eq + 1);
    }
    double w_obs = 0.0, w_tot = 0.0;
    for (size_t i = 0; i < n; ++i) { w_tot += ranks[i]; if (d[i] > 0.0) w_obs += ranks[i]; }
    double t_obs = fabs(w_obs - 0.5 * w_tot);
    uint32_t total = 1u << (unsigned)n, ge = 0;
    for (uint32_t m = 0; m < total; ++m) {
        double wp = 0.0;
        for (size_t i = 0; i < n; ++i) if ((m >> i) & 1u) wp += ranks[i];
        if (fabs(wp - 0.5 * w_tot) >= t_obs - 1e-12) ge++;
    }
    return (double)ge / (double)total;
}
static double cliffs_delta(const double *a, const double *b, size_t n) {
    int64_t gt = 0, lt = 0;
    for (size_t i = 0; i < n; ++i)
        for (size_t j = 0; j < n; ++j) {
            if (a[i] > b[j]) gt++;
            else if (a[i] < b[j]) lt++;
        }
    return (double)(gt - lt) / (double)(n * n);
}

static void wr_le32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24);
}
static void wr_le16(uint8_t *p, uint16_t v) {
    p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8);
}

static size_t build_valid_frame(uint8_t *buf, uint32_t plen, uint64_t seed) {
    wr_le32(buf, FRAME_MAGIC);
    wr_le16(buf + 4, 1u);
    wr_le16(buf + 6, 0x0001u);
    wr_le32(buf + 8, plen);
    uint64_t st = seed;
    for (uint32_t i = 0; i < plen; ++i) buf[FRAME_HDR_LEN + i] = (uint8_t)(splitmix64(&st) & 0xFFu);
    uint32_t crc = crc32c_slicing8(buf, FRAME_HDR_LEN + plen);
    wr_le32(buf + FRAME_HDR_LEN + plen, crc);
    return (size_t)FRAME_HDR_LEN + (size_t)plen + (size_t)FRAME_CRC_LEN;
}

static void run_adversarial_corpus(uint32_t (*crc_fn)(const uint8_t *, size_t)) {
    /* 1a. Standard CRC-32/ISCSI check value: CRC32C("123456789") == 0xE3069283 */
    const uint8_t chk_vec[9] = { '1','2','3','4','5','6','7','8','9' };
    uint32_t c_bw = crc32c_bitwise(chk_vec, 9);
    uint32_t c_s8 = crc32c_slicing8(chk_vec, 9);
    uint32_t c_hw = crc_fn(chk_vec, 9);
    if (c_bw != 0xE3069283u || c_s8 != 0xE3069283u || c_hw != 0xE3069283u) {
        fprintf(stderr, "CRC32C_CHECK FAIL: bw=0x%08x s8=0x%08x hw=0x%08x\n", c_bw, c_s8, c_hw);
        exit(2);
    }

    /* 1b. Official RFC 7143 Appendix A.4 (formerly RFC 3720 Appendix B.4) 32-byte vectors */
    uint8_t v_zeros[32], v_ones[32], v_inc[32], v_dec[32];
    for (int i = 0; i < 32; ++i) {
        v_zeros[i] = 0x00u;
        v_ones[i]  = 0xFFu;
        v_inc[i]   = (uint8_t)i;
        v_dec[i]   = (uint8_t)(31 - i);
    }
    const struct { const uint8_t *buf; uint32_t want; } rfc7143_vecs[4] = {
        { v_zeros, 0x8A9136AAu }, /* wire bytes: aa 36 91 8a */
        { v_ones,  0x62A8AB43u }, /* wire bytes: 43 ab a8 62 */
        { v_inc,   0x46DD794Eu }, /* wire bytes: 4e 79 dd 46 */
        { v_dec,   0x113FDB5Cu }, /* wire bytes: 5c db 3f 11 */
    };
    for (int i = 0; i < 4; ++i) {
        uint32_t b = crc32c_bitwise(rfc7143_vecs[i].buf, 32);
        uint32_t s = crc32c_slicing8(rfc7143_vecs[i].buf, 32);
        uint32_t h = crc_fn(rfc7143_vecs[i].buf, 32);
        if (b != rfc7143_vecs[i].want || s != rfc7143_vecs[i].want || h != rfc7143_vecs[i].want) {
            fprintf(stderr, "RFC7143_A4[%d] FAIL: want=0x%08x bw=0x%08x s8=0x%08x hw=0x%08x\n",
                    i, rfc7143_vecs[i].want, b, s, h);
            exit(2);
        }
    }

    /* 2. 10,000 deterministic mutation framing tests (5,000 valid + 5,000 mutated/malformed) */
    uint8_t buf[512];
    int valid_pass = 0, corrupt_caught = 0;
    for (int t = 0; t < 5000; ++t) {
        uint32_t plen = (uint32_t)(t % 256);
        size_t flen = build_valid_frame(buf, plen, (uint64_t)t + 1ULL);
        frame_view_t v;
        if (frame_parse_failclosed(buf, flen, &v, crc_fn) == FRAME_OK && v.payload_len == plen)
            valid_pass++;

        /* Mutate according to 5 attack classes */
        int atk = t % 5;
        if (atk == 0) {
            /* Single-bit flip in payload or header */
            buf[(size_t)(t % (int)flen)] ^= (uint8_t)(1u << (t & 7));
            if (frame_parse_failclosed(buf, flen, &v, crc_fn) != FRAME_OK) corrupt_caught++;
        } else if (atk == 1) {
            /* Wrap-around payload_len = 0xFFFFFFF8 (triggers overflow in naive hdr+plen+4) */
            wr_le32(buf + 8, 0xFFFFFFF8u);
            if (frame_parse_failclosed(buf, flen, &v, crc_fn) == FRAME_ERR_OVERFLOW_OR_TRUNC) corrupt_caught++;
        } else if (atk == 2) {
            /* Truncation by 1 byte */
            if (frame_parse_failclosed(buf, flen - 1u, &v, crc_fn) == FRAME_ERR_OVERFLOW_OR_TRUNC) corrupt_caught++;
        } else if (atk == 3) {
            /* Bad magic */
            buf[0] ^= 0xFFu;
            if (frame_parse_failclosed(buf, flen, &v, crc_fn) == FRAME_ERR_BAD_MAGIC) corrupt_caught++;
        } else {
            /* Short header (< 12 bytes) */
            if (frame_parse_failclosed(buf, 8u, &v, crc_fn) == FRAME_ERR_SHORT_HDR) corrupt_caught++;
        }
    }
    printf("CRC32C_CHECK=0x%08x RFC7143_A4=4/4_PASS | MUTATION_CORPUS valid=%d/5000 corrupt_caught=%d/5000\n",
           c_hw, valid_pass, corrupt_caught);
    if (valid_pass != 5000 || corrupt_caught != 5000) exit(2);
}

static uint8_t g_frame[65536u + 64u];

static void bench_pair(const char *label, size_t plen, int batch,
                       uint32_t (*base_fn)(const uint8_t *, size_t),
                       uint32_t (*cand_fn)(const uint8_t *, size_t)) {
    size_t flen = build_valid_frame(g_frame, (uint32_t)plen, 0xCAFEBABEULL ^ plen);
    frame_view_t va, vb;
    if (frame_parse_failclosed(g_frame, flen, &va, base_fn) != FRAME_OK ||
        frame_parse_failclosed(g_frame, flen, &vb, cand_fn) != FRAME_OK ||
        va.crc32c != vb.crc32c) {
        fprintf(stderr, "PARITY FAIL %s\n", label);
        exit(2);
    }

    enum { R = 15 };
    double ta[R], tb[R], rat[R];
    for (int w = 0; w < 3; ++w) {
        frame_parse_failclosed(g_frame, flen, &va, base_fn);
        frame_parse_failclosed(g_frame, flen, &vb, cand_fn);
        g_sink ^= va.crc32c ^ vb.crc32c;
    }
    for (int r = 0; r < R; ++r) {
        double t0 = now_ns();
        for (int b = 0; b < batch; ++b) { frame_parse_failclosed(g_frame, flen, &va, base_fn); g_sink ^= va.crc32c; }
        double t1 = now_ns();
        for (int b = 0; b < batch; ++b) { frame_parse_failclosed(g_frame, flen, &vb, cand_fn); g_sink ^= vb.crc32c; }
        double t2 = now_ns();
        for (int b = 0; b < batch; ++b) { frame_parse_failclosed(g_frame, flen, &vb, cand_fn); g_sink ^= vb.crc32c; }
        double t3 = now_ns();
        for (int b = 0; b < batch; ++b) { frame_parse_failclosed(g_frame, flen, &va, base_fn); g_sink ^= va.crc32c; }
        double t4 = now_ns();
        ta[r] = ((t1 - t0) + (t4 - t3)) / (2.0 * batch);
        tb[r] = ((t2 - t1) + (t3 - t2)) / (2.0 * batch);
        rat[r] = ta[r] / tb[r];
    }
    double sa[R], sb[R], sr[R];
    memcpy(sa, ta, sizeof(ta)); memcpy(sb, tb, sizeof(tb)); memcpy(sr, rat, sizeof(rat));
    qsort(sa, R, sizeof(double), cmp_dbl);
    qsort(sb, R, sizeof(double), cmp_dbl);
    qsort(sr, R, sizeof(double), cmp_dbl);
    double med_a = pct_sorted(sa, R, 0.50), med_b = pct_sorted(sb, R, 0.50), med_r = pct_sorted(sr, R, 0.50);
    double riqr = 100.0 * (pct_sorted(sr, R, 0.75) - pct_sorted(sr, R, 0.25)) / med_r;
    double lo = 0.0, hi = 0.0; boot_ci95(rat, R, &lo, &hi);
    double pval = exact_wilcoxon_p(rat, R);
    double cd = cliffs_delta(ta, tb, R);
    double gbps_b = ((double)flen / med_b); /* bytes/ns == GB/s */
    printf("FRAME %-24s | base=%8.1f ns | cand=%7.1f ns (%5.2f GB/s) | speedup=%6.2fx [%6.2f, %6.2f] | rIQR=%5.2f%% | p=%.2e | d=%+.2f | %s\n",
           label, med_a, med_b, gbps_b, med_r, lo, hi, riqr, pval, cd, riqr <= 5.0 ? "PASS" : "NOISY");
}

int main(void) {
    timer_init();
    int core = pin_core2();
    int has_hw = cpu_has_sse42_crc32();
    uint32_t (*fast_crc)(const uint8_t *, size_t) = has_hw ? crc32c_hw_sse42 : crc32c_slicing8;

    printf("CRC32C_FAILCLOSED v1.1 | pinned_core=%d | cpuid_sse42=%d | rounds=15\n", core, has_hw);
    run_adversarial_corpus(fast_crc);

    bench_pair("64B_slicing8_vs_bit",  64u,    2000, crc32c_bitwise,  crc32c_slicing8);
    bench_pair("64B_hw_vs_slicing8",   64u,    32000, crc32c_slicing8, fast_crc);
    bench_pair("4KiB_slicing8_vs_bit", 4096u,  60,   crc32c_bitwise,  crc32c_slicing8);
    bench_pair("4KiB_hw_vs_slicing8",  4096u,  400,  crc32c_slicing8, fast_crc);
    bench_pair("64KiB_hw_vs_slicing8", 65536u, 32,   crc32c_slicing8, fast_crc);
    printf("SINK=0x%016llx\n", (unsigned long long)g_sink);
    return 0;
}
