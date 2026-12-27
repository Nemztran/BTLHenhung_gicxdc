#ifndef GAS_SENSOR_H
#define GAS_SENSOR_H

#ifdef __cplusplus
extern "C"
{
#endif

#include <stdbool.h>
#include <stdint.h>

/*
 * Giao diện thu mẫu ADC1 + DMA do Mạnh phụ trách.
 * Backend gọi non-blocking ở mỗi chu kỳ cảm biến (100 ms), không polling ADC trực tiếp.
 */
bool GasSensor_Init(void);
bool GasSensor_GetFilteredAdc(uint16_t *adc_average);

#ifdef __cplusplus
}
#endif

#endif /* GAS_SENSOR_H */
