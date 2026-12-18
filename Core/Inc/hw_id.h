#ifndef HW_ID_H
#define HW_ID_H

#include <stdint.h>

void HW_ID_ReadUID(uint8_t uid[12]);
uint32_t HW_ID_ReadIDCode(void);

#endif
