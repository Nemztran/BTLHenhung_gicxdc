#ifndef DS1307_H
#define DS1307_H

#ifdef __cplusplus
extern "C" {
#endif

#include "main.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/*
 * Bat log debug qua UART chi khi bring-up (0 = tat, khong chan vong lap).
 * Trong backend chinh nen de 0 de tranh xung dot voi UART DMA va jitter timing.
 */
#ifndef DS1307_ENABLE_UART_DEBUG
#define DS1307_ENABLE_UART_DEBUG 0
#endif

/*
 * Timeout I2C cho DS1307 (ms). Nho hon 100ms de loi ngoai vi khong keo dai cycle.
 */
#ifndef DS1307_I2C_TIMEOUT_MS
#define DS1307_I2C_TIMEOUT_MS 50U
#endif

extern I2C_HandleTypeDef hi2c3;

typedef struct
{
    uint8_t second;      /* 0..59 */
    uint8_t minute;      /* 0..59 */
    uint8_t hour;        /* 0..23 (luon quy doi ve che do 24h) */

    uint8_t day_of_week; /* 1..7 (1 = CN hoac T2 tuy quy uoc hien thi) */
    uint8_t date;        /* 1..31 (kiem tra dung theo thang va nam nhuan) */
    uint8_t month;       /* 1..12 */
    uint8_t year;        /* 0..99 (tuong ung 2000..2099) */
} DS1307_Time_t;

typedef enum
{
    DS1307_STATUS_OK = 0,
    DS1307_STATUS_INVALID_PARAM,
    DS1307_STATUS_NOT_CONNECTED,
    DS1307_STATUS_I2C_ERROR,
    DS1307_STATUS_CLOCK_HALTED,
    DS1307_STATUS_INVALID_DATA,
    DS1307_STATUS_VERIFY_FAILED
} DS1307_Status_t;

/* API tuong thich nguoc voi project tham khao HeNhungIT4210_L5 */
bool DS1307_IsReady(void);
bool DS1307_ReadTime(DS1307_Time_t *time);
bool DS1307_SetTime(const DS1307_Time_t *time);
bool DS1307_ApplyTimePresetOnce(const DS1307_Time_t *time,
                                uint8_t preset_id,
                                bool *was_applied);
bool DS1307_InitializeIfNeeded(const DS1307_Time_t *initial_time,
                               bool *was_initialized);

/* API bo sung phuc vu chan doan, xu ly loi va test phan cung */
bool DS1307_IsValidTime(const DS1307_Time_t *time);
bool DS1307_ReadRawRegisters(uint8_t data[7]);
bool DS1307_IsClockHalted(bool *halted);
bool DS1307_RecoverI2CBus(void);

DS1307_Status_t DS1307_GetLastStatus(void);
HAL_StatusTypeDef DS1307_GetLastHalStatus(void);
uint32_t DS1307_GetLastHalError(void);
const char *DS1307_StatusToString(DS1307_Status_t status);

bool DS1307_FormatTime(const DS1307_Time_t *time, char *buffer, size_t buffer_size);
bool DS1307_FormatDate(const DS1307_Time_t *time, char *buffer, size_t buffer_size);

#ifdef __cplusplus
}
#endif

#endif /* DS1307_H */
