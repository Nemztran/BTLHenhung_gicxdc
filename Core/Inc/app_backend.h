#ifndef APP_BACKEND_H
#define APP_BACKEND_H

#ifdef __cplusplus
extern "C"
{
#endif

#include <stdbool.h>
#include <stdint.h>

#define APP_DEFAULT_THRESHOLD_1    1000U
#define APP_DEFAULT_THRESHOLD_2    2000U
#define APP_THRESHOLD_MAX          9999U
#define APP_GRAPH_HISTORY_CAPACITY 120U
#define APP_RFID_MAX_UID_SIZE      10U
#define APP_RFID_MAX_ALLOWED_CARDS 8U

typedef enum
{
    GAS_LEVEL_SAFE = 0,
    GAS_LEVEL_WARNING,
    GAS_LEVEL_DANGER,
    GAS_LEVEL_SENSOR_ERROR
} GasLevel_t;

typedef enum
{
    APP_UI_EVENT_NONE = 0,
    APP_UI_EVENT_SHORT_PRESS,
    APP_UI_EVENT_SETTINGS
} AppUiEvent_t;

typedef enum
{
    RFID_STATUS_IDLE = 0,
    RFID_STATUS_WAITING,
    RFID_STATUS_AUTHORIZED,
    RFID_STATUS_DENIED,
    RFID_STATUS_ERROR
} RfidAuthStatus_t;

typedef struct
{
    uint8_t uid[APP_RFID_MAX_UID_SIZE];
    uint8_t size;
} AppRfidUid_t;

typedef struct
{
    uint16_t adc_raw;
    uint16_t adc_voltage_mv;
    uint16_t mq6_voltage_mv;
    uint16_t ppm;

    uint16_t threshold_1;
    uint16_t threshold_2;

    GasLevel_t gas_level;

    uint8_t hour;
    uint8_t minute;
    uint8_t second;

    uint8_t date;
    uint8_t month;
    uint8_t year;

    bool rtc_ok;
    bool mq6_ok;
    bool mq6_over_range;
    bool rc522_ok;
    bool rfid_authorized;
    RfidAuthStatus_t rfid_status;

    uint32_t graph_seq;
} AppSnapshot_t;

void AppBackend_Init(void);
void AppBackend_Tick(uint32_t now_ms);

void AppBackend_GetSnapshot(AppSnapshot_t *snapshot);
AppUiEvent_t AppBackend_GetAndClearUiEvent(void);

bool AppBackend_SetThresholds(uint16_t threshold_1, uint16_t threshold_2);
void AppBackend_SetSettingsVisible(bool visible);

uint16_t AppBackend_GetGraphHistory(uint16_t *out_ppm, uint16_t max_count);
bool AppBackend_SetAllowedUids(const AppRfidUid_t *uids, uint8_t count);

GasLevel_t AppBackend_ClassifyGasLevel(uint16_t ppm,
                                       uint16_t threshold_1,
                                       uint16_t threshold_2,
                                       bool sensor_valid,
                                       bool over_range);

#ifdef __cplusplus
}
#endif

#endif /* APP_BACKEND_H */
