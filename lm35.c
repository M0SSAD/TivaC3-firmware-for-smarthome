#include "lm35.h"
#include "inc/tm4c123gh6pm.h"

#define LM35_PIN_MASK  0x08U   // PE3

void LM35_Init(void) {
    SYSCTL_RCGCGPIO_R |= 0x10U;                  // Port E clock
    SYSCTL_RCGCADC_R  |= 0x01U;                  // ADC0 clock
    while ((SYSCTL_PRGPIO_R & 0x10U) == 0U) {}
    while ((SYSCTL_PRADC_R  & 0x01U) == 0U) {}

    GPIO_PORTE_DIR_R   &= ~LM35_PIN_MASK;        // PE3 input
    GPIO_PORTE_AFSEL_R |=  LM35_PIN_MASK;        // alternate function
    GPIO_PORTE_DEN_R   &= ~LM35_PIN_MASK;        // digital off
    GPIO_PORTE_AMSEL_R |=  LM35_PIN_MASK;        // analog on

    ADC0_ACTSS_R  &= ~0x08U;                     // disable SS3 while configuring
    ADC0_EMUX_R   &= ~0xF000U;                   // software trigger
    ADC0_SSMUX3_R  = 0x00U;                      // AIN0 = PE3
    ADC0_SSCTL3_R  = 0x06U;                      // IE0 + END0
    ADC0_SAC_R     = 0x04U;                      // 16x hardware averaging
    ADC0_ACTSS_R  |= 0x08U;                      // enable SS3
}

// LM35 = 10 mV/degC, so the millivolt value equals tenths of a degree.
int32_t LM35_ReadTenthsC(void) {
    ADC0_PSSI_R = 0x08U;                         // trigger SS3
    while ((ADC0_RIS_R & 0x08U) == 0U) {}
    uint32_t raw = ADC0_SSFIFO3_R & 0xFFFU;
    ADC0_ISC_R = 0x08U;                          // clear flag
    return (int32_t)((raw * 3300U + 2048U) / 4096U);
}
