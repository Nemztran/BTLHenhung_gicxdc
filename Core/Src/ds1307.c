#include "ds1307.h"

#include <stdio.h>
#include <string.h>

#if DS1307_ENABLE_UART_DEBUG
extern UART_HandleTypeDef huart1;
#endif

#define DS1307_ADDRESS_7BIT         0x68U
#define DS1307_ADDRESS              ((uint16_t)(DS1307_ADDRESS_7BIT << 1U))
#define DS1307_TIME_REGISTER        0x00U
#define DS1307_RAM_MARKER_REGISTER  0x08U
#define DS1307_CH_BIT               0x80U
#define DS1307_12H_MODE_BIT         0x40U
#define DS1307_PM_BIT               0x20U

static DS1307_Status_t ds1307_last_status = DS1307_STATUS_OK;
static HAL_StatusTypeDef ds1307_last_hal_status = HAL_OK;
static uint32_t ds1307_last_hal_error = HAL_I2C_ERROR_NONE;

static void DS1307_DebugPrint(const char *msg)
{
#if DS1307_ENABLE_UART_DEBUG
    if (msg != NULL)
    {
        (void)HAL_UART_Transmit(&huart1,
                                (uint8_t *)msg,
                                (uint16_t)strlen(msg),
                                50U);
    }
#else
    (void)msg;
#endif
}

static void DS1307_SetStatus(DS1307_Status_t status,
                             HAL_StatusTypeDef hal_status,
                             uint32_t hal_error)
{
    ds1307_last_status = status;
    ds1307_last_hal_status = hal_status;
    ds1307_last_hal_error = hal_error;
}

static uint8_t BCD_ToDecimal(uint8_t value)
{
    return (uint8_t)(((value >> 4U) * 10U) + (value & 0x0FU));
}

static uint8_t Decimal_ToBCD(uint8_t value)
{
    return (uint8_t)(((value / 10U) << 4U) | (value % 10U));
}

static bool BCD_IsValid(uint8_t value)
{
    return ((value & 0x0FU) <= 9U) && (((value >> 4U) & 0x0FU) <= 9U);
}

static bool IsLeapYear20xx(uint8_t year)
{
    /* Nam 2000..2099: moi nam chia het cho 4 deu la nam nhuan (2000 chia het 400). */
    return (year % 4U) == 0U;
}

static uint8_t DaysInMonth(uint8_t month, uint8_t year)
{
    static const uint8_t days_table[12] = {
        31U, 28U, 31U, 30U, 31U, 30U,
        31U, 31U, 30U, 31U, 30U, 31U
    };

    if ((month < 1U) || (month > 12U))
    {
        return 0U;
    }

    if ((month == 2U) && IsLeapYear20xx(year))
    {
        return 29U;
    }

    return days_table[month - 1U];
}

