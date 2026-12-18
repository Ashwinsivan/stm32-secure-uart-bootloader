#include "secure_mem.h"

void SecureZero(void *address, uint32_t length)
{
    volatile uint8_t *bytes = (volatile uint8_t *)address;

    while (length-- != 0U)
        *bytes++ = 0U;
}
