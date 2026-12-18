#ifndef CRC32_H
#define CRC32_H

#include <stdint.h>

uint32_t CRC32_Init(void);
uint32_t CRC32_Update(uint32_t crc, const uint8_t *data, uint32_t length);
uint32_t CRC32_Final(uint32_t crc);
uint32_t CRC32_Calculate(const uint8_t *data, uint32_t length);

#endif