static bool DecodeRawTime(const uint8_t data[7], DS1307_Time_t *time, DS1307_Status_t *err)
{
    if ((data == NULL) || (time == NULL))
    {
        if (err != NULL)
        {
            *err = DS1307_STATUS_INVALID_PARAM;
        }
        return false;
    }

    /* Bit CH = 1 nghia la bo dao dong DS1307 dang dung (pin yeu hoac chua khoi tao). */
    if ((data[0] & DS1307_CH_BIT) != 0U)
    {
        if (err != NULL)
        {
            *err = DS1307_STATUS_CLOCK_HALTED;
        }
        return false;
    }

    if (!BCD_IsValid(data[0] & 0x7FU) ||
        !BCD_IsValid(data[1] & 0x7FU) ||
        !BCD_IsValid(data[3] & 0x07U) ||
        !BCD_IsValid(data[4] & 0x3FU) ||
        !BCD_IsValid(data[5] & 0x1FU) ||
        !BCD_IsValid(data[6]))
    {
        if (err != NULL)
        {
            *err = DS1307_STATUS_INVALID_DATA;
        }
        return false;
    }

    uint8_t hour_24 = 0U;
    if ((data[2] & DS1307_12H_MODE_BIT) != 0U)
    {
        /* Che do 12h: bit 5 = PM, bit 4..0 = gio BCD 1..12. */
        const uint8_t raw_h12 = (uint8_t)(data[2] & 0x1FU);
        if (!BCD_IsValid(raw_h12))
        {
            if (err != NULL)
            {
                *err = DS1307_STATUS_INVALID_DATA;
            }
            return false;
        }
        const uint8_t h12 = BCD_ToDecimal(raw_h12);
        if ((h12 < 1U) || (h12 > 12U))
        {
            if (err != NULL)
            {
                *err = DS1307_STATUS_INVALID_DATA;
            }
            return false;
        }
        const bool is_pm = ((data[2] & DS1307_PM_BIT) != 0U);
        if (h12 == 12U)
        {
            hour_24 = is_pm ? 12U : 0U;
        }
        else
        {
            hour_24 = is_pm ? (uint8_t)(h12 + 12U) : h12;
        }
    }
    else
    {
        /* Che do 24h: bit 5..0 = gio BCD 0..23. */
        const uint8_t raw_h24 = (uint8_t)(data[2] & 0x3FU);
        if (!BCD_IsValid(raw_h24))
        {
            if (err != NULL)
            {
                *err = DS1307_STATUS_INVALID_DATA;
            }
            return false;
        }
        hour_24 = BCD_ToDecimal(raw_h24);
    }

    DS1307_Time_t decoded;
    decoded.second = BCD_ToDecimal(data[0] & 0x7FU);
    decoded.minute = BCD_ToDecimal(data[1] & 0x7FU);
    decoded.hour = hour_24;
    decoded.day_of_week = BCD_ToDecimal(data[3] & 0x07U);
    decoded.date = BCD_ToDecimal(data[4] & 0x3FU);
    decoded.month = BCD_ToDecimal(data[5] & 0x1FU);
    decoded.year = BCD_ToDecimal(data[6]);

    if (!DS1307_IsValidTime(&decoded))
    {
        if (err != NULL)
        {
            *err = DS1307_STATUS_INVALID_DATA;
        }
        return false;
    }

    *time = decoded;
    if (err != NULL)
    {
        *err = DS1307_STATUS_OK;
    }
    return true;
}

bool DS1307_IsValidTime(const DS1307_Time_t *time)
{
    if (time == NULL)
    {
        return false;
    }

    if ((time->second > 59U) ||
        (time->minute > 59U) ||
        (time->hour > 23U) ||
        (time->day_of_week < 1U) || (time->day_of_week > 7U) ||
        (time->month < 1U) || (time->month > 12U) ||
        (time->year > 99U))
    {
        return false;
    }

    const uint8_t max_day = DaysInMonth(time->month, time->year);
    return (time->date >= 1U) && (time->date <= max_day);
}

bool DS1307_IsReady(void)
{
    const HAL_StatusTypeDef st = HAL_I2C_IsDeviceReady(&hi2c3,
                                                       DS1307_ADDRESS,
                                                       2U,
                                                       DS1307_I2C_TIMEOUT_MS);
    if (st != HAL_OK)
    {
        DS1307_SetStatus(DS1307_STATUS_NOT_CONNECTED, st, HAL_I2C_GetError(&hi2c3));
        return false;
    }

    DS1307_SetStatus(DS1307_STATUS_OK, HAL_OK, HAL_I2C_ERROR_NONE);
    return true;
}

bool DS1307_ReadRawRegisters(uint8_t data[7])
{
    if (data == NULL)
    {
        DS1307_SetStatus(DS1307_STATUS_INVALID_PARAM, HAL_ERROR, HAL_I2C_ERROR_NONE);
        return false;
    }

    const HAL_StatusTypeDef st = HAL_I2C_Mem_Read(&hi2c3,
                                                  DS1307_ADDRESS,
                                                  DS1307_TIME_REGISTER,
                                                  I2C_MEMADD_SIZE_8BIT,
                                                  data,
                                                  7U,
                                                  DS1307_I2C_TIMEOUT_MS);
    if (st != HAL_OK)
    {
        DS1307_SetStatus(DS1307_STATUS_I2C_ERROR, st, HAL_I2C_GetError(&hi2c3));
        return false;
    }

    DS1307_SetStatus(DS1307_STATUS_OK, HAL_OK, HAL_I2C_ERROR_NONE);
    return true;
}

