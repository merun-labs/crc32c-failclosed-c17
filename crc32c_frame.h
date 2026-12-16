/*
 * crc32c_frame.h — Compact Fail-Closed Binary Framing + RFC 3720 Castagnoli CRC32C (ZND-17)
 * Author:  R. Morbeck (Merun Labs, Brasilia, DF, Brazil) · ORCID: 0009-0009-8291-4263
 * License: MIT
 */
#ifndef CRC32C_FRAME_H
#define CRC32C_FRAME_H

#include <stddef.h>
#include <stdint.h>

#define FRAME_MAGIC   0x4D465231u /* "MFR1" */
#define FRAME_HDR_LEN 12u         /* magic(4) + version(2) + flags(2) + payload_len(4) */
#define FRAME_CRC_LEN 4u          /* trailing Castagnoli CRC32C */

typedef enum {
    FRAME_OK = 0,
    FRAME_ERR_SHORT_HDR = 1,
    FRAME_ERR_BAD_MAGIC = 2,
    FRAME_ERR_BAD_VER   = 3,
    FRAME_ERR_OVERFLOW_OR_TRUNC = 4,
    FRAME_ERR_BAD_CRC   = 5
} frame_status_t;

typedef struct {
    uint16_t       version;
    uint16_t       flags;
    uint32_t       payload_len;
    const uint8_t *payload;
    uint32_t       crc32c;
} frame_view_t;

/* TU1 (strictly portable ISO C17, 0 SSE4.2/VEX/EVEX) */
uint32_t crc32c_bitwise(const uint8_t *data, size_t len);
uint32_t crc32c_slicing8(const uint8_t *data, size_t len);
frame_status_t frame_parse_failclosed(const uint8_t *buf, size_t buf_len, frame_view_t *out,
                                      uint32_t (*crc_fn)(const uint8_t *, size_t));

/* TU2 (isolated hardware SSE4.2 CRC32C unit, CPUID-gated per ZND-08) */
int      cpu_has_sse42_crc32(void);
uint32_t crc32c_hw_sse42(const uint8_t *data, size_t len);

#endif /* CRC32C_FRAME_H */
