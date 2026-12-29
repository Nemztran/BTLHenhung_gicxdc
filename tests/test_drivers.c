#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "main.h"
#include "ds1307.h"
#include "mfrc522.h"
#include "rfid_auth.h"
#include "i2c_scanner.h"
#include "peripheral_test.h"

/* =====================================================================
 * Mock HAL globals & state
 * ===================================================================== */
GPIO_TypeDef MOCK_GPIOA;
GPIO_TypeDef MOCK_GPIOE;
GPIO_TypeDef MOCK_GPIOG;

I2C_HandleTypeDef hi2c3;
SPI_HandleTypeDef hspi4;
UART_HandleTypeDef huart1;

static uint32_t mock_tick = 0U;
static char uart_log[8192];
static size_t uart_log_len = 0U;

/* Mock I2C (DS1307 64-byte register/RAM space) */
static bool mock_ds1307_present = true;
static bool mock_stmpe811_present = true;
static bool mock_at24c32_present = true;
static HAL_StatusTypeDef mock_i2c_force_error = HAL_OK;
static uint32_t mock_i2c_err_code = HAL_I2C_ERROR_NONE;
static uint8_t mock_ds1307_mem[64];
static uint32_t mock_i2c_reinit_count = 0U;

/* Mock SPI / MFRC522 */
static uint8_t mock_rc_regs[64];
static uint8_t mock_rc_fifo[64];
static uint8_t mock_rc_fifo_len = 0U;
static uint8_t mock_rc_fifo_pos = 0U;
static HAL_StatusTypeDef mock_spi_force_error = HAL_OK;
static bool mock_rc_card_present = false;
static uint8_t mock_rc_card_uid[10];
static uint8_t mock_rc_card_uid_len = 0U;
static bool mock_rc_halt_seen = false;
static uint8_t mock_rc_halt_frame[4];
static uint8_t mock_rc_stage = 0U; /* 0=idle, 1=CL1 done, 2=CL2 done */
static GPIO_PinState mock_b1_state = GPIO_PIN_RESET;
static GPIO_PinState mock_cs_state = GPIO_PIN_SET;
static GPIO_PinState mock_rst_state = GPIO_PIN_SET;

static void mock_crc16_a(const uint8_t *data, uint8_t len, uint8_t out[2])
{
    uint16_t crc = 0x6363U;
    for (uint8_t i = 0U; i < len; i++)
    {
        uint8_t b = (uint8_t)(data[i] ^ (uint8_t)(crc & 0xFFU));
        b = (uint8_t)(b ^ (uint8_t)(b << 4U));
        crc = (uint16_t)((crc >> 8U) ^ ((uint16_t)b << 8U) ^ ((uint16_t)b << 3U) ^ ((uint16_t)b >> 4U));
    }
    out[0] = (uint8_t)(crc & 0xFFU);
    out[1] = (uint8_t)((crc >> 8U) & 0xFFU);
}

static void reset_mocks(void)
{
    mock_tick = 0U;
    uart_log_len = 0U;
    uart_log[0] = '\0';

    mock_ds1307_present = true;
    mock_stmpe811_present = true;
    mock_at24c32_present = true;
    mock_i2c_force_error = HAL_OK;
    mock_i2c_err_code = HAL_I2C_ERROR_NONE;
    memset(mock_ds1307_mem, 0, sizeof(mock_ds1307_mem));
    mock_i2c_reinit_count = 0U;

    memset(mock_rc_regs, 0, sizeof(mock_rc_regs));
    mock_rc_regs[0x37] = 0x92U; /* MFRC522 v2.0 */
    memset(mock_rc_fifo, 0, sizeof(mock_rc_fifo));
    mock_rc_fifo_len = 0U;
    mock_rc_fifo_pos = 0U;
    mock_spi_force_error = HAL_OK;
    mock_rc_card_present = false;
    mock_rc_card_uid_len = 0U;
    mock_rc_halt_seen = false;
    memset(mock_rc_halt_frame, 0, sizeof(mock_rc_halt_frame));
    mock_rc_stage = 0U;
    mock_b1_state = GPIO_PIN_RESET;
    mock_cs_state = GPIO_PIN_SET;
    mock_rst_state = GPIO_PIN_SET;
}

