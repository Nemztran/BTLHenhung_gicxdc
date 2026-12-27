#ifndef MQ6_H
#define MQ6_H

#include <stdbool.h>
#include <stdint.h>

#define MQ6_SAMPLE_COUNT 32U
#define MQ6_PPM_MAX      9999.0f

typedef struct
{
    uint16_t adc_raw;
    uint16_t adc_voltage_mv;
    uint16_t sensor_voltage_mv;

    float rs_ohm;
    float ppm;

    bool valid;
    bool over_range;
} MQ6_Result_t;

uint16_t MQ6_Average(const uint16_t *samples, uint32_t count);
void MQ6_Process(uint16_t adc_raw, MQ6_Result_t *result);

#endif