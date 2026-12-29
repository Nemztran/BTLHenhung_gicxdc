#ifndef MOCK_PERIPHERALS_H
#define MOCK_PERIPHERALS_H

#ifdef __cplusplus
extern "C"
{
#endif

#include "ds1307.h"
#include "main.h"
#include "mfrc522.h"

#include <stdbool.h>
#include <stdint.h>

typedef struct
{
    bool button_pressed;
    bool led_green_on;
    bool led_red_on;
    bool rc522_cs_high;
    bool rc522_rst_high;

    bool adc_dma_start_ok;
    bool adc_dma_running;
    uint16_t *adc_dma_buf;
    uint32_t adc_dma_len;
    uint32_t adc_dma_start_count;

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

extern ADC_HandleTypeDef hadc1;
extern UART_HandleTypeDef huart1;
extern MockPeripherals_t mock_hw;

void MockPeripherals_Reset(void);
void MockPeripherals_FeedAdc(uint16_t raw_sample);

#ifdef __cplusplus
}
#endif

#endif /* MOCK_PERIPHERALS_H */
