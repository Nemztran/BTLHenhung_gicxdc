#include "mq6.h"

#include <math.h>
#include <stddef.h>

#define MQ6_ADC_MAX      4095.0f
#define MQ6_VREF         3.3f
#define MQ6_VC           5.0f
#define MQ6_R_TOP        18000.0f
#define MQ6_R_BOTTOM     10000.0f
#define MQ6_RL           10000.0f
#define MQ6_R0           3665.0f
#define MQ6_CURVE_M      (-0.766f)
#define MQ6_CURVE_B      1.319f
#define MQ6_V_LOW_ERR    0.15f
#define MQ6_V_MARGIN     0.02f

uint16_t MQ6_Average(const uint16_t *samples, uint32_t count)
{
    if (samples == NULL || count == 0) {
        return 0;
    }

    uint32_t sum = 0;
    for (uint32_t i = 0; i < count; ++i) {
        sum += samples[i];
    }
    return (uint16_t)(sum / count);
}

static float MQ6_AdcToVoltage(uint16_t adc_raw)
{
    return ((float)adc_raw / MQ6_ADC_MAX) * MQ6_VREF;
}

static float MQ6_SensorVoltage(float adc_voltage)
{
    return adc_voltage * (MQ6_R_TOP + MQ6_R_BOTTOM) / MQ6_R_BOTTOM;
}

static float MQ6_CalcRs(float sensor_voltage)
{
    return MQ6_RL * (MQ6_VC - sensor_voltage) / sensor_voltage;
}

static float MQ6_CalcPpm(float rs_ohm)
{
    const float ratio = rs_ohm / MQ6_R0;
    return powf(10.0f, (log10f(ratio) - MQ6_CURVE_B) / MQ6_CURVE_M);
}

void MQ6_Process(uint16_t adc_raw, MQ6_Result_t *result)
{
    if (result == NULL) {
        return;
    }

    const float adc_voltage = MQ6_AdcToVoltage(adc_raw);
    const float sensor_voltage = MQ6_SensorVoltage(adc_voltage);

    result->adc_raw = adc_raw;
    result->adc_voltage_mv = (uint16_t)(adc_voltage * 1000.0f);
    result->sensor_voltage_mv = (uint16_t)(sensor_voltage * 1000.0f);
    result->rs_ohm = 0.0f;
    result->ppm = 0.0f;
    result->valid = false;
    result->over_range = false;

    if (sensor_voltage < MQ6_V_LOW_ERR) {
        return;
    }

    if (sensor_voltage > MQ6_VC - MQ6_V_MARGIN) {
        result->ppm = MQ6_PPM_MAX;
        result->valid = true;
        result->over_range = true;
        return;
    }

    result->rs_ohm = MQ6_CalcRs(sensor_voltage);

    if (result->rs_ohm <= 0.0f) {
        return;
    }

    const float ppm = MQ6_CalcPpm(result->rs_ohm);

    if (ppm <= 0.0f) {
        return;
    }

    result->valid = true;
    result->over_range = ppm > MQ6_PPM_MAX;
    result->ppm = result->over_range ? MQ6_PPM_MAX : ppm;
}