#include "crc32.h"

uint32_t CRC32_Init(void)
{
    return 0xFFFFFFFFU;
}

uint32_t CRC32_Update(uint32_t crc, const uint8_t *data, uint32_t length)
{
    for (uint32_t i = 0U; i < length; i++)
    {
        crc ^= data[i];
        for (uint8_t bit = 0U; bit < 8U; bit++)
            crc = (crc & 1U) ?
                  ((crc >> 1U) ^ 0xEDB88320U) : (crc >> 1U);
    }
    return crc;
}

uint32_t CRC32_Final(uint32_t crc)
{
    return crc ^ 0xFFFFFFFFU;
}

uint32_t CRC32_Calculate(const uint8_t *data, uint32_t length)
{
    return CRC32_Final(CRC32_Update(CRC32_Init(), data, length));
}
