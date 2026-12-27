#include "mfrc522.h"

#include <stdio.h>
#include <string.h>

extern SPI_HandleTypeDef hspi4;

/* =========================================================
 * Thanh ghi MFRC522
 * ========================================================= */
#define MFRC522_REG_COMMAND          0x01U
#define MFRC522_REG_COM_I_EN         0x02U
#define MFRC522_REG_DIV_I_EN         0x03U
#define MFRC522_REG_COM_IRQ          0x04U
#define MFRC522_REG_DIV_IRQ          0x05U
#define MFRC522_REG_ERROR            0x06U
#define MFRC522_REG_STATUS1          0x07U
#define MFRC522_REG_STATUS2          0x08U
#define MFRC522_REG_FIFO_DATA        0x09U
#define MFRC522_REG_FIFO_LEVEL       0x0AU
#define MFRC522_REG_CONTROL          0x0CU
#define MFRC522_REG_BIT_FRAMING      0x0DU
#define MFRC522_REG_COLL             0x0EU

#define MFRC522_REG_MODE             0x11U
#define MFRC522_REG_TX_MODE          0x12U
#define MFRC522_REG_RX_MODE          0x13U
#define MFRC522_REG_TX_CONTROL       0x14U
#define MFRC522_REG_TX_ASK           0x15U

#define MFRC522_REG_CRC_RESULT_H     0x21U
#define MFRC522_REG_CRC_RESULT_L     0x22U
#define MFRC522_REG_MOD_WIDTH        0x24U

#define MFRC522_REG_RF_CFG           0x26U
#define MFRC522_REG_T_MODE           0x2AU
#define MFRC522_REG_T_PRESCALER      0x2BU
#define MFRC522_REG_T_RELOAD_H       0x2CU
#define MFRC522_REG_T_RELOAD_L       0x2DU

#define MFRC522_REG_VERSION          0x37U

/* =========================================================
 * Lenh MFRC522
 * ========================================================= */
#define MFRC522_CMD_IDLE             0x00U
#define MFRC522_CMD_CALC_CRC         0x03U
#define MFRC522_CMD_TRANSCEIVE       0x0CU
#define MFRC522_CMD_SOFT_RESET       0x0FU

/* =========================================================
 * Lenh PICC / ISO 14443-A
 * ========================================================= */
#define PICC_CMD_REQA                0x26U
#define PICC_CMD_WUPA                0x52U
#define PICC_CMD_ANTICOLL_CL1        0x93U
#define PICC_CMD_ANTICOLL_CL2        0x95U
#define PICC_CMD_ANTICOLL_CL3        0x97U
#define PICC_CMD_CASCADE_TAG         0x88U
#define PICC_CMD_HALT                0x50U

static MFRC522_Error_t mfrc522_last_error = MFRC522_ERR_NONE;
static HAL_StatusTypeDef mfrc522_last_hal_status = HAL_OK;

static void MFRC522_SetError(MFRC522_Error_t err, HAL_StatusTypeDef hal_st)
{
    mfrc522_last_error = err;
    mfrc522_last_hal_status = hal_st;
}

/* =========================================================
 * Dieu khien chan CS (PE4) va RST (PE3)
 * ========================================================= */
static void MFRC522_Select(void)
{
    HAL_GPIO_WritePin(RC522_CS_GPIO_Port, RC522_CS_Pin, GPIO_PIN_RESET);
}

static void MFRC522_Unselect(void)
{
    HAL_GPIO_WritePin(RC522_CS_GPIO_Port, RC522_CS_Pin, GPIO_PIN_SET);
}

static void MFRC522_ResetPinLow(void)
{
    HAL_GPIO_WritePin(RC522_RST_GPIO_Port, RC522_RST_Pin, GPIO_PIN_RESET);
}

static void MFRC522_ResetPinHigh(void)
{
    HAL_GPIO_WritePin(RC522_RST_GPIO_Port, RC522_RST_Pin, GPIO_PIN_SET);
}

/* =========================================================
 * Truy cap thanh ghi SPI co kiem tra loi
 * ========================================================= */
