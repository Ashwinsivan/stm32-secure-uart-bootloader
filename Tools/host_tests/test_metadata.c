#include "flash_sim.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define METADATA_OFFSET 0xFC00U
#define RECORD_SIZE 128U
#define SLOT_COUNT 8U
#define CHECKPOINT_INTERVAL 256U
#define COMMIT_SLOT 7U

typedef struct
{
    uint32_t magic;
    uint32_t format_version;
    uint32_t state;
    uint32_t version;
    uint32_t size;
    uint32_t crc;
    uint32_t sequence;
    uint32_t written;
    uint8_t mac[32];
    uint8_t reserved[60];
    uint32_t record_crc;
} Record;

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

static int WriteRecord(uint32_t slot, Record *record)
{
    uint8_t *bytes = (uint8_t *)record;
    uint32_t address = METADATA_OFFSET + slot * RECORD_SIZE;

    record->record_crc = Crc(bytes, RECORD_SIZE - 4U);
    for (uint32_t offset = 0U; offset < RECORD_SIZE; offset += 2U)
    {
        uint16_t value = (uint16_t)bytes[offset] |
                         ((uint16_t)bytes[offset + 1U] << 8U);
        if (SimFlash_ProgramHalfWord(address + offset, value) != 0)
            return -1;
    }
    return 0;
}

static int RecordValid(const Record *record)
{
    return record->magic == 0x324C4255U &&
           record->format_version == 2U &&
           record->record_crc == Crc((const uint8_t *)record,
                                     RECORD_SIZE - 4U);
}

static int TestAllImageSizes(void)
{
    Record record;

    for (uint32_t size = 1U; size <= 47104U; ++size)
    {
        memset(&record, 0, sizeof(record));
        record.magic = 0x324C4255U;
        record.format_version = 2U;
        record.state = 1U;
        record.version = 1U;
        record.size = size;
        record.sequence = (size + 25U) / 26U;
        record.written = size;
        if (!RecordValid(&(Record){
                .magic = record.magic,
                .format_version = record.format_version,
                .state = record.state,
                .version = record.version,
                .size = record.size,
                .crc = record.crc,
                .sequence = record.sequence,
                .written = record.written,
                .record_crc = Crc((const uint8_t *)&record, RECORD_SIZE - 4U)}))
            return -1;
    }
    return 0;
}

int Test_Metadata(void)
{
    Record record;

    SimFlash_Reset();
    memset(&record, 0, sizeof(record));
    record.magic = 0x324C4255U;
    record.format_version = 2U;
    record.state = 1U;
    record.version = 3U;
    record.size = 47104U;
    record.sequence = 0U;
    record.written = 0U;
    if (WriteRecord(0U, &record) != 0)
        return -1;

    for (uint32_t sequence = CHECKPOINT_INTERVAL;
         sequence <= 1536U;
         sequence += CHECKPOINT_INTERVAL)
    {
        record.sequence = sequence;
        record.written = sequence * 26U;
        if (WriteRecord(sequence / CHECKPOINT_INTERVAL, &record) != 0)
            return -2;
    }

    if (WriteRecord(COMMIT_SLOT, &record) != 0)
        return -3;
    if (TestAllImageSizes() != 0)
        return -4;

    SimFlash_Reset();
    memset(&record, 0, sizeof(record));
    record.magic = 0x324C4255U;
    record.format_version = 2U;
    record.state = 1U;
    SimFlash_SetPowerLossAfter(3);
    if (WriteRecord(0U, &record) == 0)
        return -5;
    SimFlash_SetPowerLossAfter(-1);
    if (WriteRecord(1U, &record) != 0)
        return -6;
    memcpy(&record, SimFlash_Data() + METADATA_OFFSET + RECORD_SIZE,
           sizeof(record));
    if (!RecordValid(&record))
        return -7;
    return 0;
}
