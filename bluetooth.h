#ifndef BLUETOOTH_H
#define BLUETOOTH_H

#include "inc/tm4c123gh6pm.h"
#include "stdint.h"
#include <stdbool.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>


void initialize_BT();

// Send a single byte over BT (PB1)
void BT_WriteChar(char data);

// Receive a single byte from BT (PB0) — blocks until a byte arrives
char BT_ReadChar(void);

// Send a null-terminated string over BT
void BT_WriteString(const char *str);

void BT_SendLine(const char *str);

int BT_DataAvailable(void);

bool BT_ReadLine(char *dest, uint8_t max_len);

#endif