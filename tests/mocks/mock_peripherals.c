#include "mock_peripherals.h"

#include <string.h>

GPIO_TypeDef MOCK_GPIOA = { 1U };
GPIO_TypeDef MOCK_GPIOE = { 2U };
GPIO_TypeDef MOCK_GPIOG = { 3U };

UART_HandleTypeDef huart1 = { .gState = HAL_UART_STATE_READY };
I2C_HandleTypeDef hi2c3 = { .instance = 3U };

MockPeripherals_t mock_hw;

void MockPeripherals_Reset(void)
{
    memset(&mock_hw, 0, sizeof(mock_hw));

    mock_hw.gas_init_ok = true;
    mock_hw.gas_read_ok = true;
    mock_hw.gas_adc_raw = 1000U;
    mock_hw.mq6_adc_mv = 805U;
    mock_hw.mq6_sensor_mv = 1610U;
    mock_hw.mq6_ppm = 500.0f;
    mock_hw.mq6_valid = true;
    mock_hw.mq6_over_range = false;

    mock_hw.rtc_ready = true;
    mock_hw.rtc_read_ok = true;
    mock_hw.rtc_time.year = 26U;
    mock_hw.rtc_time.month = 12U;
    mock_hw.rtc_time.date = 27U;
    mock_hw.rtc_time.hour = 14U;
    mock_hw.rtc_time.minute = 30U;
    mock_hw.rtc_time.second = 45U;

    mock_hw.rc522_init_ok = true;
    mock_hw.rc522_conn_ok = true;

    huart1.gState = HAL_UART_STATE_READY;
}

GPIO_PinState HAL_GPIO_ReadPin(GPIO_TypeDef *GPIOx, uint16_t GPIO_Pin)
{
    if (GPIOx == B1_USER_GPIO_Port && GPIO_Pin == B1_USER_Pin) {
        return mock_hw.button_pressed ? GPIO_PIN_SET : GPIO_PIN_RESET;
    }
    return GPIO_PIN_RESET;
}

void HAL_GPIO_WritePin(GPIO_TypeDef *GPIOx, uint16_t GPIO_Pin, GPIO_PinState PinState)
{
    const bool high = (PinState == GPIO_PIN_SET);

    if (GPIOx == LED_GREEN_GPIO_Port && GPIO_Pin == LED_GREEN_Pin) {
        mock_hw.led_green_on = high;
    } else if (GPIOx == LED_RED_GPIO_Port && GPIO_Pin == LED_RED_Pin) {
        mock_hw.led_red_on = high;
    } else if (GPIOx == RC522_CS_GPIO_Port && GPIO_Pin == RC522_CS_Pin) {
        mock_hw.rc522_cs_high = high;
    } else if (GPIOx == RC522_RST_GPIO_Port && GPIO_Pin == RC522_RST_Pin) {
        mock_hw.rc522_rst_high = high;
    }
}

HAL_StatusTypeDef HAL_UART_Transmit_DMA(UART_HandleTypeDef *huart,
                                        const uint8_t *pData,
                                        uint16_t Size)
{
    if (huart == NULL || pData == NULL || huart->gState != HAL_UART_STATE_READY) {
        return HAL_BUSY;
    }

    mock_hw.uart_dma_tx_count++;

    uint16_t copy_len = Size;
    if (copy_len >= sizeof(mock_hw.uart_last_frame)) {
        copy_len = (uint16_t)(sizeof(mock_hw.uart_last_frame) - 1U);
    }
    memcpy(mock_hw.uart_last_frame, pData, copy_len);
    mock_hw.uart_last_frame[copy_len] = '\0';

    return HAL_OK;
}

HAL_StatusTypeDef HAL_UART_Transmit(UART_HandleTypeDef *huart,
                                    const uint8_t *pData,
                                    uint16_t Size,
                                    uint32_t Timeout)
{
    (void)huart;
    (void)pData;
    (void)Size;
    (void)Timeout;
    mock_hw.uart_blocking_tx_count++;
    return HAL_OK;
}

bool GasSensor_Init(void)
{
    return mock_hw.gas_init_ok;
}

bool GasSensor_GetFilteredAdc(uint16_t *adc_average)
{
    if (adc_average == NULL || !mock_hw.gas_read_ok) {
        return false;
    }
    *adc_average = mock_hw.gas_adc_raw;
    return true;
}

void MQ6_Process(uint16_t adc_raw, MQ6_Result_t *result)
{
    if (result == NULL) {
        return;
    }
    result->adc_raw = adc_raw;
    result->adc_voltage_mv = mock_hw.mq6_adc_mv;
    result->sensor_voltage_mv = mock_hw.mq6_sensor_mv;
    result->rs_ohm = 10000.0f;
    result->ratio = 1.0f;
    result->ppm = mock_hw.mq6_ppm;
    result->valid = mock_hw.mq6_valid;
    result->over_range = mock_hw.mq6_over_range;
}

bool DS1307_IsReady(void)
{
    return mock_hw.rtc_ready;
}

bool DS1307_ReadTime(DS1307_Time_t *time)
{
    if (time == NULL || !mock_hw.rtc_read_ok) {
        return false;
    }
    *time = mock_hw.rtc_time;
    return true;
}

bool DS1307_SetTime(const DS1307_Time_t *time)
{
    if (time == NULL || !mock_hw.rtc_ready) {
        return false;
    }
    mock_hw.rtc_time = *time;
    return true;
}

bool DS1307_ApplyTimePresetOnce(const DS1307_Time_t *time,
                                uint8_t preset_id,
                                bool *was_applied)
{
    (void)time;
    (void)preset_id;
    if (was_applied != NULL) {
        *was_applied = false;
    }
    return mock_hw.rtc_ready;
}

bool MFRC522_Init(void)
{
    return mock_hw.rc522_init_ok;
}

bool MFRC522_CheckConnection(void)
{
    return mock_hw.rc522_conn_ok;
}

bool MFRC522_IsCardPresent(void)
{
    return mock_hw.rc522_card_present;
}

bool MFRC522_ReadCard(MFRC522_Card_t *card)
{
    if (card == NULL || !mock_hw.rc522_card_present) {
        return false;
    }
    *card = mock_hw.rc522_card;
    return true;
}

void MFRC522_Halt(void)
{
    mock_hw.rc522_halt_count++;
}
