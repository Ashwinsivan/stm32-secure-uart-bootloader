#include "flash_sim.h"

#include <string.h>

static uint8_t flash_memory[SIM_FLASH_SIZE];
static int32_t power_loss_after = -1;

void SimFlash_Reset(void)
{
    memset(flash_memory, 0xFF, sizeof(flash_memory));
    power_loss_after = -1;
}

void SimFlash_SetPowerLossAfter(int32_t halfwords)
{
    power_loss_after = halfwords;
}

int SimFlash_ErasePage(uint32_t page)
{
    uint32_t address = page * SIM_PAGE_SIZE;

    if (address + SIM_PAGE_SIZE > SIM_FLASH_SIZE)
        return -1;
    memset(&flash_memory[address], 0xFF, SIM_PAGE_SIZE);
    return 0;
}

int SimFlash_ProgramHalfWord(uint32_t address, uint16_t value)
{
    uint16_t old_value;

    if ((address & 1U) != 0U || address + 2U > SIM_FLASH_SIZE)
        return -1;
    if (power_loss_after == 0)
        return -2;

    old_value = (uint16_t)flash_memory[address] |
                ((uint16_t)flash_memory[address + 1U] << 8U);
    if ((old_value & value) != value)
        return -1;

    flash_memory[address] &= (uint8_t)value;
    flash_memory[address + 1U] &= (uint8_t)(value >> 8U);
    if (power_loss_after > 0)
        power_loss_after--;
    return 0;
}

const uint8_t *SimFlash_Data(void)
{
    return flash_memory;
}
