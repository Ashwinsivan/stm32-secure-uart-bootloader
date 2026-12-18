#ifndef SECURITY_H
#define SECURITY_H

#include <stdint.h>

#define SECURITY_RECORD_MAGIC 0x31434553U /* SEC1 */
#define SECURITY_RECORD_SIZE  16U
#define SECURITY_SLOT_COUNT   64U

void Security_Init(void);
uint32_t Security_GetBootCounter(void);
uint32_t Security_GetFloor(void);
int Security_NextBootCounter(void);
int Security_RaiseFloor(uint32_t version);

#endif
