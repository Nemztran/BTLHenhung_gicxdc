#ifndef MQ6_ADC_H
#define MQ6_ADC_H

#include <stdbool.h>
#include <stdint.h>

bool MQ6_ADC_Start(void);
bool MQ6_ADC_Read(uint16_t *average);

#endif