static bool MFRC522_WriteRegister(uint8_t reg, uint8_t value)
{
    uint8_t data[2];
    /* Bit 7 = 0 khi ghi, bit 0 = 0 theo dac ta MFRC522. */
    data[0] = (uint8_t)((reg << 1U) & 0x7EU);
    data[1] = value;

    MFRC522_Select();
    const HAL_StatusTypeDef st = HAL_SPI_Transmit(&hspi4,
                                                  data,
                                                  2U,
                                                  MFRC522_SPI_TIMEOUT_MS);
    MFRC522_Unselect();

    if (st != HAL_OK)
    {
        MFRC522_SetError(MFRC522_ERR_SPI, st);
        return false;
    }

    return true;
}

static bool MFRC522_ReadRegisterChecked(uint8_t reg, uint8_t *value)
{
    if (value == NULL)
    {
        MFRC522_SetError(MFRC522_ERR_INVALID_PARAM, HAL_ERROR);
        return false;
    }

    /* Bit 7 = 1 khi doc, bit 0 = 0 theo dac ta MFRC522. */
    uint8_t tx[2];
    uint8_t rx[2] = {0U, 0U};
    tx[0] = (uint8_t)(((reg << 1U) & 0x7EU) | 0x80U);
    tx[1] = 0x00U;

    MFRC522_Select();
    const HAL_StatusTypeDef st = HAL_SPI_TransmitReceive(&hspi4,
                                                         tx,
                                                         rx,
                                                         2U,
                                                         MFRC522_SPI_TIMEOUT_MS);
    MFRC522_Unselect();

    if (st != HAL_OK)
    {
        MFRC522_SetError(MFRC522_ERR_SPI, st);
        return false;
    }

    *value = rx[1];
    return true;
}

static bool MFRC522_SetBitMask(uint8_t reg, uint8_t mask)
{
    uint8_t value = 0U;
    if (!MFRC522_ReadRegisterChecked(reg, &value))
    {
        return false;
    }
    return MFRC522_WriteRegister(reg, (uint8_t)(value | mask));
}

static bool MFRC522_ClearBitMask(uint8_t reg, uint8_t mask)
{
    uint8_t value = 0U;
    if (!MFRC522_ReadRegisterChecked(reg, &value))
    {
        return false;
    }
    return MFRC522_WriteRegister(reg, (uint8_t)(value & (uint8_t)(~mask)));
}

/* =========================================================
 * Dieu khien Antenna va Reset
 * ========================================================= */
static bool MFRC522_AntennaOn(void)
{
    uint8_t value = 0U;
    if (!MFRC522_ReadRegisterChecked(MFRC522_REG_TX_CONTROL, &value))
    {
        return false;
    }

    if ((value & 0x03U) != 0x03U)
    {
        return MFRC522_SetBitMask(MFRC522_REG_TX_CONTROL, 0x03U);
    }

    return true;
}

static bool MFRC522_AntennaOff(void)
{
    return MFRC522_ClearBitMask(MFRC522_REG_TX_CONTROL, 0x03U);
}

static bool MFRC522_SoftReset(void)
{
    if (!MFRC522_WriteRegister(MFRC522_REG_COMMAND, MFRC522_CMD_SOFT_RESET))
    {
        return false;
    }
    HAL_Delay(50U);
    return true;
}

static void MFRC522_HardwareReset(void)
{
    MFRC522_ResetPinLow();
    HAL_Delay(2U);
    MFRC522_ResetPinHigh();
    HAL_Delay(50U);
}

/* =========================================================
 * Tinh CRC_A bang phan cung MFRC522 (cho SELECT & HALT)
 * ========================================================= */
