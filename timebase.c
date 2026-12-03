#include "timebase.h"
#include "inc/tm4c123gh6pm.h"

#define SYSCLK_HZ     16000000U
#define TICKS_PER_MS  (SYSCLK_HZ / 1000U)

static uint32_t last_cnt = 0; // previous systick current
static uint32_t acc      = 0;  // Number of ticks that hasn't accumulated 1ms yet
static uint32_t ms       = 0; // how many ms had elapsed?

void Time_Init(void) {
    NVIC_ST_CTRL_R    = 0;
    NVIC_ST_RELOAD_R  = 0x00FFFFFFU;
    NVIC_ST_CURRENT_R = 0;                 // any write clears the counter
    NVIC_ST_CTRL_R    = 0x05U;             // ENABLE + system clock, no interrupt
    last_cnt = NVIC_ST_CURRENT_R & 0x00FFFFFFU;
    acc = 0;
    ms  = 0;
}

// Turn the current value of the systick current reg to how many ms had passed.
uint32_t Time_Millis(void) {
    uint32_t now = NVIC_ST_CURRENT_R & 0x00FFFFFFU;
    acc += (last_cnt - now) & 0x00FFFFFFU;     // SysTick counts down
    last_cnt = now;
    ms  += acc / TICKS_PER_MS;
    acc %= TICKS_PER_MS;
    return ms;
}
