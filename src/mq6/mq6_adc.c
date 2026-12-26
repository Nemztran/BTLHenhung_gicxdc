#include "mq6_adc.h"

#include "main.h"
#include "mq6.h"

#include <stddef.h>

extern ADC_HandleTypeDef hadc1;

static uint16_t adc_buffer[MQ6_SAMPLE_COUNT];
static volatile bool data_ready;

bool MQ6_ADC_Start(void)
{
    (void)HAL_ADC_Stop_DMA(&hadc1);
    CLEAR_BIT(hadc1.State, HAL_ADC_STATE_ERROR_DMA);
    data_ready = false;

    return HAL_ADC_Start_DMA(&hadc1, (uint32_t *)adc_buffer, MQ6_SAMPLE_COUNT) == HAL_OK;
}

bool MQ6_ADC_Read(uint16_t *average)
{
    if (average == NULL) {
        return false;
    }

    if (!data_ready) {
        (void)MQ6_ADC_Start();
        return false;
    }

    data_ready = false;
    *average = MQ6_Average(adc_buffer, MQ6_SAMPLE_COUNT);
    return true;
}

void HAL_ADC_ConvCpltCallback(ADC_HandleTypeDef *hadc)
{
    if (hadc->Instance == ADC1) {
        data_ready = true;
    }
}