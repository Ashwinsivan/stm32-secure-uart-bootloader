#ifndef METADATA_H
#define METADATA_H

#include <stdint.h>

#define METADATA_MAGIC          0x324C4255U /* UBL2 */
#define METADATA_FORMAT_VERSION 2U

#define METADATA_RECORD_SIZE    128U
#define METADATA_SLOT_COUNT     8U
#define METADATA_IMAGE_MAC_SIZE 32U

#define METADATA_STATE_EMPTY    0U
#define METADATA_STATE_ACTIVE   1U
#define METADATA_STATE_VALID    2U

typedef struct
{
    uint32_t magic;
    uint32_t format_version;
    uint32_t state;
    uint32_t firmware_version;
    uint32_t image_size;
    uint32_t image_crc32;
    uint32_t next_sequence;
    uint32_t written_bytes;
    uint8_t image_mac[METADATA_IMAGE_MAC_SIZE];
    uint8_t reserved[60];
    uint32_t record_crc32;
} MetadataRecord;

_Static_assert(sizeof(MetadataRecord) == METADATA_RECORD_SIZE,
               "MetadataRecord must be 128 bytes");

void Metadata_Init(void);
int Metadata_Read(MetadataRecord *record);
int Metadata_Begin(uint32_t firmware_version,
                   uint32_t image_size,
                   uint32_t image_crc32);
int Metadata_Checkpoint(uint32_t next_sequence, uint32_t written_bytes);
int Metadata_Commit(const uint8_t image_mac[METADATA_IMAGE_MAC_SIZE]);
uint32_t Metadata_NextSequence(void);
uint32_t Metadata_WrittenBytes(void);
uint32_t Metadata_ImageSize(void);
uint32_t Metadata_ImageCRC32(void);
uint32_t Metadata_FirmwareVersion(void);
uint32_t Metadata_IsActive(void);
uint32_t Metadata_IsValid(void);

#endif