/* =====================================================================
 * Mock HAL implementations
 * ===================================================================== */
void HAL_Delay(uint32_t Delay) { mock_tick += Delay; }
uint32_t HAL_GetTick(void) { return mock_tick; }

HAL_StatusTypeDef HAL_I2C_Init(I2C_HandleTypeDef *hi2c)
{
    (void)hi2c;
    mock_i2c_reinit_count++;
    return HAL_OK;
}
HAL_StatusTypeDef HAL_I2C_DeInit(I2C_HandleTypeDef *hi2c) { (void)hi2c; return HAL_OK; }
HAL_StatusTypeDef HAL_I2CEx_ConfigAnalogFilter(I2C_HandleTypeDef *hi2c, uint32_t f) { (void)hi2c; (void)f; return HAL_OK; }
HAL_StatusTypeDef HAL_I2CEx_ConfigDigitalFilter(I2C_HandleTypeDef *hi2c, uint32_t f) { (void)hi2c; (void)f; return HAL_OK; }

HAL_StatusTypeDef HAL_I2C_IsDeviceReady(I2C_HandleTypeDef *hi2c,
                                        uint16_t DevAddress,
                                        uint32_t Trials,
                                        uint32_t Timeout)
{
    (void)hi2c; (void)Trials; (void)Timeout;
    if (mock_i2c_force_error != HAL_OK)
    {
        return mock_i2c_force_error;
    }
    const uint8_t addr7 = (uint8_t)(DevAddress >> 1U);
    if ((addr7 == 0x68U && mock_ds1307_present) ||
        (addr7 == 0x41U && mock_stmpe811_present) ||
        (addr7 == 0x50U && mock_at24c32_present))
    {
        mock_i2c_err_code = HAL_I2C_ERROR_NONE;
        return HAL_OK;
    }
    mock_i2c_err_code = HAL_I2C_ERROR_AF;
    return HAL_ERROR;
}

HAL_StatusTypeDef HAL_I2C_Mem_Read(I2C_HandleTypeDef *hi2c,
                                   uint16_t DevAddress,
                                   uint16_t MemAddress,
                                   uint16_t MemAddSize,
                                   uint8_t *pData,
                                   uint16_t Size,
                                   uint32_t Timeout)
{
    (void)hi2c; (void)MemAddSize; (void)Timeout;
    if (mock_i2c_force_error != HAL_OK)
    {
        return mock_i2c_force_error;
    }
    if ((DevAddress != (0x68U << 1U)) || !mock_ds1307_present || (MemAddress + Size > sizeof(mock_ds1307_mem)))
    {
        mock_i2c_err_code = HAL_I2C_ERROR_AF;
        return HAL_ERROR;
    }
    memcpy(pData, &mock_ds1307_mem[MemAddress], Size);
    mock_i2c_err_code = HAL_I2C_ERROR_NONE;
    return HAL_OK;
}

HAL_StatusTypeDef HAL_I2C_Mem_Write(I2C_HandleTypeDef *hi2c,
                                    uint16_t DevAddress,
                                    uint16_t MemAddress,
                                    uint16_t MemAddSize,
                                    uint8_t *pData,
                                    uint16_t Size,
                                    uint32_t Timeout)
{
    (void)hi2c; (void)MemAddSize; (void)Timeout;
    if (mock_i2c_force_error != HAL_OK)
    {
        return mock_i2c_force_error;
    }
    if ((DevAddress != (0x68U << 1U)) || !mock_ds1307_present || (MemAddress + Size > sizeof(mock_ds1307_mem)))
    {
        mock_i2c_err_code = HAL_I2C_ERROR_AF;
        return HAL_ERROR;
    }
    memcpy(&mock_ds1307_mem[MemAddress], pData, Size);
    mock_i2c_err_code = HAL_I2C_ERROR_NONE;
    return HAL_OK;
}

