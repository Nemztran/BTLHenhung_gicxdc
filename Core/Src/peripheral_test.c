#include "peripheral_test.h"

#include "ds1307.h"
#include "i2c_scanner.h"
#include "mfrc522.h"
#include "rfid_auth.h"

#include <stdio.h>
#include <string.h>

static uint32_t last_rtc_poll_ms = 0U;
static uint32_t last_rfid_poll_ms = 0U;
static bool last_rtc_online = false;
static bool last_rfid_online = false;

static void Test_Print(UART_HandleTypeDef *huart, const char *msg)
{
    if ((huart == NULL) || (msg == NULL))
    {
        return;
    }
    (void)HAL_UART_Transmit(huart,
                            (uint8_t *)msg,
                            (uint16_t)strlen(msg),
                            200U);
}

void PeripheralTest_RunStartupChecks(UART_HandleTypeDef *huart,
                                     I2C_HandleTypeDef *hi2c)
{
    char buf[128];

    Test_Print(huart, "\r\n========================================\r\n");
    Test_Print(huart, "  HARDWARE BRING-UP TEST (KIEN)\r\n");
    Test_Print(huart, "========================================\r\n");

    /* 1. Quet bus I2C3 (kiem tra STMPE811 0x41, DS1307 0x68, AT24C32 0x50). */
    (void)I2C_Scanner_Run(hi2c, huart);

    /* 2. Kiem tra DS1307. */
    if (!DS1307_IsReady())
    {
        last_rtc_online = false;
        (void)snprintf(buf, sizeof(buf),
                       "[RTC] FAIL - Khong thay DS1307 (status=%s, hal_err=0x%08lX)\r\n",
                       DS1307_StatusToString(DS1307_GetLastStatus()),
                       (unsigned long)DS1307_GetLastHalError());
        Test_Print(huart, buf);
    }
    else
    {
        bool halted = false;
        bool initialized = false;
        const DS1307_Time_t default_time = {
            .second = 0U,
            .minute = 0U,
            .hour = 12U,
            .day_of_week = 7U,
            .date = 26U,
            .month = 12U,
            .year = 26U
        };

        last_rtc_online = true;
        if (DS1307_IsClockHalted(&halted))
        {
            (void)snprintf(buf, sizeof(buf),
                           "[RTC] DS1307 ready, CH=%u\r\n",
                           halted ? 1U : 0U);
            Test_Print(huart, buf);
        }

        if (DS1307_InitializeIfNeeded(&default_time, &initialized))
        {
            Test_Print(huart, initialized
                       ? "[RTC] PASS - Da khoi tao gio mac dinh lan dau (26/12/2026 12:00:00)\r\n"
                       : "[RTC] PASS - Gio dang chay hop le (duoc giu qua reset)\r\n");
        }
        else
        {
            (void)snprintf(buf, sizeof(buf),
                           "[RTC] FAIL - Khong khoi tao duoc DS1307 (%s)\r\n",
                           DS1307_StatusToString(DS1307_GetLastStatus()));
            Test_Print(huart, buf);
        }
    }

    /* 3. Kiem tra MFRC522 (SPI4 + PE3 RST + PE4 CS). */
    const bool rc_ok = MFRC522_Init();
    const uint8_t ver = MFRC522_ReadVersion();
    last_rfid_online = rc_ok;

    if (rc_ok)
    {
        (void)snprintf(buf, sizeof(buf),
                       "[RFID] PASS - MFRC522 ket noi OK, VersionReg=0x%02X\r\n",
                       (unsigned int)ver);
        Test_Print(huart, buf);
    }
    else
    {
        (void)snprintf(buf, sizeof(buf),
                       "[RFID] FAIL - VersionReg=0x%02X, err=%s\r\n",
                       (unsigned int)ver,
                       MFRC522_ErrorToString(MFRC522_GetLastError()));
        Test_Print(huart, buf);
    }

    /* 4. Kiem tra danh sach the duoc phep. */
    RfidAuth_Init();
    (void)snprintf(buf, sizeof(buf),
                   "[AUTH] Whitelist count = %u %s\r\n",
                   (unsigned int)RfidAuth_GetCount(),
                   RfidAuth_IsConfigured() ? "(OK)" : "(RONG - hay quet the de lay UID!)");
    Test_Print(huart, buf);

    /* 5. Kiem tra trang thai nut B1 hien tai. */
    const GPIO_PinState b1 = HAL_GPIO_ReadPin(B1_USER_GPIO_Port, B1_USER_Pin);
    (void)snprintf(buf, sizeof(buf),
                   "[GPIO] B1 (PA0) initial state = %s\r\n",
                   (b1 == GPIO_PIN_SET) ? "HIGH (pressed)" : "LOW (released)");
    Test_Print(huart, buf);

    Test_Print(huart, "========================================\r\n\r\n");
}

