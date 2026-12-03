#ifndef LM35_H
#define LM35_H

#include <stdint.h>

// LM35 on PE3 (AIN0), read through ADC0 sample sequencer 3.
void    LM35_Init(void);

// Returns temperature in 0.1 degC units (275 = 27.5 C).
int32_t LM35_ReadTenthsC(void);

#endif