uint32_t HAL_I2C_GetError(I2C_HandleTypeDef *hi2c) { (void)hi2c; return mock_i2c_err_code; }

static void mock_rc_handle_transceive(void)
{
    mock_rc_regs[0x06] = 0x00U; /* ErrorReg */
    mock_rc_regs[0x0C] = 0x00U; /* ControlReg (RxLastBits=0) */

    if (!mock_rc_card_present)
    {
        mock_rc_regs[0x04] = 0x01U; /* TimerIRq = timeout */
        mock_rc_fifo_len = 0U;
        mock_rc_fifo_pos = 0U;
        return;
    }

    const uint8_t cmd = mock_rc_fifo[0];
    if ((mock_rc_fifo_len == 1U) && (cmd == 0x26U || cmd == 0x52U))
    {
        /* REQA / WUPA -> ATQA 2 bytes */
        mock_rc_fifo[0] = 0x04U;
        mock_rc_fifo[1] = 0x00U;
        mock_rc_fifo_len = 2U;
        mock_rc_fifo_pos = 0U;
        mock_rc_regs[0x04] = 0x30U; /* RxIRq | IdleIRq */
        mock_rc_stage = 0U;
        return;
    }
    if ((mock_rc_fifo_len == 2U) && (cmd == 0x93U) && (mock_rc_fifo[1] == 0x20U))
    {
        if (mock_rc_card_uid_len == 4U)
        {
            memcpy(mock_rc_fifo, mock_rc_card_uid, 4U);
        }
        else
        {
            mock_rc_fifo[0] = 0x88U; /* Cascade tag */
            mock_rc_fifo[1] = mock_rc_card_uid[0];
            mock_rc_fifo[2] = mock_rc_card_uid[1];
            mock_rc_fifo[3] = mock_rc_card_uid[2];
        }
        mock_rc_fifo[4] = (uint8_t)(mock_rc_fifo[0] ^ mock_rc_fifo[1] ^ mock_rc_fifo[2] ^ mock_rc_fifo[3]);
        mock_rc_fifo_len = 5U;
        mock_rc_fifo_pos = 0U;
        mock_rc_regs[0x04] = 0x30U;
        mock_rc_stage = 1U;
        return;
    }
    if ((mock_rc_fifo_len == 2U) && (cmd == 0x95U) && (mock_rc_fifo[1] == 0x20U))
    {
        mock_rc_fifo[0] = mock_rc_card_uid[3];
        mock_rc_fifo[1] = mock_rc_card_uid[4];
        mock_rc_fifo[2] = mock_rc_card_uid[5];
        mock_rc_fifo[3] = mock_rc_card_uid[6];
        mock_rc_fifo[4] = (uint8_t)(mock_rc_fifo[0] ^ mock_rc_fifo[1] ^ mock_rc_fifo[2] ^ mock_rc_fifo[3]);
        mock_rc_fifo_len = 5U;
        mock_rc_fifo_pos = 0U;
        mock_rc_regs[0x04] = 0x30U;
        mock_rc_stage = 2U;
        return;
    }
    if ((mock_rc_fifo_len == 9U) && (cmd == 0x93U || cmd == 0x95U) && (mock_rc_fifo[1] == 0x70U))
    {
        uint8_t sak = 0x08U; /* Mifare 1K complete */
        if ((cmd == 0x93U) && (mock_rc_card_uid_len > 4U))
        {
            sak = 0x04U; /* UID incomplete, continue CL2 */
        }
        uint8_t crc[2];
        mock_crc16_a(&sak, 1U, crc);
        mock_rc_fifo[0] = sak;
        mock_rc_fifo[1] = crc[0];
        mock_rc_fifo[2] = crc[1];
        mock_rc_fifo_len = 3U;
        mock_rc_fifo_pos = 0U;
        mock_rc_regs[0x04] = 0x30U;
        return;
    }
    if ((mock_rc_fifo_len == 4U) && (cmd == 0x50U) && (mock_rc_fifo[1] == 0x00U))
    {
        mock_rc_halt_seen = true;
        memcpy(mock_rc_halt_frame, mock_rc_fifo, 4U);
        mock_rc_regs[0x04] = 0x01U; /* HLTA receives no reply */
        mock_rc_fifo_len = 0U;
        mock_rc_fifo_pos = 0U;
        return;
    }

    mock_rc_regs[0x04] = 0x01U;
}