void PeripheralTest_PollRtc(UART_HandleTypeDef *huart, uint32_t now_ms)
{
    DS1307_Time_t time;
    char tbuf[12];
    char dbuf[16];
    char msg[128];

    if ((uint32_t)(now_ms - last_rtc_poll_ms) < 1000U)
    {
        return;
    }
    last_rtc_poll_ms = now_ms;

    if (!DS1307_ReadTime(&time))
    {
        if (last_rtc_online)
        {
            Test_Print(huart, "[RTC] WARN - Mat ket noi hoac du lieu loi!\r\n");
            last_rtc_online = false;
        }
        (void)snprintf(msg, sizeof(msg),
                       "[RTC] ERROR: %s (HAL_ERR=0x%08lX)\r\n",
                       DS1307_StatusToString(DS1307_GetLastStatus()),
                       (unsigned long)DS1307_GetLastHalError());
        Test_Print(huart, msg);

        if (DS1307_GetLastStatus() == DS1307_STATUS_I2C_ERROR)
        {
            (void)DS1307_RecoverI2CBus();
        }
        return;
    }

    if (!last_rtc_online)
    {
        Test_Print(huart, "[RTC] INFO - Ket noi DS1307 da phuc hoi.\r\n");
        last_rtc_online = true;
    }

    if (DS1307_FormatTime(&time, tbuf, sizeof(tbuf)) &&
        DS1307_FormatDate(&time, dbuf, sizeof(dbuf)))
    {
        (void)snprintf(msg, sizeof(msg),
                       "[RTC] %s %s (DOW=%u)\r\n",
                       tbuf, dbuf, (unsigned int)time.day_of_week);
        Test_Print(huart, msg);
    }
}

void PeripheralTest_PollRfid(UART_HandleTypeDef *huart, uint32_t now_ms)
{
    MFRC522_Card_t card;
    char uid_str[40];
    char msg[128];

    if ((uint32_t)(now_ms - last_rfid_poll_ms) < 200U)
    {
        return;
    }
    last_rfid_poll_ms = now_ms;

    if (!MFRC522_CheckConnection())
    {
        if (last_rfid_online)
        {
            (void)snprintf(msg, sizeof(msg),
                           "[RFID] WARN - Mat ket noi RC522 (err=%s). Thu khoi tao lai...\r\n",
                           MFRC522_ErrorToString(MFRC522_GetLastError()));
            Test_Print(huart, msg);
            last_rfid_online = false;
        }
        (void)MFRC522_Init();
        return;
    }

    if (!last_rfid_online)
    {
        (void)snprintf(msg, sizeof(msg),
                       "[RFID] INFO - RC522 ket noi lai OK (Version=0x%02X).\r\n",
                       (unsigned int)MFRC522_ReadVersion());
        Test_Print(huart, msg);
        last_rfid_online = true;
    }

    if (!MFRC522_ReadCard(&card))
    {
        const MFRC522_Error_t err = MFRC522_GetLastError();
        if ((err != MFRC522_ERR_NO_CARD) && (err != MFRC522_ERR_TIMEOUT))
        {
            (void)snprintf(msg, sizeof(msg),
                           "[RFID] READ ERR: %s\r\n",
                           MFRC522_ErrorToString(err));
            Test_Print(huart, msg);
        }
        return;
    }

    if (MFRC522_FormatUid(&card, uid_str, sizeof(uid_str)))
    {
        const bool authorized = RfidAuth_IsAuthorized(&card);
        const char *label = RfidAuth_GetCardLabel(&card);
        (void)snprintf(msg, sizeof(msg),
                       "[RFID] CARD UID=%s (%u bytes, SAK=0x%02X) -> %s%s%s\r\n",
                       uid_str,
                       (unsigned int)card.uid_size,
                       (unsigned int)card.sak,
                       authorized ? "AUTHORIZED" : "DENIED",
                       (label != NULL) ? " label=" : "",
                       (label != NULL) ? label : "");
        Test_Print(huart, msg);
    }

    MFRC522_Halt();
}

void PeripheralTest_TestGpioLeds(uint32_t duration_ms)
{
    const uint32_t start = HAL_GetTick();
    bool on = false;

    while ((uint32_t)(HAL_GetTick() - start) < duration_ms)
    {
        on = !on;
        HAL_GPIO_WritePin(LED_GREEN_GPIO_Port,
                          LED_GREEN_Pin,
                          on ? GPIO_PIN_SET : GPIO_PIN_RESET);
        HAL_GPIO_WritePin(LED_RED_GPIO_Port,
                          LED_RED_Pin,
                          on ? GPIO_PIN_RESET : GPIO_PIN_SET);
        HAL_Delay(200U);
    }

    HAL_GPIO_WritePin(LED_GREEN_GPIO_Port, LED_GREEN_Pin, GPIO_PIN_RESET);
    HAL_GPIO_WritePin(LED_RED_GPIO_Port, LED_RED_Pin, GPIO_PIN_RESET);
}