bool DS1307_IsClockHalted(bool *halted)
{
    uint8_t reg0 = 0U;

    if (halted == NULL)
    {
        DS1307_SetStatus(DS1307_STATUS_INVALID_PARAM, HAL_ERROR, HAL_I2C_ERROR_NONE);
        return false;
    }

    const HAL_StatusTypeDef st = HAL_I2C_Mem_Read(&hi2c3,
                                                  DS1307_ADDRESS,
                                                  DS1307_TIME_REGISTER,
                                                  I2C_MEMADD_SIZE_8BIT,
                                                  &reg0,
                                                  1U,
                                                  DS1307_I2C_TIMEOUT_MS);
    if (st != HAL_OK)
    {
        DS1307_SetStatus(DS1307_STATUS_I2C_ERROR, st, HAL_I2C_GetError(&hi2c3));
        return false;
    }

    *halted = ((reg0 & DS1307_CH_BIT) != 0U);
    DS1307_SetStatus(DS1307_STATUS_OK, HAL_OK, HAL_I2C_ERROR_NONE);
    return true;
}

bool DS1307_ReadTime(DS1307_Time_t *time)
{
    uint8_t data[7] = {0U};
    DS1307_Status_t decode_err = DS1307_STATUS_OK;

    if (time == NULL)
    {
        DS1307_SetStatus(DS1307_STATUS_INVALID_PARAM, HAL_ERROR, HAL_I2C_ERROR_NONE);
        return false;
    }

    if (!DS1307_ReadRawRegisters(data))
    {
        DS1307_DebugPrint("[DS1307] I2C read error\r\n");
        return false;
    }

#if DS1307_ENABLE_UART_DEBUG
    {
        char dbg[64];
        (void)snprintf(dbg, sizeof(dbg),
                       "[DS1307] RAW=%02X %02X %02X %02X %02X %02X %02X\r\n",
                       data[0], data[1], data[2], data[3], data[4], data[5], data[6]);
        DS1307_DebugPrint(dbg);
    }
#endif

    if (!DecodeRawTime(data, time, &decode_err))
    {
        DS1307_SetStatus(decode_err, HAL_OK, HAL_I2C_ERROR_NONE);
        DS1307_DebugPrint("[DS1307] Invalid raw time or CH=1\r\n");
        return false;
    }

    DS1307_SetStatus(DS1307_STATUS_OK, HAL_OK, HAL_I2C_ERROR_NONE);
    return true;
}

bool DS1307_SetTime(const DS1307_Time_t *time)
{
    uint8_t data[7];

    if (!DS1307_IsValidTime(time))
    {
        DS1307_SetStatus(DS1307_STATUS_INVALID_PARAM, HAL_ERROR, HAL_I2C_ERROR_NONE);
        return false;
    }

    /* Bit 7 (CH) = 0 de bat bo dao dong; bit 6 = 0 de dung che do 24h. */
    data[0] = (uint8_t)(Decimal_ToBCD(time->second) & 0x7FU);
    data[1] = (uint8_t)(Decimal_ToBCD(time->minute) & 0x7FU);
    data[2] = (uint8_t)(Decimal_ToBCD(time->hour) & 0x3FU);
    data[3] = (uint8_t)(Decimal_ToBCD(time->day_of_week) & 0x07U);
    data[4] = (uint8_t)(Decimal_ToBCD(time->date) & 0x3FU);
    data[5] = (uint8_t)(Decimal_ToBCD(time->month) & 0x1FU);
    data[6] = Decimal_ToBCD(time->year);

    const HAL_StatusTypeDef st = HAL_I2C_Mem_Write(&hi2c3,
                                                   DS1307_ADDRESS,
                                                   DS1307_TIME_REGISTER,
                                                   I2C_MEMADD_SIZE_8BIT,
                                                   data,
                                                   sizeof(data),
                                                   DS1307_I2C_TIMEOUT_MS);
    if (st != HAL_OK)
    {
        DS1307_SetStatus(DS1307_STATUS_I2C_ERROR, st, HAL_I2C_GetError(&hi2c3));
        return false;
    }

    DS1307_SetStatus(DS1307_STATUS_OK, HAL_OK, HAL_I2C_ERROR_NONE);
    return true;
}