static void mock_rc_write_reg(uint8_t reg, uint8_t val)
{
    reg &= 0x3FU;
    if (reg == 0x09U) /* FIFODataReg */
    {
        if (mock_rc_fifo_len < sizeof(mock_rc_fifo))
        {
            mock_rc_fifo[mock_rc_fifo_len++] = val;
        }
        return;
    }
    if (reg == 0x0AU && (val & 0x80U)) /* FlushBuffer */
    {
        mock_rc_fifo_len = 0U;
        mock_rc_fifo_pos = 0U;
        return;
    }
    if (reg == 0x01U) /* CommandReg */
    {
        mock_rc_regs[reg] = val;
        if (val == 0x03U) /* CalcCRC */
        {
            uint8_t crc[2];
            mock_crc16_a(mock_rc_fifo, mock_rc_fifo_len, crc);
            mock_rc_regs[0x22] = crc[0];
            mock_rc_regs[0x21] = crc[1];
            mock_rc_regs[0x05] |= 0x04U; /* DivIrq CRCIrq */
        }
        return;
    }
    if (reg == 0x0DU && (val & 0x80U)) /* StartSend */
    {
        mock_rc_regs[reg] = val;
        mock_rc_handle_transceive();
        return;
    }
    if (reg == 0x04U) /* ComIrq clear */
    {
        mock_rc_regs[reg] &= (uint8_t)(~val);
        return;
    }
    if (reg == 0x05U) /* DivIrq clear */
    {
        mock_rc_regs[reg] &= (uint8_t)(~val);
        return;
    }
    mock_rc_regs[reg] = val;
}

static uint8_t mock_rc_read_reg(uint8_t reg)
{
    reg &= 0x3FU;
    if (reg == 0x0AU) /* FIFOLevelReg */
    {
        return (uint8_t)(mock_rc_fifo_len - mock_rc_fifo_pos);
    }
    if (reg == 0x09U) /* FIFODataReg */
    {
        if (mock_rc_fifo_pos < mock_rc_fifo_len)
        {
            return mock_rc_fifo[mock_rc_fifo_pos++];
        }
        return 0U;
    }
    return mock_rc_regs[reg];
}

HAL_StatusTypeDef HAL_SPI_Transmit(SPI_HandleTypeDef *hspi, uint8_t *pData, uint16_t Size, uint32_t Timeout)
{
    (void)hspi; (void)Timeout;
    if (mock_spi_force_error != HAL_OK)
    {
        return mock_spi_force_error;
    }
    assert(mock_cs_state == GPIO_PIN_RESET);
    if (Size == 2U && ((pData[0] & 0x80U) == 0U))
    {
        mock_rc_write_reg((uint8_t)((pData[0] >> 1U) & 0x3FU), pData[1]);
    }
    return HAL_OK;
}

HAL_StatusTypeDef HAL_SPI_TransmitReceive(SPI_HandleTypeDef *hspi,
                                          uint8_t *pTxData,
                                          uint8_t *pRxData,
                                          uint16_t Size,
                                          uint32_t Timeout)
{
    (void)hspi; (void)Timeout;
    if (mock_spi_force_error != HAL_OK)
    {
        return mock_spi_force_error;
    }
    assert(mock_cs_state == GPIO_PIN_RESET);
    assert(Size == 2U);
    pRxData[0] = 0U;
    pRxData[1] = mock_rc_read_reg((uint8_t)((pTxData[0] >> 1U) & 0x3FU));
    return HAL_OK;
}

