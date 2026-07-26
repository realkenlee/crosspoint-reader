// Standard Adler-32 checksum (RFC 1950 §9). Declared in uzlib.h but this
// repo only vendors tinflate.c from upstream uzlib, which doesn't include
// adler32.c — only needed for tinflate's checksum-verifying entry point.
#include <stdint.h>

#define ADLER_MOD 65521

uint32_t uzlib_adler32(const void* data, unsigned int length, uint32_t prev_sum) {
  uint32_t a = prev_sum & 0xffff;
  uint32_t b = (prev_sum >> 16) & 0xffff;
  const uint8_t* buf = (const uint8_t*)data;
  for (unsigned int i = 0; i < length; i++) {
    a = (a + buf[i]) % ADLER_MOD;
    b = (b + a) % ADLER_MOD;
  }
  return (b << 16) | a;
}

// Standard bit-reflected CRC-32 (polynomial 0xEDB88320), matching the
// "0xffffffff initially, incremental" convention documented in uzlib.h.
uint32_t uzlib_crc32(const void* data, unsigned int length, uint32_t crc) {
  const uint8_t* buf = (const uint8_t*)data;
  for (unsigned int i = 0; i < length; i++) {
    crc ^= buf[i];
    for (int k = 0; k < 8; k++) {
      crc = (crc & 1) ? (crc >> 1) ^ 0xEDB88320 : crc >> 1;
    }
  }
  return crc;
}