static bool MFRC522_CalculateCRC(const uint8_t *data,
                                 uint8_t length,
                                 uint8_t crc_out[2])
{
    if ((data == NULL) || (length == 0U) || (crc_out == NULL))
    {
        MFRC522_SetError(MFRC522_ERR_INVALID_PARAM, HAL_ERROR);
        return false;
    }

    if (!MFRC522_WriteRegister(MFRC522_REG_COMMAND, MFRC522_CMD_IDLE) ||
        !MFRC522_WriteRegister(MFRC522_REG_DIV_IRQ, 0x04U) ||
        !MFRC522_SetBitMask(MFRC522_REG_FIFO_LEVEL, 0x80U))
    {
        return false;
    }

    for (uint8_t i = 0U; i < length; i++)
    {
        if (!MFRC522_WriteRegister(MFRC522_REG_FIFO_DATA, data[i]))
        {
            return false;
        }
    }

    if (!MFRC522_WriteRegister(MFRC522_REG_COMMAND, MFRC522_CMD_CALC_CRC))
    {
        return false;
    }

    for (uint16_t attempt = 0U; attempt < 500U; attempt++)
    {
        uint8_t div_irq = 0U;
        if (!MFRC522_ReadRegisterChecked(MFRC522_REG_DIV_IRQ, &div_irq))
        {
            return false;
        }
        if ((div_irq & 0x04U) != 0U)
        {
            (void)MFRC522_WriteRegister(MFRC522_REG_COMMAND, MFRC522_CMD_IDLE);
            if (!MFRC522_ReadRegisterChecked(MFRC522_REG_CRC_RESULT_L, &crc_out[0]) ||
                !MFRC522_ReadRegisterChecked(MFRC522_REG_CRC_RESULT_H, &crc_out[1]))
            {
                return false;
            }
            return true;
        }
    }

    (void)MFRC522_WriteRegister(MFRC522_REG_COMMAND, MFRC522_CMD_IDLE);
    MFRC522_SetError(MFRC522_ERR_TIMEOUT, HAL_OK);
    return false;
}

/* =========================================================
 * Transceive ISO 14443-A
 * ========================================================= */
static bool MFRC522_Transceive(const uint8_t *send_data,
                               uint8_t send_length,
                               uint8_t *receive_data,
                               uint8_t *receive_length,
                               uint16_t *receive_bits,
                               uint8_t tx_last_bits)
{
    uint8_t irq = 0U;
    uint8_t error = 0U;
    uint8_t fifo_level = 0U;
    uint8_t control = 0U;
    uint16_t timeout = 2000U;

    if ((send_data == NULL) || (send_length == 0U))
    {
        MFRC522_SetError(MFRC522_ERR_INVALID_PARAM, HAL_ERROR);
        return false;
    }

    if (!MFRC522_WriteRegister(MFRC522_REG_COMMAND, MFRC522_CMD_IDLE) ||
        !MFRC522_WriteRegister(MFRC522_REG_COM_IRQ, 0x7FU) ||
        !MFRC522_SetBitMask(MFRC522_REG_FIFO_LEVEL, 0x80U))
    {
        return false;
    }

    for (uint8_t i = 0U; i < send_length; i++)
    {
        if (!MFRC522_WriteRegister(MFRC522_REG_FIFO_DATA, send_data[i]))
        {
            return false;
        }
    }

    if (!MFRC522_WriteRegister(MFRC522_REG_BIT_FRAMING, (uint8_t)(tx_last_bits & 0x07U)) ||
        !MFRC522_WriteRegister(MFRC522_REG_COMMAND, MFRC522_CMD_TRANSCEIVE) ||
        !MFRC522_SetBitMask(MFRC522_REG_BIT_FRAMING, 0x80U))
    {
        return false;
    }

    do
    {
        if (!MFRC522_ReadRegisterChecked(MFRC522_REG_COM_IRQ, &irq))
        {
            return false;
        }
        timeout--;
    } while ((timeout > 0U) &&
             ((irq & 0x30U) == 0U) &&
             ((irq & 0x01U) == 0U));

    (void)MFRC522_ClearBitMask(MFRC522_REG_BIT_FRAMING, 0x80U);

    if ((timeout == 0U) || ((irq & 0x01U) != 0U))
    {
        MFRC522_SetError(MFRC522_ERR_TIMEOUT, HAL_OK);
        return false;
    }

    if (!MFRC522_ReadRegisterChecked(MFRC522_REG_ERROR, &error))
    {
        return false;
    }

    if ((error & 0x08U) != 0U)
    {
        MFRC522_SetError(MFRC522_ERR_COLLISION, HAL_OK);
        return false;
    }

    if ((error & 0x13U) != 0U)
    {
        MFRC522_SetError(MFRC522_ERR_PROTOCOL, HAL_OK);
        return false;
    }

    if ((receive_data != NULL) && (receive_length != NULL))
    {
        if (!MFRC522_ReadRegisterChecked(MFRC522_REG_FIFO_LEVEL, &fifo_level))
        {
            return false;
        }

        if (fifo_level > *receive_length)
        {
            fifo_level = *receive_length;
        }
        *receive_length = fifo_level;

        for (uint8_t i = 0U; i < fifo_level; i++)
        {
            if (!MFRC522_ReadRegisterChecked(MFRC522_REG_FIFO_DATA, &receive_data[i]))
            {
                return false;
            }
        }

        if (receive_bits != NULL)
        {
            if (!MFRC522_ReadRegisterChecked(MFRC522_REG_CONTROL, &control))
            {
                return false;
            }
            control &= 0x07U;
            if ((control != 0U) && (fifo_level != 0U))
            {
                *receive_bits = (uint16_t)(((uint16_t)(fifo_level - 1U) * 8U) + control);
            }
            else
            {
                *receive_bits = (uint16_t)((uint16_t)fifo_level * 8U);
            }
        }
    }

    MFRC522_SetError(MFRC522_ERR_NONE, HAL_OK);
    return true;
}