bool DS1307_ApplyTimePresetOnce(const DS1307_Time_t *time,
                                uint8_t preset_id,
                                bool *was_applied)
{
    const uint8_t expected_marker[5] = {
        0x47U, /* 'G' */
        0x41U, /* 'A' */
        0x53U, /* 'S' */
        0x52U, /* 'R' */
        preset_id
    };
    uint8_t stored_marker[sizeof(expected_marker)] = {0U};
    uint8_t verify_marker[sizeof(expected_marker)] = {0U};
    uint8_t raw_time[7] = {0U};
    DS1307_Time_t current_time;
    DS1307_Status_t decode_err = DS1307_STATUS_OK;

    if (!DS1307_IsValidTime(time) || (was_applied == NULL))
    {
        DS1307_SetStatus(DS1307_STATUS_INVALID_PARAM, HAL_ERROR, HAL_I2C_ERROR_NONE);
        return false;
    }

    *was_applied = false;

    HAL_StatusTypeDef st = HAL_I2C_Mem_Read(&hi2c3,
                                            DS1307_ADDRESS,
                                            DS1307_RAM_MARKER_REGISTER,
                                            I2C_MEMADD_SIZE_8BIT,
                                            stored_marker,
                                            sizeof(stored_marker),
                                            DS1307_I2C_TIMEOUT_MS);
    if (st != HAL_OK)
    {
        DS1307_SetStatus(DS1307_STATUS_I2C_ERROR, st, HAL_I2C_GetError(&hi2c3));
        return false;
    }

    /* Neu marker trung khop VA dong ho van dang chay hop le -> giu nguyen gio. */
    if (memcmp(stored_marker, expected_marker, sizeof(expected_marker)) == 0)
    {
        if (DS1307_ReadRawRegisters(raw_time) &&
            DecodeRawTime(raw_time, &current_time, &decode_err))
        {
            DS1307_SetStatus(DS1307_STATUS_OK, HAL_OK, HAL_I2C_ERROR_NONE);
            return true;
        }
        /* Neu marker con nhung CH=1 hoac gio loi (vd mat pin), tiep tuc ghi lai moc. */
    }

    if (!DS1307_SetTime(time))
    {
        return false;
    }

    st = HAL_I2C_Mem_Write(&hi2c3,
                           DS1307_ADDRESS,
                           DS1307_RAM_MARKER_REGISTER,
                           I2C_MEMADD_SIZE_8BIT,
                           (uint8_t *)expected_marker,
                           sizeof(expected_marker),
                           DS1307_I2C_TIMEOUT_MS);
    if (st != HAL_OK)
    {
        DS1307_SetStatus(DS1307_STATUS_I2C_ERROR, st, HAL_I2C_GetError(&hi2c3));
        return false;
    }

    /* Doc lai marker de xac nhan RAM du phong hoat dong binh thuong. */
    st = HAL_I2C_Mem_Read(&hi2c3,
                          DS1307_ADDRESS,
                          DS1307_RAM_MARKER_REGISTER,
                          I2C_MEMADD_SIZE_8BIT,
                          verify_marker,
                          sizeof(verify_marker),
                          DS1307_I2C_TIMEOUT_MS);
    if (st != HAL_OK)
    {
        DS1307_SetStatus(DS1307_STATUS_I2C_ERROR, st, HAL_I2C_GetError(&hi2c3));
        return false;
    }

    if (memcmp(verify_marker, expected_marker, sizeof(expected_marker)) != 0)
    {
        DS1307_SetStatus(DS1307_STATUS_VERIFY_FAILED, HAL_OK, HAL_I2C_ERROR_NONE);
        return false;
    }

    *was_applied = true;
    DS1307_SetStatus(DS1307_STATUS_OK, HAL_OK, HAL_I2C_ERROR_NONE);
    return true;
}

