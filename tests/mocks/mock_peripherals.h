#ifndef MOCK_PERIPHERALS_H
#define MOCK_PERIPHERALS_H

#ifdef __cplusplus
extern "C"
{
#endif

#include "ds1307.h"
#include "gas_sensor.h"
#include "main.h"
#include "mfrc522.h"
#include "mq6.h"

#include <stdbool.h>
#include <stdint.h>

typedef struct
{
    bool button_pressed;
    bool led_green_on;
    bool led_red_on;
    bool rc522_cs_high;
    bool rc522_rst_high;

    bool gas_init_ok;
    bool gas_read_ok;
    uint16_t gas_adc_raw;
    uint16_t mq6_adc_mv;
    uint16_t mq6_sensor_mv;
    float mq6_ppm;
    bool mq6_valid;
    bool mq6_over_range;

    bool rtc_ready;
    bool rtc_read_ok;
    DS1307_Time_t rtc_time;

    bool rc522_init_ok;
    bool rc522_conn_ok;
    bool rc522_card_present;
    MFRC522_Card_t rc522_card;
    uint32_t rc522_halt_count;

    uint32_t uart_dma_tx_count;
    uint32_t uart_blocking_tx_count;
    char uart_last_frame[256];
} MockPeripherals_t;

extern UART_HandleTypeDef huart1;
extern MockPeripherals_t mock_hw;

void MockPeripherals_Reset(void);

#ifdef __cplusplus
}
#endif

#endif /* MOCK_PERIPHERALS_H */
