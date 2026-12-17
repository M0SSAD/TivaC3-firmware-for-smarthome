#include "lcd.h"

#include "inc/tm4c123gh6pm.h"
#include "timebase.h"

#include <stddef.h>

/*
 * Most PCF8574 backpacks use 0x27. Some PCF8574A boards use 0x3F.
 * This is the unshifted 7-bit I2C address.
 */
static uint8_t lcd_addr = 0x27U;

/* TM4C123GH6PM: PB2 = I2C0SCL, PB3 = I2C0SDA (PCTL mux value 3). */
#define I2C0_GPIO_PIN_MASK    0x0CU
#define I2C0_SDA_PIN_MASK     0x08U

/* Common PCF8574 backpack mapping: P0=RS, P1=RW, P2=EN, P3=BL, P4..P7=D4..D7. */
#define LCD_RS                0x01U
#define LCD_EN                0x04U
#define LCD_BACKLIGHT         0x08U

#define I2C_MCS_START_RUN_STOP 0x07U

#define I2C_WAIT_LIMIT        100000U

static bool lcd_ready = false;

volatile uint8_t lcd_status = 0;      /* 1 = I2C init failed, 2 = no device ACKed,
                                         3 = found, init sequence failed, 4 = OK */
volatile uint8_t lcd_found_addr = 0;

volatile uint8_t lcd_step = 0;
#define LCD_TRY(n, call)  do { lcd_step = (n); if (!(call)) return false; } while (0)

/* App_Init() calls Time_Init() before LCD_Init(), so SysTick is already running. */
static void LCD_DelayMs(uint32_t delay_ms)
{
    uint32_t start = Time_Millis();

    while ((uint32_t)(Time_Millis() - start) < delay_ms) {
        /* Wait using the existing project's millisecond timebase. */
    }
}

static bool I2C0_Init(void)
{
    uint32_t timeout = I2C_WAIT_LIMIT;

    /* Enable clocks for GPIO Port B and I2C module 0. */
    SYSCTL_RCGCGPIO_R |= 0x02U;
    SYSCTL_RCGCI2C_R  |= 0x01U;

    while (((SYSCTL_PRGPIO_R & 0x02U) == 0U) && (timeout > 0U)) {
        --timeout;
    }
    if (timeout == 0U) {
        return false;
    }

    timeout = I2C_WAIT_LIMIT;
    while (((SYSCTL_PRI2C_R & 0x01U) == 0U) && (timeout > 0U)) {
        --timeout;
    }
    if (timeout == 0U) {
        return false;
    }

    /* Select the I2C alternate function on PB2 and PB3. */
    GPIO_PORTB_AFSEL_R |= I2C0_GPIO_PIN_MASK;
    GPIO_PORTB_AMSEL_R &= ~I2C0_GPIO_PIN_MASK;
    GPIO_PORTB_DEN_R   |= I2C0_GPIO_PIN_MASK;
    GPIO_PORTB_PCTL_R = (GPIO_PORTB_PCTL_R & ~0x0000FF00U) | 0x00003300U;

    /* TI requires SDA open-drain; do not set ODR on SCL. */
    GPIO_PORTB_ODR_R |= I2C0_SDA_PIN_MASK;

    /* The existing firmware uses a 16 MHz system clock.
       TPR = (16 MHz / (2 * (6 + 4) * 100 kHz)) - 1 = 7. */
    I2C0_MCR_R  = 0x10U;  /* Master function enable. */
    I2C0_MTPR_R = 7U;     /* 100 kHz I2C clock. */

    return true;
}

static bool I2C0_WriteByteTo(uint8_t addr, uint8_t value)
{
    uint32_t timeout;

    /* 1. Wait until the bus is idle (BUSBSY, bit 6) */
    timeout = I2C_WAIT_LIMIT;
    while (((I2C0_MCS_R & 0x40U) != 0U) && (timeout > 0U)) {
        --timeout;
    }
    if (timeout == 0U) {
        return false;
    }

    /* 2. Start the transfer */
    I2C0_MSA_R = ((uint32_t)addr << 1);
    I2C0_MDR_R = value;
    I2C0_MCS_R = I2C_MCS_START_RUN_STOP;

    /* 3. Give BUSY time to rise (it may already be done on a fast NACK) */
    timeout = 1000U;
    while (((I2C0_MCS_R & 0x01U) == 0U) && (timeout > 0U)) {
        --timeout;
    }

    /* 4. Wait for BUSY to fall */
    timeout = I2C_WAIT_LIMIT;
    while (((I2C0_MCS_R & 0x01U) != 0U) && (timeout > 0U)) {
        --timeout;
    }
    if (timeout == 0U) {
        I2C0_MCS_R = I2C_MCS_STOP;
        return false;
    }

    /* 5. ERROR, ADRACK, DATACK, ARBLST must all be clear */
    return ((I2C0_MCS_R & 0x1EU) == 0U);
}

