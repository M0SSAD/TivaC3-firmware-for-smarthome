#include "relay.h"
#include "inc/tm4c123gh6pm.h"
#include <stdint.h>

#define LAMP_PIN_MASK  0x04U   // PA2
#define PLUG_PIN_MASK  0x08U   // PA3
#define RELAY_MASK     (LAMP_PIN_MASK | PLUG_PIN_MASK)

// The relay modules are ACTIVE-HIGH: IN = 1 -> relay ON, IN = 0 -> relay OFF.
static void Relay_Write(uint8_t pin_mask, bool on) {
    if (on) GPIO_PORTA_DATA_R |=  pin_mask;
    else    GPIO_PORTA_DATA_R &= ~pin_mask;
}

void Relay_Init(void) {
    SYSCTL_RCGCGPIO_R |= 0x01U;                  // Port A clock
    while ((SYSCTL_PRGPIO_R & 0x01U) == 0U) {}

    GPIO_PORTA_AFSEL_R &= ~RELAY_MASK;
    GPIO_PORTA_AMSEL_R &= ~RELAY_MASK;
    GPIO_PORTA_PCTL_R  &= ~0x0000FF00U;          // PA2, PA3 -> GPIO function
    GPIO_PORTA_ODR_R   &= ~RELAY_MASK;           // normal push-pull outputs
    GPIO_PORTA_PUR_R   &= ~RELAY_MASK;
    GPIO_PORTA_PDR_R   &= ~RELAY_MASK;

    // OFF level (low) first, then enable outputs: no power-up glitch
    Relay_Write(LAMP_PIN_MASK, false);
    Relay_Write(PLUG_PIN_MASK, false);

    GPIO_PORTA_DIR_R |= RELAY_MASK;
    GPIO_PORTA_DEN_R |= RELAY_MASK;
}

void Relay_SetLamp(bool on) { Relay_Write(LAMP_PIN_MASK, on); }
void Relay_SetPlug(bool on) { Relay_Write(PLUG_PIN_MASK, on); }