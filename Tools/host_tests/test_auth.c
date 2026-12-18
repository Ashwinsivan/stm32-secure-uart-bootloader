#include "sha256.h"

#include <stdint.h>
#include <string.h>

static void MakeNonce(uint32_t boot_counter, uint32_t ticks, uint8_t nonce[16])
{
    uint8_t message[16];
    uint8_t digest[32];
    const uint8_t key[] = "host-test-key";

    memcpy(message, "NCE2", 4U);
    message[4] = (uint8_t)boot_counter;
    message[5] = (uint8_t)(boot_counter >> 8U);
    message[6] = (uint8_t)(boot_counter >> 16U);
    message[7] = (uint8_t)(boot_counter >> 24U);
    memset(&message[8], 0x42, 4U);
    message[12] = (uint8_t)ticks;
    message[13] = (uint8_t)(ticks >> 8U);
    message[14] = (uint8_t)(ticks >> 16U);
    message[15] = (uint8_t)(ticks >> 24U);
    HMAC_SHA256(key, sizeof(key) - 1U, message, sizeof(message), digest);
    memcpy(nonce, digest, 16U);
}

int Test_Auth(void)
{
    uint8_t first[16];
    uint8_t second[16];

    MakeNonce(1U, 100U, first);
    MakeNonce(2U, 100U, second);
    if (memcmp(first, second, sizeof(first)) == 0)
        return -1;
    return 0;
}
