#include "security.h"
#include "flash.h"
#include "memory_map.h"

#include <stddef.h>

typedef struct
{
    uint32_t magic;
    uint32_t boot_counter;
    uint32_t min_version;
    uint32_t record_crc32;
} SecurityRecord;

_Static_assert(sizeof(SecurityRecord) == SECURITY_RECORD_SIZE,
               "SecurityRecord must be 16 bytes");

static uint32_t boot_counter;
static uint32_t version_floor;
static uint32_t last_non_blank_slot;

static uint32_t CRC32_Local(const uint8_t *data, uint32_t length)
{
    uint32_t crc = 0xFFFFFFFFU;

    for (uint32_t i = 0U; i < length; i++)
    {
        crc ^= data[i];

        for (uint8_t bit = 0U; bit < 8U; bit++)
            crc = (crc & 1U) ?
                  ((crc >> 1U) ^ 0xEDB88320U) : (crc >> 1U);
    }

    return crc ^ 0xFFFFFFFFU;
}

static uint32_t RecordCRC(const SecurityRecord *record)
{
    return CRC32_Local((const uint8_t *)record,
                       (uint32_t)offsetof(SecurityRecord, record_crc32));
}

static int RecordValid(const SecurityRecord *record)
{
    return record->magic == SECURITY_RECORD_MAGIC &&
           record->record_crc32 == RecordCRC(record);
}

static int SlotIsBlank(uint32_t slot)
{
    const uint8_t *bytes =
        (const uint8_t *)(SECURITY_PAGE_ADDRESS +
                          slot * SECURITY_RECORD_SIZE);

    for (uint32_t offset = 0U; offset < SECURITY_RECORD_SIZE; offset++)
    {
        if (bytes[offset] != 0xFFU)
            return 0;
    }

    return 1;
}

static int WriteRecord(uint32_t slot, const SecurityRecord *source)
{
    SecurityRecord record = *source;
    uint32_t address = SECURITY_PAGE_ADDRESS +
                       slot * SECURITY_RECORD_SIZE;
    const uint8_t *bytes;

    if (slot >= SECURITY_SLOT_COUNT || !SlotIsBlank(slot))
        return -1;

    record.record_crc32 = RecordCRC(&record);
    bytes = (const uint8_t *)&record;

    for (uint32_t offset = 0U;
         offset < SECURITY_RECORD_SIZE;
         offset += 2U)
    {
        uint16_t halfword = (uint16_t)bytes[offset] |
                            ((uint16_t)bytes[offset + 1U] << 8U);

        if (FLASH_ProgramSecurityHalfWord(address + offset, halfword) != 0)
            return -1;
    }

    return 0;
}

static int AppendCurrentState(void)
{
    SecurityRecord record;
    uint32_t next_slot = last_non_blank_slot + 1U;
    int result;

    record.magic = SECURITY_RECORD_MAGIC;
    record.boot_counter = boot_counter;
    record.min_version = version_floor;
    record.record_crc32 = 0U;

    if (next_slot >= SECURITY_SLOT_COUNT)
    {
        if (FLASH_EraseSecurityPage() != 0)
            return -1;

        next_slot = 0U;
    }

    FLASH_Unlock();
    result = WriteRecord(next_slot, &record);
    FLASH_Lock();

    if (result == 0)
        last_non_blank_slot = next_slot;

    return result;
}

void Security_Init(void)
{
    uint32_t found = 0U;
    uint32_t newest_boot_counter = 0U;
    uint32_t newest_floor = 0U;

    last_non_blank_slot = 0xFFFFFFFFU;
    boot_counter = 0U;
    version_floor = 0U;

    for (uint32_t slot = 0U; slot < SECURITY_SLOT_COUNT; slot++)
    {
        const SecurityRecord *stored =
            (const SecurityRecord *)(SECURITY_PAGE_ADDRESS +
                                     slot * SECURITY_RECORD_SIZE);

        if (!SlotIsBlank(slot))
            last_non_blank_slot = slot;

        if (RecordValid(stored))
        {
            if (!found || stored->boot_counter > newest_boot_counter)
                newest_boot_counter = stored->boot_counter;

            if (!found || stored->min_version > newest_floor)
                newest_floor = stored->min_version;

            found = 1U;
        }
    }

    if (found)
    {
        boot_counter = newest_boot_counter;
        version_floor = newest_floor;
    }

    if (last_non_blank_slot + 1U >= SECURITY_SLOT_COUNT)
    {
        if (found && FLASH_EraseSecurityPage() == 0)
        {
            last_non_blank_slot = 0xFFFFFFFFU;
            (void)AppendCurrentState();
        }
        else if (!found)
        {
            last_non_blank_slot = 0xFFFFFFFFU;
        }
    }
}

uint32_t Security_GetBootCounter(void)
{
    return boot_counter;
}

uint32_t Security_GetFloor(void)
{
    return version_floor;
}

int Security_NextBootCounter(void)
{
    if (boot_counter == 0xFFFFFFFFU)
        return -1;

    boot_counter++;

    if (AppendCurrentState() != 0)
    {
        boot_counter--;
        return -1;
    }

    return 0;
}

int Security_RaiseFloor(uint32_t version)
{
    uint32_t previous_floor;

    if (version <= version_floor)
        return 0;

    previous_floor = version_floor;
    version_floor = version;

    if (AppendCurrentState() != 0)
    {
        version_floor = previous_floor;
        return -1;
    }

    return 0;
}
