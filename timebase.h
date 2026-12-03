#ifndef TIMEBASE_H
#define TIMEBASE_H

#include <stdint.h>

// Free-running millisecond counter built on SysTick (no interrupt used).
// Time_Millis() must be called at least once per second (the main loop does).
void     Time_Init(void);
uint32_t Time_Millis(void);

#endif
