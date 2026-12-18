#ifndef HOST_FLASH_SIM_H
#define HOST_FLASH_SIM_H

#include <stdint.h>

#define SIM_FLASH_SIZE 65536U
#define SIM_PAGE_SIZE 1024U

void SimFlash_Reset(void);
void SimFlash_SetPowerLossAfter(int32_t halfwords);
int SimFlash_ErasePage(uint32_t page);
int SimFlash_ProgramHalfWord(uint32_t address, uint16_t value);
const uint8_t *SimFlash_Data(void);

#endif