static bool MFRC522_Request(uint8_t request_mode)
{
    uint8_t response[2] = {0U, 0U};
    uint8_t response_length = sizeof(response);
    uint16_t response_bits = 0U;

    /* REQA / WUPA truyen khung 7 bit. */
    if (!MFRC522_Transceive(&request_mode,
                            1U,
                            response,
                            &response_length,
                            &response_bits,
                            7U))
    {
        return false;
    }

    /* ATQA phai co dung 16 bit. */
    if (response_bits != 16U)
    {
        MFRC522_SetError(MFRC522_ERR_PROTOCOL, HAL_OK);
        return false;
    }

    return true;
}

static bool MFRC522_AnticollisionCL(uint8_t cascade_cmd, uint8_t uid_bcc[5])
{
    uint8_t command[2] = {cascade_cmd, 0x20U};
    uint8_t response_length = 5U;
    uint16_t response_bits = 0U;

    if (!MFRC522_ClearBitMask(MFRC522_REG_COLL, 0x80U))
    {
        return false;
    }

    if (!MFRC522_Transceive(command,
                            2U,
                            uid_bcc,
                            &response_length,
                            &response_bits,
                            0U))
    {
        return false;
    }

    if ((response_length != 5U) || (response_bits != 40U))
    {
        MFRC522_SetError(MFRC522_ERR_PROTOCOL, HAL_OK);
        return false;
    }

    const uint8_t bcc = (uint8_t)(uid_bcc[0] ^ uid_bcc[1] ^ uid_bcc[2] ^ uid_bcc[3]);
    if (bcc != uid_bcc[4])
    {
        MFRC522_SetError(MFRC522_ERR_BCC, HAL_OK);
        return false;
    }

    return true;
}

static bool MFRC522_SelectCL(uint8_t cascade_cmd,
                             const uint8_t uid_bcc[5],
                             uint8_t *sak)
{
    uint8_t frame[9];
    uint8_t response[3] = {0U, 0U, 0U};
    uint8_t response_length = sizeof(response);
    uint16_t response_bits = 0U;
    uint8_t expected_crc[2] = {0U, 0U};

    frame[0] = cascade_cmd;
    frame[1] = 0x70U;
    memcpy(&frame[2], uid_bcc, 5U);

    if (!MFRC522_CalculateCRC(frame, 7U, &frame[7]))
    {
        return false;
    }

    if (!MFRC522_Transceive(frame,
                            9U,
                            response,
                            &response_length,
                            &response_bits,
                            0U))
    {
        return false;
    }

    if ((response_length != 3U) || (response_bits != 24U))
    {
        MFRC522_SetError(MFRC522_ERR_PROTOCOL, HAL_OK);
        return false;
    }

    if (!MFRC522_CalculateCRC(response, 1U, expected_crc))
    {
        return false;
    }

    if ((response[1] != expected_crc[0]) || (response[2] != expected_crc[1]))
    {
        MFRC522_SetError(MFRC522_ERR_CRC, HAL_OK);
        return false;
    }

    if (sak != NULL)
    {
        *sak = response[0];
    }

    return true;
}

/* =========================================================
 * API cong khai
 * ========================================================= */
