#ifndef DOOR_H
#define DOOR_H

#include <stdbool.h>

// Magnetic door switch on PA4 (other wire to GND, internal pull-up).
void Door_Init(void);

// Debounced state: true = OPEN, false = CLOSED.
bool Door_IsOpen(void);

// Call every loop. Returns true once each time the debounced state changes.
bool Door_Update(void);

#endif
