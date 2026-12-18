#include "hw_id.h"
#include "stm32f1xx.h"

void HW_ID_ReadUID(uint8_t uid[12])
{
    const volatile uint8_t *uid_address =
        (const volatile uint8_t *)0x1FFFF7E8U;

    for (uint32_t i = 0U; i < 12U; i++)
        uid[i] = uid_address[i];
}

uint32_t HW_ID_ReadIDCode(void)
{
    return DBGMCU->IDCODE;
}