void HAL_GPIO_WritePin(GPIO_TypeDef *GPIOx, uint16_t GPIO_Pin, GPIO_PinState PinState)
{
    if (GPIOx == RC522_CS_GPIO_Port && GPIO_Pin == RC522_CS_Pin)
    {
        mock_cs_state = PinState;
    }
    else if (GPIOx == RC522_RST_GPIO_Port && GPIO_Pin == RC522_RST_Pin)
    {
        mock_rst_state = PinState;
    }
    else
    {
        (void)GPIOx; (void)GPIO_Pin; (void)PinState;
    }
}

GPIO_PinState HAL_GPIO_ReadPin(GPIO_TypeDef *GPIOx, uint16_t GPIO_Pin)
{
    if (GPIOx == B1_USER_GPIO_Port && GPIO_Pin == B1_USER_Pin)
    {
        return mock_b1_state;
    }
    return GPIO_PIN_RESET;
}

HAL_StatusTypeDef HAL_UART_Transmit(UART_HandleTypeDef *huart, uint8_t *pData, uint16_t Size, uint32_t Timeout)
{
    (void)huart; (void)Timeout;
    if (uart_log_len + Size < sizeof(uart_log))
    {
        memcpy(&uart_log[uart_log_len], pData, Size);
        uart_log_len += Size;
        uart_log[uart_log_len] = '\0';
    }
    return HAL_OK;
}

/* =====================================================================
 * Unit Tests
 * ===================================================================== */
static void test_ds1307(void)
{
    reset_mocks();
    DS1307_Time_t t = { 59U, 59U, 23U, 7U, 29U, 2U, 24U }; /* nam nhuan 2024 */
    DS1307_Time_t out;
    bool halted = false;
    bool applied = false;
    char sbuf[16];

    assert(DS1307_IsValidTime(&t));
    DS1307_Time_t bad_leap = { 0U, 0U, 0U, 1U, 29U, 2U, 26U }; /* 2026 khong nhuan */
    assert(!DS1307_IsValidTime(&bad_leap));
    DS1307_Time_t bad_feb = { 0U, 0U, 0U, 1U, 30U, 2U, 24U };
    assert(!DS1307_IsValidTime(&bad_feb));

    /* Set & read back 24h mode */
    assert(DS1307_SetTime(&t));
    assert(DS1307_GetLastStatus() == DS1307_STATUS_OK);
    assert(DS1307_IsClockHalted(&halted) && !halted);
    assert(DS1307_ReadTime(&out));
    assert(out.hour == 23U && out.minute == 59U && out.second == 59U);
    assert(out.date == 29U && out.month == 2U && out.year == 24U);
    assert(DS1307_FormatTime(&out, sbuf, sizeof(sbuf)) && strcmp(sbuf, "23:59:59") == 0);
    assert(DS1307_FormatDate(&out, sbuf, sizeof(sbuf)) && strcmp(sbuf, "29/02/2024") == 0);

    /* Clock Halted detection */
    mock_ds1307_mem[0] |= 0x80U;
    assert(DS1307_IsClockHalted(&halted) && halted);
    assert(!DS1307_ReadTime(&out));
    assert(DS1307_GetLastStatus() == DS1307_STATUS_CLOCK_HALTED);

    /* 12-hour PM decoding: 02:30:15 PM -> 14:30:15 */
    mock_ds1307_mem[0] = 0x15U;
    mock_ds1307_mem[1] = 0x30U;
    mock_ds1307_mem[2] = 0x40U | 0x20U | 0x02U; /* 12h + PM + 2 */
    mock_ds1307_mem[3] = 0x07U;
    mock_ds1307_mem[4] = 0x26U;
    mock_ds1307_mem[5] = 0x12U;
    mock_ds1307_mem[6] = 0x26U;
    assert(DS1307_ReadTime(&out));
    assert(out.hour == 14U && out.minute == 30U && out.second == 15U);

    /* 12-hour AM 12:00:00 -> 00:00:00 */
    mock_ds1307_mem[2] = 0x40U | 0x12U; /* 12h + AM + 12 */
    assert(DS1307_ReadTime(&out));
    assert(out.hour == 0U);

    /* ApplyTimePresetOnce + reset persistence + recovery if CH=1 */
    memset(mock_ds1307_mem, 0, sizeof(mock_ds1307_mem));
    DS1307_Time_t preset = { 0U, 43U, 9U, 4U, 29U, 7U, 26U };
    assert(DS1307_ApplyTimePresetOnce(&preset, 0x01U, &applied) && applied);
    mock_ds1307_mem[0] = 0x55U; /* time moved forward */
    assert(DS1307_ApplyTimePresetOnce(&preset, 0x01U, &applied) && !applied);
    assert(DS1307_ReadTime(&out) && out.second == 55U);
    mock_ds1307_mem[0] |= 0x80U; /* battery lost -> CH=1 */
    assert(DS1307_ApplyTimePresetOnce(&preset, 0x01U, &applied) && applied);
    assert(DS1307_ReadTime(&out) && out.second == 0U);

    /* Disconnect & bus recovery */
    mock_ds1307_present = false;
    assert(!DS1307_IsReady());
    assert(DS1307_GetLastStatus() == DS1307_STATUS_NOT_CONNECTED);
    assert(!DS1307_ReadTime(&out));
    assert(DS1307_GetLastStatus() == DS1307_STATUS_I2C_ERROR);
    mock_ds1307_present = true;
    assert(DS1307_RecoverI2CBus());
    assert(mock_i2c_reinit_count == 1U);

    /* No UART spam from DS1307 driver */
    assert(uart_log_len == 0U);

    printf("[PASS] DS1307 unit tests\n");
}

