#include "i2c_scanner.h"

#include <stdio.h>
#include <string.h>

static void Scanner_Print(UART_HandleTypeDef *huart, const char *text)
{
    if ((huart == NULL) || (text == NULL))
    {
        return;
    }

    (void)HAL_UART_Transmit(huart,
                            (uint8_t *)text,
                            (uint16_t)strlen(text),
                            200U);
}

static const char *Scanner_IdentifyAddress(uint8_t addr7)
{
    switch (addr7)
    {
        case 0x41U: return "STMPE811 (Touch controller on STM32F429I-DISC1)";
        case 0x50U: return "AT24C32 (EEPROM on Tiny RTC module)";
        case 0x57U: return "AT24C32 (EEPROM alt address)";
        case 0x68U: return "DS1307 RTC (or DS3231)";
        default:    return "Unknown device";
    }
}

uint16_t I2C_Scanner_Run(I2C_HandleTypeDef *hi2c,
                         UART_HandleTypeDef *huart)
{
    char message[128];
    uint16_t found_count = 0U;

    if ((hi2c == NULL) || (huart == NULL))
    {
        return 0U;
    }

    Scanner_Print(huart, "\r\n=== I2C3 SCAN START ===\r\n");

    for (uint16_t address = 0x03U; address <= 0x77U; address++)
    {
        const HAL_StatusTypeDef status = HAL_I2C_IsDeviceReady(hi2c,
                                                               (uint16_t)(address << 1U),
                                                               2U,
                                                               20U);

        if (status == HAL_OK)
        {
            found_count++;
            const int length = snprintf(message,
                                        sizeof(message),
                                        "  FOUND: 7BIT=0x%02X HAL=0x%02X  %s\r\n",
                                        (unsigned int)address,
                                        (unsigned int)(address << 1U),
                                        Scanner_IdentifyAddress((uint8_t)address));
            if (length > 0)
            {
                Scanner_Print(huart, message);
            }
        }
    }

    const uint32_t i2c_err = HAL_I2C_GetError(hi2c);
    (void)snprintf(message,
                   sizeof(message),
                   "=== I2C3 SCAN END: FOUND=%u LAST_ERR=0x%08lX ===\r\n\r\n",
                   (unsigned int)found_count,
                   (unsigned long)i2c_err);
    Scanner_Print(huart, message);

    return found_count;
}