uint8_t MFRC522_ReadVersion(void)
{
    uint8_t version = 0U;
    if (!MFRC522_ReadRegisterChecked(MFRC522_REG_VERSION, &version))
    {
        return 0x00U;
    }
    return version;
}

bool MFRC522_CheckConnection(void)
{
    uint8_t version = 0U;
    if (!MFRC522_ReadRegisterChecked(MFRC522_REG_VERSION, &version))
    {
        return false;
    }

    /*
     * 0x91: MFRC522 v1.0, 0x92: MFRC522 v2.0, mot so clone (FM17522) co gia tri 0x88.
     * 0x00 va 0xFF hau nhu luon do loi day noi SPI, nguon 3.3V hoac chan CS/RST.
     */
    if ((version == 0x00U) || (version == 0xFFU))
    {
        MFRC522_SetError(MFRC522_ERR_BAD_VERSION, HAL_OK);
        return false;
    }

    MFRC522_SetError(MFRC522_ERR_NONE, HAL_OK);
    return true;
}

bool MFRC522_Init(void)
{
    MFRC522_Unselect();
    MFRC522_ResetPinHigh();
    HAL_Delay(5U);

    MFRC522_HardwareReset();

    if (!MFRC522_SoftReset())
    {
        return false;
    }

    /* Timer 25 ms: TAuto=1, TPrescaler=0x0D3E, Reload=30 */
    if (!MFRC522_WriteRegister(MFRC522_REG_T_MODE, 0x8DU) ||
        !MFRC522_WriteRegister(MFRC522_REG_T_PRESCALER, 0x3EU) ||
        !MFRC522_WriteRegister(MFRC522_REG_T_RELOAD_L, 30U) ||
        !MFRC522_WriteRegister(MFRC522_REG_T_RELOAD_H, 0U) ||
        !MFRC522_WriteRegister(MFRC522_REG_TX_ASK, 0x40U) ||
        !MFRC522_WriteRegister(MFRC522_REG_MODE, 0x3DU) ||
        !MFRC522_WriteRegister(MFRC522_REG_RF_CFG, 0x70U))
    {
        return false;
    }

    if (!MFRC522_AntennaOff())
    {
        return false;
    }
    HAL_Delay(1U);
    if (!MFRC522_AntennaOn())
    {
        return false;
    }
    HAL_Delay(5U);

    return MFRC522_CheckConnection();
}

bool MFRC522_IsCardPresent(void)
{
    if (!MFRC522_CheckConnection())
    {
        return false;
    }

    if (MFRC522_Request(PICC_CMD_REQA))
    {
        return true;
    }

    if (mfrc522_last_error == MFRC522_ERR_SPI)
    {
        return false;
    }

    if (MFRC522_Request(PICC_CMD_WUPA))
    {
        return true;
    }

    if (mfrc522_last_error == MFRC522_ERR_TIMEOUT)
    {
        MFRC522_SetError(MFRC522_ERR_NO_CARD, HAL_OK);
    }
    return false;
}

bool MFRC522_ReadCard(MFRC522_Card_t *card)
{
    static const uint8_t cascade_cmds[3] = {
        PICC_CMD_ANTICOLL_CL1,
        PICC_CMD_ANTICOLL_CL2,
        PICC_CMD_ANTICOLL_CL3
    };
    uint8_t uid_bcc[5] = {0U};
    uint8_t offset = 0U;
    uint8_t sak = 0U;

    if (card == NULL)
    {
        MFRC522_SetError(MFRC522_ERR_INVALID_PARAM, HAL_ERROR);
        return false;
    }

    memset(card, 0, sizeof(*card));

    if (!MFRC522_IsCardPresent())
    {
        return false;
    }

    for (uint8_t level = 0U; level < 3U; level++)
    {
        const uint8_t cmd = cascade_cmds[level];

        if (!MFRC522_AnticollisionCL(cmd, uid_bcc))
        {
            return false;
        }

        if (!MFRC522_SelectCL(cmd, uid_bcc, &sak))
        {
            return false;
        }

        if ((uid_bcc[0] == PICC_CMD_CASCADE_TAG) && (level < 2U))
        {
            /* Cascade tag: UID tiep tuc o muc ke tiep (7 byte hoac 10 byte). */
            card->uid[offset++] = uid_bcc[1];
            card->uid[offset++] = uid_bcc[2];
            card->uid[offset++] = uid_bcc[3];
        }
        else
        {
            card->uid[offset++] = uid_bcc[0];
            card->uid[offset++] = uid_bcc[1];
            card->uid[offset++] = uid_bcc[2];
            card->uid[offset++] = uid_bcc[3];
            break;
        }

        /* Bit 2 cua SAK = 0 bao hieu da hoan tat UID. */
        if ((sak & 0x04U) == 0U)
        {
            break;
        }
    }

    uint8_t or_all = 0U;
    for (uint8_t i = 0U; i < offset; i++)
    {
        or_all |= card->uid[i];
    }
    if (or_all == 0U)
    {
        memset(card, 0, sizeof(*card));
        MFRC522_SetError(MFRC522_ERR_ZERO_UID, HAL_OK);
        return false;
    }

    card->uid_size = offset;
    card->sak = sak;
    card->valid = true;

    MFRC522_SetError(MFRC522_ERR_NONE, HAL_OK);
    return true;
}

