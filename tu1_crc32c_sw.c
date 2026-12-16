/*
 * tu1_crc32c_sw.c — Strictly Portable TU1 (0 SSE4.2 / 0 VEX / 0 EVEX / 0 FP / 0 DIV)
 * Implements RFC 3720 Castagnoli CRC32C (polynomial 0x82F63B78 reversed) +
 * Z3-verified subtraction-form fail-closed header bounds validation.
 */

#include "crc32c_frame.h"

#if defined(_MSC_VER)
  #define NOINLINE __declspec(noinline)
#else
  #define NOINLINE __attribute__((noinline))
#endif

static uint32_t g_tbl[8][256];
static int g_tbl_ready = 0;

static void init_slicing8_table(void) {
    if (g_tbl_ready) return;
    for (uint32_t i = 0; i < 256u; ++i) {
        uint32_t c = i;
        for (int k = 0; k < 8; ++k) c = (c & 1u) ? (0x82F63B78u ^ (c >> 1)) : (c >> 1);
        g_tbl[0][i] = c;
    }
    for (int t = 1; t < 8; ++t) {
        for (uint32_t i = 0; i < 256u; ++i) {
            uint32_t c = g_tbl[t - 1][i];
            g_tbl[t][i] = g_tbl[0][c & 0xFFu] ^ (c >> 8);
        }
    }
    g_tbl_ready = 1;
}

NOINLINE uint32_t crc32c_bitwise(const uint8_t *data, size_t len) {
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < len; ++i) {
        crc ^= (uint32_t)data[i];
        for (int b = 0; b < 8; ++b) {
            uint32_t mask = 0u - (crc & 1u);
            crc = (crc >> 1) ^ (0x82F63B78u & mask);
        }
    }
    return ~crc;
}

NOINLINE uint32_t crc32c_slicing8(const uint8_t *data, size_t len) {
    init_slicing8_table();
    uint32_t crc = 0xFFFFFFFFu;
    size_t i = 0;
    while (i + 8u <= len) {
        uint32_t lo = (uint32_t)data[i]
                    | ((uint32_t)data[i + 1] << 8)
                    | ((uint32_t)data[i + 2] << 16)
                    | ((uint32_t)data[i + 3] << 24);
        uint32_t hi = (uint32_t)data[i + 4]
                    | ((uint32_t)data[i + 5] << 8)
                    | ((uint32_t)data[i + 6] << 16)
                    | ((uint32_t)data[i + 7] << 24);
        lo ^= crc;
        crc = g_tbl[7][lo & 0xFFu]
            ^ g_tbl[6][(lo >> 8) & 0xFFu]
            ^ g_tbl[5][(lo >> 16) & 0xFFu]
            ^ g_tbl[4][(lo >> 24) & 0xFFu]
            ^ g_tbl[3][hi & 0xFFu]
            ^ g_tbl[2][(hi >> 8) & 0xFFu]
            ^ g_tbl[1][(hi >> 16) & 0xFFu]
            ^ g_tbl[0][(hi >> 24) & 0xFFu];
        i += 8u;
    }
    while (i < len) {
        crc = g_tbl[0][(crc ^ data[i]) & 0xFFu] ^ (crc >> 8);
        ++i;
    }
    return ~crc;
}

static inline uint32_t rd_le32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
static inline uint16_t rd_le16(const uint8_t *p) {
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

/*
 * Z3-verified overflow-free fail-closed frame parser:
 * Uses subtraction-form bounds checks so `payload_len` can NEVER wrap unsigned addition.
 */
NOINLINE frame_status_t frame_parse_failclosed(const uint8_t *buf, size_t buf_len, frame_view_t *out,
                                               uint32_t (*crc_fn)(const uint8_t *, size_t)) {
    if (!buf || !out || !crc_fn) return FRAME_ERR_SHORT_HDR;
    if (buf_len < FRAME_HDR_LEN) return FRAME_ERR_SHORT_HDR;

    uint32_t magic = rd_le32(buf);
    if (magic != FRAME_MAGIC) return FRAME_ERR_BAD_MAGIC;

    uint16_t ver = rd_le16(buf + 4);
    if (ver != 1u) return FRAME_ERR_BAD_VER;

    uint16_t flags = rd_le16(buf + 6);
    uint32_t plen  = rd_le32(buf + 8);

    /* Subtraction-form guard proven UNSAT against overflow in verify_frame_z3.py */
    size_t rem_after_hdr = buf_len - (size_t)FRAME_HDR_LEN;
    if (rem_after_hdr < (size_t)FRAME_CRC_LEN) return FRAME_ERR_OVERFLOW_OR_TRUNC;
    if ((size_t)plen > rem_after_hdr - (size_t)FRAME_CRC_LEN) return FRAME_ERR_OVERFLOW_OR_TRUNC;

    size_t crc_off = (size_t)FRAME_HDR_LEN + (size_t)plen;
    uint32_t expected_crc = rd_le32(buf + crc_off);
    uint32_t computed_crc = crc_fn(buf, crc_off);
    if (computed_crc != expected_crc) return FRAME_ERR_BAD_CRC;

    out->version     = ver;
    out->flags       = flags;
    out->payload_len = plen;
    out->payload     = buf + FRAME_HDR_LEN;
    out->crc32c      = computed_crc;
    return FRAME_OK;
}