static bool I2C0_WriteByte(uint8_t value)
{
    return I2C0_WriteByteTo(lcd_addr, value);
}

/* Probe 0x20-0x27 (PCF8574) and 0x38-0x3F (PCF8574A) */
static bool LCD_FindAddress(void)
{
    uint8_t a;
    for (a = 0x20U; a <= 0x3FU; ++a) {
        if (a == 0x28U) a = 0x38U;
        if (I2C0_WriteByteTo(a, LCD_BACKLIGHT)) {
            lcd_addr = a;
            lcd_found_addr = a;
            return true;
        }
    }
    return false;
}

static bool LCD_WriteNibble(uint8_t nibble, bool is_data)
{
    uint8_t output = (uint8_t)(nibble & 0xF0U);

    output |= LCD_BACKLIGHT;
    if (is_data) {
        output |= LCD_RS;
    }
    /* RW remains low (write mode). */

    /* E low -> high -> low latches one 4-bit value into the LCD. */
    if (!I2C0_WriteByte(output)) {
        return false;
    }
    if (!I2C0_WriteByte((uint8_t)(output | LCD_EN))) {
        return false;
    }
    return I2C0_WriteByte(output);
}

static bool LCD_SendByte(uint8_t value, bool is_data)
{
    if (!LCD_WriteNibble((uint8_t)(value & 0xF0U), is_data)) {
        return false;
    }
    if (!LCD_WriteNibble((uint8_t)((value << 4) & 0xF0U), is_data)) {
        return false;
    }

    /* I2C transfers take longer than normal LCD instructions need.
       Clear and Home are exceptions and require about 1.5 ms. */
    if (!is_data && ((value == 0x01U) || (value == 0x02U))) {
        LCD_DelayMs(2U);
    }

    return true;
}

bool LCD_Init(void)
{
    lcd_ready = false;
    lcd_status = 0;
    lcd_step = 0;

    if (!I2C0_Init())       { lcd_status = 1; return false; }
    if (!LCD_FindAddress()) { lcd_status = 2; return false; }
    lcd_status = 3;

    LCD_DelayMs(150U);

    LCD_TRY(1, LCD_WriteNibble(0x30U, false));
    LCD_DelayMs(5U);
    LCD_TRY(2, LCD_WriteNibble(0x30U, false));
    LCD_DelayMs(2U);
    LCD_TRY(3, LCD_WriteNibble(0x30U, false));
    LCD_DelayMs(2U);
    LCD_TRY(4, LCD_WriteNibble(0x20U, false));
    LCD_DelayMs(2U);

    LCD_TRY(5, LCD_SendByte(0x28U, false));
    LCD_TRY(6, LCD_SendByte(0x0CU, false));
    LCD_TRY(7, LCD_SendByte(0x06U, false));
    LCD_TRY(8, LCD_SendByte(0x01U, false));

    lcd_ready = true;
    lcd_status = 4;
    return true;
}

void LCD_SetCursor(uint8_t row, uint8_t column)
{
    uint8_t ddram_address;

    if (!lcd_ready) {
        return;
    }

    if (row > 1U) row = 1U;
    if (column > 15U) column = 15U;

    ddram_address = (uint8_t)((row == 0U ? 0x00U : 0x40U) + column);
    if (!LCD_SendByte((uint8_t)(0x80U | ddram_address), false)) {
        lcd_ready = false;
    }
}

void LCD_WriteString(const char *text)
{
    if (!lcd_ready || (text == NULL)) {
        return;
    }

    while (*text != '\0') {
        if (!LCD_SendByte((uint8_t)*text, true)) {
            lcd_ready = false;
            return;
        }
        ++text;
    }
}

bool LCD_IsReady(void)
{
    return lcd_ready;
}
