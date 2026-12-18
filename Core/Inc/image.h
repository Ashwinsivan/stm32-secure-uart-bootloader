#ifndef IMAGE_H
#define IMAGE_H

#include <stdint.h>

uint32_t Image_CRC32(uint32_t address, uint32_t length);
int Image_ComputeMAC(uint32_t version, uint32_t size, uint8_t mac[32]);
int Image_VerifyMAC(const uint8_t expected_mac[32]);
int Image_VerifyCommitted(void);

#endif
