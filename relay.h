#ifndef RELAY_H
#define RELAY_H

#include <stdbool.h>

// Lamp relay on PA2, plug relay on PA3. Both start OFF.
void Relay_Init(void);
void Relay_SetLamp(bool on);
void Relay_SetPlug(bool on);

#endif
