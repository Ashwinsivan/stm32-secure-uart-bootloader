#include "metadata.h"
#include "flash.h"
#include "memory_map.h"
#include "security.h"

#include <stddef.h>
#include <string.h>

#define CHECKPOINT_INTERVAL 256U
#define COMMIT_SLOT (METADATA_SLOT_COUNT - 1U)
#define LAST_CHECKPOINT_SLOT (COMMIT_SLOT - 1U)
#define METADATA_NO_SLOT 0xFFFFFFFFU

static MetadataRecord current_record;
static uint32_t current_slot;

static uint32_t CRC32_Local(const uint8_t *data, uint32_t length)
{
    uint32_t crc = 0xFFFFFFFFU;
    for (uint32_t i = 0U; i < length; i++)
    {
        crc ^= data[i];
        for (uint8_t bit = 0U; bit < 8U; bit++)
            crc = (crc & 1U) ? ((crc >> 1U) ^ 0xEDB88320U) : (crc >> 1U);
    }
    return crc ^ 0xFFFFFFFFU;
}

static uint32_t RecordCRC(const MetadataRecord *record)
{
    return CRC32_Local((const uint8_t *)record,
                       (uint32_t)offsetof(MetadataRecord, record_crc32));
}

static int RecordValid(const MetadataRecord *record)
{
    return record->magic == METADATA_MAGIC &&
           record->format_version == METADATA_FORMAT_VERSION &&
           record->state <= METADATA_STATE_VALID &&
           record->record_crc32 == RecordCRC(record);
}

static int SlotIsBlank(uint32_t slot)
{
    const uint8_t *bytes =
        (const uint8_t *)(METADATA_PAGE_ADDRESS +
                          slot * METADATA_RECORD_SIZE);

    for (uint32_t offset = 0U; offset < METADATA_RECORD_SIZE; offset++)
    {
        if (bytes[offset] != 0xFFU)
            return 0;
    }

    return 1;
}

static int WriteRecord(uint32_t slot, const MetadataRecord *source)
{
    MetadataRecord record = *source;
    uint32_t address = METADATA_PAGE_ADDRESS +
                       slot * METADATA_RECORD_SIZE;
    record.record_crc32 = RecordCRC(&record);

    if (slot >= METADATA_SLOT_COUNT || !SlotIsBlank(slot))
        return -1;

    for (uint32_t offset = 0U; offset < sizeof(record); offset += 2U)
    {
        uint16_t halfword;
        const uint8_t *bytes = (const uint8_t *)&record;
        halfword = bytes[offset];
        halfword |= (uint16_t)bytes[offset + 1U] << 8U;
        if (FLASH_ProgramMetadataHalfWord(address + offset, halfword) != 0)
            return -1;
    }
    return 0;
}

void Metadata_Init(void)
{
    MetadataRecord candidate;
    int found = 0;
    uint32_t last_non_blank_slot = METADATA_NO_SLOT;

    current_slot = METADATA_NO_SLOT;
    memset(&current_record, 0, sizeof(current_record));

    for (uint32_t slot = 0U; slot < METADATA_SLOT_COUNT; slot++)
    {
        const MetadataRecord *stored =
            (const MetadataRecord *)(METADATA_PAGE_ADDRESS +
                                     slot * METADATA_RECORD_SIZE);

        if (!SlotIsBlank(slot))
            last_non_blank_slot = slot;

        candidate = *stored;
        if (RecordValid(&candidate))
        {
            if (!found ||
                candidate.next_sequence > current_record.next_sequence ||
                (candidate.next_sequence == current_record.next_sequence &&
                 slot > current_slot))
            {
                current_record = candidate;
                current_slot = slot;
                found = 1;
            }
        }
    }

    current_slot = last_non_blank_slot;
}

int Metadata_Read(MetadataRecord *record)
{
    if (!record || !RecordValid(&current_record))
        return -1;
    *record = current_record;
    return 0;
}

