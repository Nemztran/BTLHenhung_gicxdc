#include "mock_peripherals.h"

#include <string.h>

GPIO_TypeDef MOCK_GPIOA = { 1U };
GPIO_TypeDef MOCK_GPIOE = { 2U };
GPIO_TypeDef MOCK_GPIOG = { 3U };
ADC_TypeDef MOCK_ADC1 = { 1U };

ADC_HandleTypeDef hadc1 = { .Instance = ADC1, .State = 0U };
UART_HandleTypeDef huart1 = { .gState = HAL_UART_STATE_READY };
I2C_HandleTypeDef hi2c3 = { .instance = 3U };

MockPeripherals_t mock_hw;

void MockPeripherals_Reset(void)
{
    memset(&mock_hw, 0, sizeof(mock_hw));

    mock_hw.adc_dma_start_ok = true;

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

    hadc1.Instance = ADC1;
    hadc1.State = 0U;
    huart1.gState = HAL_UART_STATE_READY;
}

void MockPeripherals_FeedAdc(uint16_t raw_sample)
{
    if (!mock_hw.adc_dma_running || mock_hw.adc_dma_buf == NULL || mock_hw.adc_dma_len == 0U) {
        return;
    }

    for (uint32_t i = 0U; i < mock_hw.adc_dma_len; i++) {
        mock_hw.adc_dma_buf[i] = raw_sample;
    }

    HAL_ADC_ConvCpltCallback(&hadc1);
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

HAL_StatusTypeDef HAL_ADC_Start_DMA(ADC_HandleTypeDef *hadc,
                                    uint32_t *pData,
                                    uint32_t Length)
{
    (void)hadc;
    mock_hw.adc_dma_start_count++;
    if (!mock_hw.adc_dma_start_ok || pData == NULL || Length == 0U) {
        mock_hw.adc_dma_running = false;
        return HAL_ERROR;
    }

    mock_hw.adc_dma_buf = (uint16_t *)pData;
    mock_hw.adc_dma_len = Length;
    mock_hw.adc_dma_running = true;
    return HAL_OK;
}

HAL_StatusTypeDef HAL_ADC_Stop_DMA(ADC_HandleTypeDef *hadc)
{
    (void)hadc;
    mock_hw.adc_dma_running = false;
    return HAL_OK;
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