static void test_mfrc522_and_auth(void)
{
    reset_mocks();
    MFRC522_Card_t card;
    char uid_buf[40];

    /* Init & version */
    assert(MFRC522_Init());
    assert(mock_rst_state == GPIO_PIN_SET);
    assert(mock_cs_state == GPIO_PIN_SET);
    assert(MFRC522_ReadVersion() == 0x92U);

    /* Whitelist starts empty (fail-closed) */
    RfidAuth_Init();
    assert(!RfidAuth_IsConfigured());

    /* 4-byte UID card */
    mock_rc_card_present = true;
    mock_rc_card_uid[0] = 0xA1U;
    mock_rc_card_uid[1] = 0xB2U;
    mock_rc_card_uid[2] = 0xC3U;
    mock_rc_card_uid[3] = 0xD4U;
    mock_rc_card_uid_len = 4U;

    assert(MFRC522_ReadCard(&card));
    assert(card.valid && card.uid_size == 4U && card.sak == 0x08U);
    assert(MFRC522_FormatUid(&card, uid_buf, sizeof(uid_buf)));
    assert(strcmp(uid_buf, "A1:B2:C3:D4") == 0);
    assert(!RfidAuth_IsAuthorized(&card)); /* empty whitelist must deny */

    /* Add card to whitelist and verify */
    const uint8_t admin_uid[4] = { 0xA1U, 0xB2U, 0xC3U, 0xD4U };
    assert(RfidAuth_AddCard(admin_uid, 4U, "ADMIN_1"));
    assert(RfidAuth_GetCount() == 1U);
    assert(RfidAuth_AddCard(admin_uid, 4U, "ADMIN_1_UPD")); /* dedupe */
    assert(RfidAuth_GetCount() == 1U);
    assert(RfidAuth_IsAuthorized(&card));
    assert(strcmp(RfidAuth_GetCardLabel(&card), "ADMIN_1_UPD") == 0);

    /* HALT must send 4-byte ISO 14443-A frame with CRC16 */
    MFRC522_Halt();
    assert(mock_rc_halt_seen);
    uint8_t expected_halt_crc[2];
    mock_crc16_a(mock_rc_halt_frame, 2U, expected_halt_crc);
    assert(mock_rc_halt_frame[2] == expected_halt_crc[0]);
    assert(mock_rc_halt_frame[3] == expected_halt_crc[1]);

    /* 7-byte UID cascade (CL1 + CL2) */
    const uint8_t uid7[7] = { 0x04U, 0x11U, 0x22U, 0x33U, 0x44U, 0x55U, 0x66U };
    memcpy(mock_rc_card_uid, uid7, 7U);
    mock_rc_card_uid_len = 7U;
    assert(MFRC522_ReadCard(&card));
    assert(card.valid && card.uid_size == 7U);
    assert(MFRC522_FormatUid(&card, uid_buf, sizeof(uid_buf)));
    assert(strcmp(uid_buf, "04:11:22:33:44:55:66") == 0);
    assert(!RfidAuth_IsAuthorized(&card));

    /* All-zero UID must be rejected */
    memset(mock_rc_card_uid, 0, 4U);
    mock_rc_card_uid_len = 4U;
    assert(!MFRC522_ReadCard(&card));
    assert(MFRC522_GetLastError() == MFRC522_ERR_ZERO_UID);

    /* No card */
    mock_rc_card_present = false;
    assert(!MFRC522_ReadCard(&card));
    assert(MFRC522_GetLastError() == MFRC522_ERR_NO_CARD);

    /* Bad version (disconnected MISO floating/pulled low) */
    mock_rc_regs[0x37] = 0xFFU;
    assert(!MFRC522_CheckConnection());
    assert(MFRC522_GetLastError() == MFRC522_ERR_BAD_VERSION);

    /* SPI hardware failure */
    mock_rc_regs[0x37] = 0x92U;
    mock_spi_force_error = HAL_TIMEOUT;
    assert(!MFRC522_CheckConnection());
    assert(MFRC522_GetLastError() == MFRC522_ERR_SPI);

    printf("[PASS] MFRC522 & RfidAuth unit tests\n");
}