void MFRC522_Halt(void)
{
    uint8_t frame[4] = {PICC_CMD_HALT, 0x00U, 0x00U, 0x00U};
    uint8_t response[1] = {0U};
    uint8_t response_length = sizeof(response);
    uint16_t response_bits = 0U;

    if (!MFRC522_CalculateCRC(frame, 2U, &frame[2]))
    {
        return;
    }

    /* Theo ISO 14443-A, the khong phan hoi khi HLTA thanh cong -> timeout la binh thuong. */
    (void)MFRC522_Transceive(frame,
                             4U,
                             response,
                             &response_length,
                             &response_bits,
                             0U);
}

MFRC522_Error_t MFRC522_GetLastError(void)
{
    return mfrc522_last_error;
}

HAL_StatusTypeDef MFRC522_GetLastHalStatus(void)
{
    return mfrc522_last_hal_status;
}

const char *MFRC522_ErrorToString(MFRC522_Error_t error)
{
    switch (error)
    {
        case MFRC522_ERR_NONE:          return "NONE";
        case MFRC522_ERR_INVALID_PARAM: return "INVALID_PARAM";
        case MFRC522_ERR_SPI:           return "SPI_ERROR";
        case MFRC522_ERR_BAD_VERSION:   return "BAD_VERSION";
        case MFRC522_ERR_NO_CARD:       return "NO_CARD";
        case MFRC522_ERR_TIMEOUT:       return "TIMEOUT";
        case MFRC522_ERR_COLLISION:     return "COLLISION";
        case MFRC522_ERR_PROTOCOL:      return "PROTOCOL_ERROR";
        case MFRC522_ERR_CRC:           return "CRC_ERROR";
        case MFRC522_ERR_BCC:           return "BCC_ERROR";
        case MFRC522_ERR_ZERO_UID:      return "ZERO_UID";
        default:                        return "UNKNOWN";
    }
}

bool MFRC522_FormatUid(const MFRC522_Card_t *card,
                       char *buffer,
                       size_t buffer_size)
{
    if ((card == NULL) || (!card->valid) || (buffer == NULL) || (buffer_size == 0U) ||
        (card->uid_size == 0U) || (card->uid_size > MFRC522_MAX_UID_SIZE))
    {
        return false;
    }

    size_t pos = 0U;
    for (uint8_t i = 0U; i < card->uid_size; i++)
    {
        const int written = snprintf(buffer + pos,
                                     buffer_size - pos,
                                     (i == 0U) ? "%02X" : ":%02X",
                                     (unsigned int)card->uid[i]);
        if ((written < 0) || ((size_t)written >= (buffer_size - pos)))
        {
            buffer[0] = '\0';
            return false;
        }
        pos += (size_t)written;
    }

    return true;
}

bool MFRC522_UidEquals(const MFRC522_Card_t *card,
                       const uint8_t *uid,
                       uint8_t uid_size)
{
    if ((card == NULL) || (!card->valid) || (uid == NULL) ||
        (card->uid_size == 0U) || (card->uid_size != uid_size))
    {
        return false;
    }

    return memcmp(card->uid, uid, uid_size) == 0;
}
