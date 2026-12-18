#include "sha256.h"

#include <stdint.h>
#include <string.h>

int Test_Image(void)
{
    static const uint8_t key[] = "image-key";
    static const uint8_t image[] = {0x01U, 0x02U, 0x03U, 0x04U};
    uint8_t message[16];
    uint8_t digest[32];
    static const uint8_t expected[32] = {
        0x9FU, 0x67U, 0x59U, 0xE6U, 0x68U, 0x27U, 0xE3U, 0x33U,
        0x96U, 0xBAU, 0x29U, 0xA0U, 0x00U, 0x3FU, 0xB1U, 0xB8U,
        0xBAU, 0x7FU, 0xC0U, 0xA3U, 0x86U, 0xCAU, 0xC0U, 0x98U,
        0xDBU, 0x71U, 0x8CU, 0xA9U, 0x4CU, 0xA3U, 0xC7U, 0x35U
    };

    memcpy(message, "IMG1", 4U);
    message[4] = 1U;
    message[5] = message[6] = message[7] = 0U;
    message[8] = sizeof(image);
    message[9] = message[10] = message[11] = 0U;
    memcpy(&message[12], image, sizeof(image));
    HMAC_SHA256(key, sizeof(key) - 1U, message, sizeof(message), digest);
    return memcmp(digest, expected, sizeof(expected)) == 0 ? 0 : -1;
}
