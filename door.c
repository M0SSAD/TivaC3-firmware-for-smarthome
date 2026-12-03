#include "door.h"
#include "timebase.h"
#include "inc/tm4c123gh6pm.h"
#include <stdint.h>

#define DOOR_PIN_MASK     0x10U   // PA4
#define DOOR_DEBOUNCE_MS  30U

static bool     stable_open = false;   // debounced state
static bool     raw_last    = false;
static uint32_t change_ms   = 0;

// magnet near -> switch closed -> 0 (CLOSED); magnet away -> 1 (OPEN)
static bool Door_ReadRaw(void) {
    return ((GPIO_PORTA_DATA_R & DOOR_PIN_MASK) != 0U);
}

void Door_Init(void) {
    SYSCTL_RCGCGPIO_R |= 0x01U;                  // Port A clock
    while ((SYSCTL_PRGPIO_R & 0x01U) == 0U) {}

    GPIO_PORTA_AFSEL_R &= ~DOOR_PIN_MASK;
    GPIO_PORTA_AMSEL_R &= ~DOOR_PIN_MASK;
    GPIO_PORTA_PCTL_R  &= ~0x000F0000U;          // PA4 -> GPIO function
    GPIO_PORTA_DIR_R   &= ~DOOR_PIN_MASK;        // input
    GPIO_PORTA_PUR_R   |=  DOOR_PIN_MASK;        // pull-up
    GPIO_PORTA_DEN_R   |=  DOOR_PIN_MASK;

    stable_open = Door_ReadRaw();
    raw_last    = stable_open;
    change_ms   = Time_Millis();
}

bool Door_IsOpen(void) {
    return stable_open;
}

bool Door_Update(void) {
    bool raw = Door_ReadRaw();
    uint32_t now = Time_Millis();

    if (raw != raw_last) {                       // still moving: restart timer
        raw_last  = raw;
        change_ms = now;
    } else if (raw != stable_open && (now - change_ms) >= DOOR_DEBOUNCE_MS) {
        stable_open = raw;
        return true;
    }
    return false;
}