bool DS1307_InitializeIfNeeded(const DS1307_Time_t *initial_time,
                               bool *was_initialized)
{
    uint8_t data[7] = {0U};
    DS1307_Time_t decoded;
    DS1307_Status_t decode_err = DS1307_STATUS_OK;

    if (!DS1307_IsValidTime(initial_time) || (was_initialized == NULL))
    {
        DS1307_SetStatus(DS1307_STATUS_INVALID_PARAM, HAL_ERROR, HAL_I2C_ERROR_NONE);
        return false;
    }

    *was_initialized = false;

    if (!DS1307_ReadRawRegisters(data))
    {
        return false;
    }

    if (DecodeRawTime(data, &decoded, &decode_err))
    {
        DS1307_SetStatus(DS1307_STATUS_OK, HAL_OK, HAL_I2C_ERROR_NONE);
        return true;
    }

    if (!DS1307_SetTime(initial_time))
    {
        return false;
    }

    *was_initialized = true;
    DS1307_SetStatus(DS1307_STATUS_OK, HAL_OK, HAL_I2C_ERROR_NONE);
    return true;
}

bool DS1307_RecoverI2CBus(void)
{
    /*
     * Khi rut nong/cam lai DS1307 hoac nhieu bus, hi2c3 co the bi ket o trang thai
     * BUSY hoac BERR/ARLO. Reset ngoai vi I2C3 va khoi tao lai theo cau hinh cu.
     */
    (void)HAL_I2C_DeInit(&hi2c3);
    HAL_Delay(2U);

    if (HAL_I2C_Init(&hi2c3) != HAL_OK)
    {
        DS1307_SetStatus(DS1307_STATUS_I2C_ERROR, HAL_ERROR, HAL_I2C_GetError(&hi2c3));
        return false;
    }

    (void)HAL_I2CEx_ConfigAnalogFilter(&hi2c3, I2C_ANALOGFILTER_ENABLE);
    (void)HAL_I2CEx_ConfigDigitalFilter(&hi2c3, 0U);

    return DS1307_IsReady();
}

DS1307_Status_t DS1307_GetLastStatus(void)
{
    return ds1307_last_status;
}

HAL_StatusTypeDef DS1307_GetLastHalStatus(void)
{
    return ds1307_last_hal_status;
}

uint32_t DS1307_GetLastHalError(void)
{
    return ds1307_last_hal_error;
}

const char *DS1307_StatusToString(DS1307_Status_t status)
{
    switch (status)
    {
        case DS1307_STATUS_OK:            return "OK";
        case DS1307_STATUS_INVALID_PARAM: return "INVALID_PARAM";
        case DS1307_STATUS_NOT_CONNECTED: return "NOT_CONNECTED";
        case DS1307_STATUS_I2C_ERROR:     return "I2C_ERROR";
        case DS1307_STATUS_CLOCK_HALTED:  return "CLOCK_HALTED";
        case DS1307_STATUS_INVALID_DATA:  return "INVALID_DATA";
        case DS1307_STATUS_VERIFY_FAILED: return "VERIFY_FAILED";
        default:                          return "UNKNOWN";
    }
}

bool DS1307_FormatTime(const DS1307_Time_t *time, char *buffer, size_t buffer_size)
{
    if ((time == NULL) || (buffer == NULL) || (buffer_size < 9U))
    {
        return false;
    }

    const int len = snprintf(buffer,
                             buffer_size,
                             "%02u:%02u:%02u",
                             (unsigned int)time->hour,
                             (unsigned int)time->minute,
                             (unsigned int)time->second);
    return (len > 0) && ((size_t)len < buffer_size);
}

bool DS1307_FormatDate(const DS1307_Time_t *time, char *buffer, size_t buffer_size)
{
    if ((time == NULL) || (buffer == NULL) || (buffer_size < 11U))
    {
        return false;
    }

    const int len = snprintf(buffer,
                             buffer_size,
                             "%02u/%02u/20%02u",
                             (unsigned int)time->date,
                             (unsigned int)time->month,
                             (unsigned int)time->year);
    return (len > 0) && ((size_t)len < buffer_size);
}
