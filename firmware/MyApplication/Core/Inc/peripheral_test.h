#ifndef PERIPHERAL_TEST_H
#define PERIPHERAL_TEST_H

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"
#include <stdbool.h>
#include <stdint.h>

/*
 * Module bring-up va kiem thu phan cung doc lap (phan viec cua Kien).
 * Chi goi khi test ngoai vi / bring-up, KHONG goi trong vong lap backend san pham
 * vi cac ham co dung HAL_UART_Transmit de in bao cao ro rang.
 */

/* Chay bo kiem tra khoi dong: I2C3 scan, DS1307 init/read, RC522 version, LED/B1. */
void PeripheralTest_RunStartupChecks(UART_HandleTypeDef *huart,
                                     I2C_HandleTypeDef *hi2c);

/* Goi moi ~1000ms khi test RTC (phat hien mat ket noi, CH=1 va tu khoi phuc bus). */
void PeripheralTest_PollRtc(UART_HandleTypeDef *huart, uint32_t now_ms);

/* Goi moi ~200ms khi test RFID (in Version, UID the, trang thai phan quyen). */
void PeripheralTest_PollRfid(UART_HandleTypeDef *huart, uint32_t now_ms);

/* Kiem tra nut B1 (PA0) va LED PG13/PG14. */
void PeripheralTest_TestGpioLeds(uint32_t duration_ms);

#ifdef __cplusplus
}
#endif

#endif /* PERIPHERAL_TEST_H */