static void test_scanner_and_bringup(void)
{
    reset_mocks();
    uint16_t found = I2C_Scanner_Run(&hi2c3, &huart1);
    assert(found == 3U);
    assert(strstr(uart_log, "STMPE811") != NULL);
    assert(strstr(uart_log, "AT24C32") != NULL);
    assert(strstr(uart_log, "DS1307") != NULL);

    reset_mocks();
    PeripheralTest_RunStartupChecks(&huart1, &hi2c3);
    assert(strstr(uart_log, "[RTC] PASS") != NULL);
    assert(strstr(uart_log, "[RFID] PASS") != NULL);
    assert(strstr(uart_log, "VersionReg=0x92") != NULL);

    PeripheralTest_PollRtc(&huart1, 1000U);
    assert(strstr(uart_log, "12:00:00 26/12/2026") != NULL);

    mock_ds1307_present = false;
    PeripheralTest_PollRtc(&huart1, 2000U);
    assert(strstr(uart_log, "[RTC] ERROR:") != NULL);

    mock_rc_card_present = true;
    mock_rc_card_uid[0] = 0xDEU;
    mock_rc_card_uid[1] = 0xADU;
    mock_rc_card_uid[2] = 0xBEU;
    mock_rc_card_uid[3] = 0xEFU;
    mock_rc_card_uid_len = 4U;
    PeripheralTest_PollRfid(&huart1, 200U);
    assert(strstr(uart_log, "UID=DE:AD:BE:EF") != NULL);
    assert(strstr(uart_log, "DENIED") != NULL);

    printf("[PASS] I2C scanner & PeripheralTest unit tests\n");
}

int main(void)
{
    test_ds1307();
    test_mfrc522_and_auth();
    test_scanner_and_bringup();
    printf("\nALL HOST UNIT TESTS PASSED!\n");
    return 0;
}
