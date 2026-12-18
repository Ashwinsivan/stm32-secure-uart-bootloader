#include "image.h"
#include "auth.h"
#include "memory_map.h"
#include "metadata.h"
#include "crc32.h"
#include "secure_mem.h"
#include "sha256.h"
#include "stm32f1xx.h"

#include <string.h>

static void PutLE32(uint8_t *destination, uint32_t value)
{
    destination[0] = (uint8_t)value;
    destination[1] = (uint8_t)(value >> 8U);
    destination[2] = (uint8_t)(value >> 16U);
    destination[3] = (uint8_t)(value >> 24U);
}

static int ConstantTimeEqual(const uint8_t *left,
                             const uint8_t *right,
                             uint32_t length)
{
    uint8_t difference = 0U;

    for (uint32_t i = 0U; i < length; i++)
        difference |= (uint8_t)(left[i] ^ right[i]);

    return difference == 0U;
}

uint32_t Image_CRC32(uint32_t address, uint32_t length)
{
    uint32_t crc = CRC32_Init();
    uint8_t buffer[64];

    for (uint32_t offset = 0U; offset < length; )
    {
        uint32_t count = length - offset;

        if (count > sizeof(buffer))
            count = sizeof(buffer);

        for (uint32_t i = 0U; i < count; i++)
            buffer[i] = *(__IO uint8_t *)(address + offset + i);

        crc = CRC32_Update(crc, buffer, count);
        offset += count;
    }

    SecureZero(buffer, sizeof(buffer));
    return CRC32_Final(crc);
}

int Image_ComputeMAC(uint32_t version, uint32_t size, uint8_t mac[32])
{
    HMAC_SHA256_Context context;
    uint8_t header[12];
    uint8_t buffer[64];

    if (size == 0U || size > APPLICATION_SIZE || mac == 0)
        return -1;

    if (Auth_ImageMAC_Init(&context) != 0)
        return -2;

    header[0] = 'I';
    header[1] = 'M';
    header[2] = 'G';
    header[3] = '1';
    PutLE32(&header[4], version);
    PutLE32(&header[8], size);
    HMAC_SHA256_Update(&context, header, sizeof(header));

    for (uint32_t offset = 0U; offset < size; )
    {
        uint32_t count = size - offset;

        if (count > sizeof(buffer))
            count = sizeof(buffer);

        for (uint32_t i = 0U; i < count; i++)
            buffer[i] = *(__IO uint8_t *)(APPLICATION_START_ADDRESS +
                                           offset + i);

        HMAC_SHA256_Update(&context, buffer, count);
        offset += count;
    }

    HMAC_SHA256_Final(&context, mac);
    SecureZero(&context, sizeof(context));
    SecureZero(header, sizeof(header));
    SecureZero(buffer, sizeof(buffer));
    return 0;
}

int Image_VerifyMAC(const uint8_t expected_mac[32])
{
    uint8_t calculated_mac[32];
    int result;

    if (expected_mac == 0)
        return -1;

    result = Image_ComputeMAC(Metadata_FirmwareVersion(),
                              Metadata_ImageSize(),
                              calculated_mac);
    if (result != 0)
        return result;

    result = ConstantTimeEqual(calculated_mac, expected_mac, sizeof(calculated_mac))
                 ? 0 : -1;
    SecureZero(calculated_mac, sizeof(calculated_mac));
    return result;
}

int Image_VerifyCommitted(void)
{
    MetadataRecord record;

    if (!Metadata_IsValid() || Metadata_Read(&record) != 0)
        return -1;

    if (record.image_size == 0U || record.image_size > APPLICATION_SIZE)
        return -1;

    if (Image_CRC32(APPLICATION_START_ADDRESS, record.image_size) !=
        record.image_crc32)
        return -1;

    return Image_VerifyMAC(record.image_mac);
}
