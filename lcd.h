#ifndef LCD_H
#define LCD_H

#include <stdbool.h>
#include <stdint.h>

/* 16x2 HD44780-compatible LCD controlled through a PCF8574 I2C backpack. */
bool LCD_Init(void);
void LCD_SetCursor(uint8_t row, uint8_t column);
void LCD_WriteString(const char *text);
bool LCD_IsReady(void);

#endif /* LCD_H */
