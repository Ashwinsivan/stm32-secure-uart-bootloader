#include "flash_sim.h"

#include <stdint.h>
#include <string.h>

#define SECURITY_OFFSET 0xF800U
#define RECORD_SIZE 16U
#define SLOT_COUNT 64U

typedef struct
{
    uint32_t magic;
    uint32_t boot_counter;
    uint32_t floor;
    uint32_t crc;
} SecurityRecord;

static uint32_t Crc(const uint8_t *data, uint32_t length)
{
    uint32_t crc = 0xFFFFFFFFU;
    for (uint32_t i = 0U; i < length; ++i)
    {
        crc ^= data[i];
        for (uint32_t bit = 0U; bit < 8U; ++bit)
            crc = (crc & 1U) ? (crc >> 1U) ^ 0xEDB88320U : crc >> 1U;
    }
    return crc ^ 0xFFFFFFFFU;
}

static int Append(SecurityRecord *record, uint32_t slot)
{
    uint8_t *bytes = (uint8_t *)record;
    uint32_t address = SECURITY_OFFSET + slot * RECORD_SIZE;
    record->crc = Crc(bytes, 12U);
    for (uint32_t offset = 0U; offset < RECORD_SIZE; offset += 2U)
    {
        uint16_t value = (uint16_t)bytes[offset] |
                         ((uint16_t)bytes[offset + 1U] << 8U);
        if (SimFlash_ProgramHalfWord(address + offset, value) != 0)
            return -1;
    }
    return 0;
}

int Test_Security(void)
{
    SecurityRecord record;

    SimFlash_Reset();
    memset(&record, 0, sizeof(record));
    record.magic = 0x31434553U;

    for (uint32_t slot = 0U; slot < SLOT_COUNT; ++slot)
    {
        record.boot_counter = slot + 1U;
        record.floor = slot / 2U;
        if (Append(&record, slot) != 0)
            return -1;
    }

    memcpy(&record, SimFlash_Data() + SECURITY_OFFSET + 63U * RECORD_SIZE,
           sizeof(record));
    if (record.boot_counter != 64U || record.floor != 31U)
        return -4;

    if (SimFlash_ErasePage(0xF800U / 1024U) != 0)
        return -5;
    record.boot_counter = 65U;
    record.floor = 32U;
    if (Append(&record, 0U) != 0)
        return -6;
    return 0;
}
