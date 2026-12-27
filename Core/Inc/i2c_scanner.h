#ifndef I2C_SCANNER_H
#define I2C_SCANNER_H

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"
#include <stdint.h>

/*
 * Quet bus I2C (dia chi 7-bit 0x03..0x77) va in ket qua qua UART.
 * Tu dong nhan dien mot so dia chi pho bien tren kit STM32F429I-DISC1 + Tiny RTC:
 *   0x41 -> STMPE811 (cam ung tren kit)
 *   0x50 -> AT24C32  (EEPROM tren module Tiny RTC)
 *   0x68 -> DS1307   (RTC)
 * Tra ve so luong thiet bi tim thay.
 */
uint16_t I2C_Scanner_Run(I2C_HandleTypeDef *hi2c,
                         UART_HandleTypeDef *huart);

#ifdef __cplusplus
}
#endif

#endif /* I2C_SCANNER_H */
