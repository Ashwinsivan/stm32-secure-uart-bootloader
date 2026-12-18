#include "auth.h"
#include "auth_key_local.h"
#include "secure_mem.h"
#include "hw_id.h"
#include "security.h"
#include "sha256.h"

#include <string.h>

extern volatile uint32_t system_ms;

#define AUTH_SESSION_TIMEOUT_MS 120000U

static uint8_t auth_key[32];
static uint8_t image_key[32];
static uint8_t challenge[16];
static uint32_t authenticated;
static uint32_t challenge_valid;
static uint32_t request_counter;
static uint32_t session_timestamp;
static uint32_t keys_valid;

static int KeyIsTemplate(void)
{
    uint8_t first = update_key[0];

    for (uint32_t i = 1U; i < sizeof(update_key); i++)
    {
        if (update_key[i] != first)
            return 0;
    }

    return 1;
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

static void PutLE32(uint8_t *destination, uint32_t value)
{
    destination[0] = (uint8_t)value;
    destination[1] = (uint8_t)(value >> 8U);
    destination[2] = (uint8_t)(value >> 16U);
    destination[3] = (uint8_t)(value >> 24U);
}

void Auth_Init(void)
{
    static const uint8_t auth_label[] = "STM32BL-AUTH-v2";
    static const uint8_t image_label[] = "STM32BL-IMAGE-v2";

    SecureZero(auth_key, sizeof(auth_key));
    SecureZero(image_key, sizeof(image_key));
    SecureZero(challenge, sizeof(challenge));
    authenticated = 0U;
    challenge_valid = 0U;
    request_counter = 0U;
    session_timestamp = 0U;
    keys_valid = 0U;

    if (KeyIsTemplate())
        return;

    HMAC_SHA256(update_key, sizeof(update_key),
                auth_label, sizeof(auth_label) - 1U, auth_key);
    HMAC_SHA256(update_key, sizeof(update_key),
                image_label, sizeof(image_label) - 1U, image_key);
    keys_valid = 1U;
}

void Auth_CreateChallenge(uint8_t nonce[16])
{
    uint8_t message[32];
    uint8_t uid[12];
    uint8_t digest[32];
    uint32_t idcode;
    uint32_t boot_count;

    authenticated = 0U;
    challenge_valid = 0U;
    memset(nonce, 0, 16U);

    if (!keys_valid || request_counter == 0xFFFFFFFFU)
        return;

    if (request_counter == 0U && Security_NextBootCounter() != 0)
        return;

    request_counter++;
    boot_count = Security_GetBootCounter();
    idcode = HW_ID_ReadIDCode();
    HW_ID_ReadUID(uid);

    message[0] = 'N';
    message[1] = 'C';
    message[2] = 'E';
    message[3] = '2';
    memcpy(&message[4], uid, sizeof(uid));
    PutLE32(&message[16], idcode);
    PutLE32(&message[20], boot_count);
    PutLE32(&message[24], request_counter);
    PutLE32(&message[28], system_ms);

    HMAC_SHA256(auth_key, sizeof(auth_key),
                message, sizeof(message), digest);
    memcpy(challenge, digest, sizeof(challenge));
    memcpy(nonce, challenge, sizeof(challenge));
    challenge_valid = 1U;

    SecureZero(message, sizeof(message));
    SecureZero(uid, sizeof(uid));
    SecureZero(digest, sizeof(digest));
}

int Auth_VerifyResponse(const uint8_t response[32])
{
    uint8_t message[20];
    uint8_t expected[32];
    int valid;

    if (!keys_valid || !challenge_valid)
        return -1;

    message[0] = 'A';
    message[1] = 'U';
    message[2] = 'T';
    message[3] = 'H';
    memcpy(&message[4], challenge, sizeof(challenge));

    HMAC_SHA256(auth_key, sizeof(auth_key),
                message, sizeof(message), expected);
    valid = ConstantTimeEqual(expected, response, sizeof(expected));

    challenge_valid = 0U;
    SecureZero(challenge, sizeof(challenge));
    SecureZero(message, sizeof(message));
    SecureZero(expected, sizeof(expected));

    if (!valid)
    {
        authenticated = 0U;
        return -1;
    }

    authenticated = 1U;
    session_timestamp = system_ms;
    return 0;
}

int Auth_ImageMAC_Init(HMAC_SHA256_Context *context)
{
    if (!keys_valid || context == 0)
        return -1;

    HMAC_SHA256_Init(context, image_key, sizeof(image_key));
    return 0;
}

uint32_t Auth_IsAuthenticated(void)
{
    if (authenticated &&
        (uint32_t)(system_ms - session_timestamp) >=
            AUTH_SESSION_TIMEOUT_MS)
    {
        authenticated = 0U;
    }

    if (authenticated)
        session_timestamp = system_ms;

    return authenticated;
}

void Auth_Wipe(void)
{
    SecureZero(auth_key, sizeof(auth_key));
    SecureZero(image_key, sizeof(image_key));
    SecureZero(challenge, sizeof(challenge));
    authenticated = 0U;
    challenge_valid = 0U;
    request_counter = 0U;
    session_timestamp = 0U;
    keys_valid = 0U;
}

void Auth_EndSession(void)
{
    authenticated = 0U;
    challenge_valid = 0U;
    SecureZero(challenge, sizeof(challenge));
    session_timestamp = 0U;
}