int Metadata_Begin(uint32_t firmware_version, uint32_t image_size, uint32_t image_crc32)
{
    MetadataRecord previous;

    if (firmware_version <= Security_GetFloor())
        return -2;

    if (Metadata_Read(&previous) == 0 &&
        previous.state == METADATA_STATE_VALID &&
        firmware_version <= previous.firmware_version)
        return -2;

    if (FLASH_EraseApplication() != 0)
        return -3;

    if (FLASH_EraseMetadataPage() != 0)
        return -4;

    memset(&current_record, 0, sizeof(current_record));
    current_record.magic = METADATA_MAGIC;
    current_record.format_version = METADATA_FORMAT_VERSION;
    current_record.state = METADATA_STATE_ACTIVE;
    current_record.firmware_version = firmware_version;
    current_record.image_size = image_size;
    current_record.image_crc32 = image_crc32;
    current_record.next_sequence = 0U;
    current_record.written_bytes = 0U;
    current_record.record_crc32 = RecordCRC(&current_record);
    current_slot = 0U;

    FLASH_Unlock();
    int result = WriteRecord(current_slot, &current_record);
    FLASH_Lock();
    return (result == 0) ? 0 : -5;
}

int Metadata_Checkpoint(uint32_t next_sequence, uint32_t written_bytes)
{
    uint32_t next_slot;

    if (!Metadata_IsActive())
        return -1;

    current_record.next_sequence = next_sequence;
    current_record.written_bytes = written_bytes;
    current_record.record_crc32 = RecordCRC(&current_record);

    if ((next_sequence % CHECKPOINT_INTERVAL) != 0U && written_bytes < current_record.image_size)
        return 0;

    next_slot = current_slot + 1U;

    /* Slot 7 is reserved for the final committed record. */
    if (next_slot > LAST_CHECKPOINT_SLOT)
        return 0;

    FLASH_Unlock();
    int result = WriteRecord(next_slot, &current_record);
    FLASH_Lock();

    if (result == 0)
        current_slot = next_slot;

    return result;
}

int Metadata_Commit(const uint8_t image_mac[METADATA_IMAGE_MAC_SIZE])
{
    MetadataRecord previous_record;
    MetadataRecord commit_record;
    int result;

    if (!Metadata_IsActive())
        return -1;

    if (image_mac == 0 || current_slot >= COMMIT_SLOT ||
        !SlotIsBlank(COMMIT_SLOT))
        return -2;

    previous_record = current_record;
    commit_record = current_record;
    commit_record.state = METADATA_STATE_VALID;
    memcpy(commit_record.image_mac, image_mac, METADATA_IMAGE_MAC_SIZE);
    commit_record.record_crc32 = RecordCRC(&commit_record);

    FLASH_Unlock();
    result = WriteRecord(COMMIT_SLOT, &commit_record);
    FLASH_Lock();

    if (result != 0)
    {
        current_record = previous_record;
        current_record.state = METADATA_STATE_ACTIVE;
        if (!SlotIsBlank(COMMIT_SLOT))
            current_slot = COMMIT_SLOT;
        return -3;
    }

    current_record = commit_record;
    current_slot = COMMIT_SLOT;
    return result;
}

uint32_t Metadata_NextSequence(void) { return current_record.next_sequence; }
uint32_t Metadata_WrittenBytes(void) { return current_record.written_bytes; }
uint32_t Metadata_ImageSize(void) { return current_record.image_size; }
uint32_t Metadata_ImageCRC32(void) { return current_record.image_crc32; }
uint32_t Metadata_FirmwareVersion(void) { return current_record.firmware_version; }
uint32_t Metadata_IsActive(void) { return RecordValid(&current_record) && current_record.state == METADATA_STATE_ACTIVE; }
uint32_t Metadata_IsValid(void) { return RecordValid(&current_record) && current_record.state == METADATA_STATE_VALID; }
