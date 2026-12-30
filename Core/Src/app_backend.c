#include "app_backend.h"

#include "ds1307.h"
#include "main.h"
#include "mfrc522.h"
#include "mq6.h"
#include "mq6_adc.h"

#include <stdio.h>
#include <string.h>

extern UART_HandleTypeDef huart1;

#define APP_SENSOR_PERIOD_MS       100U
#define APP_UART_PERIOD_MS         100U
#define APP_GRAPH_PERIOD_MS        500U
#define APP_RTC_PERIOD_MS          1000U
#define APP_RFID_PERIOD_MS         200U
#define APP_RFID_DENIED_HOLD_MS    1500U

#define BUTTON_DEBOUNCE_MS         30U
#define BUTTON_SHORT_MAX_MS        500U
#define BUTTON_SETTINGS_MS         3000U

#define LED_WARNING_PERIOD_MS      500U
#define LED_DANGER_PERIOD_MS       125U
#define LED_ERROR_PERIOD_MS        250U

#define UI_EVENT_QUEUE_CAPACITY    4U
#define UART_BUFFER_SIZE           192U

/*
 * Danh sách UID thẻ RFID được cấp quyền chỉnh ngưỡng (tối đa APP_RFID_MAX_ALLOWED_CARDS = 8 thẻ).
 * Có thể bổ sung thêm thẻ mới tại đây hoặc cập nhật động qua AppBackend_SetAllowedUids().
 */
static const AppRfidUid_t DEFAULT_ALLOWED_UIDS[] = {
    { .uid = { 0xB3, 0xC0, 0x8F, 0x34 }, .size = 4U }
};

static AppSnapshot_t app_snapshot;

/* Hàng đợi sự kiện nút B1 (FIFO) */
static AppUiEvent_t ui_event_queue[UI_EVENT_QUEUE_CAPACITY];
static uint8_t ui_event_head;
static uint8_t ui_event_tail;
static uint8_t ui_event_count;

/* Trạng thái nút B1 */
static bool btn_previous_raw;
static bool btn_stable_state;
static bool btn_long_press_fired;
static uint32_t btn_debounce_tick;
static uint32_t btn_press_tick;

/* Trạng thái LED */
static GasLevel_t led_last_level;
static bool led_level_initialized;
static bool led_blink_state;
static uint32_t led_tick;

/* Bộ lập lịch chu kỳ */
static bool scheduler_initialized;
static uint32_t sensor_tick;
static uint32_t uart_tick;
static uint32_t graph_tick;
static uint32_t rtc_tick;
static uint32_t rfid_tick;

/* Trạng thái Settings & RFID */
static bool settings_visible;
static bool rfid_authorization_latched;
static bool rfid_force_scan;
static uint32_t rfid_denied_tick;
static AppRfidUid_t allowed_uids[APP_RFID_MAX_ALLOWED_CARDS];
static uint8_t allowed_uid_count;

/* Bộ đệm vòng lịch sử Graph */
static uint16_t graph_history[APP_GRAPH_HISTORY_CAPACITY];
static uint16_t graph_head;
static uint16_t graph_count;

/* Bộ đệm tĩnh cho USART1 DMA */
static char uart_buffer[UART_BUFFER_SIZE];

static void UiEvent_Push(AppUiEvent_t event)
{
    if (event == APP_UI_EVENT_NONE) {
        return;
    }

    if (ui_event_count >= UI_EVENT_QUEUE_CAPACITY) {
        /* Loại bỏ sự kiện cũ nhất để giữ sự kiện mới nhất */
        ui_event_head = (uint8_t)((ui_event_head + 1U) % UI_EVENT_QUEUE_CAPACITY);
        ui_event_count--;
    }

    ui_event_queue[ui_event_tail] = event;
    ui_event_tail = (uint8_t)((ui_event_tail + 1U) % UI_EVENT_QUEUE_CAPACITY);
    ui_event_count++;
}

static void GraphHistory_Push(uint16_t ppm)
{
    graph_history[graph_head] = ppm;
    graph_head = (uint16_t)((graph_head + 1U) % APP_GRAPH_HISTORY_CAPACITY);

    if (graph_count < APP_GRAPH_HISTORY_CAPACITY) {
        graph_count++;
    }

    app_snapshot.graph_seq++;
}

static void Button_Process(uint32_t now_ms)
{
    const bool raw = (HAL_GPIO_ReadPin(B1_USER_GPIO_Port, B1_USER_Pin) == GPIO_PIN_SET);

    if (raw != btn_previous_raw) {
        btn_previous_raw = raw;
        btn_debounce_tick = now_ms;
    }

    if ((uint32_t)(now_ms - btn_debounce_tick) >= BUTTON_DEBOUNCE_MS) {
        if (btn_stable_state != raw) {
            btn_stable_state = raw;

            if (btn_stable_state) {
                btn_press_tick = now_ms;
                btn_long_press_fired = false;
            } else {
                const uint32_t held_ms = (uint32_t)(now_ms - btn_press_tick);

                if (!btn_long_press_fired && held_ms < BUTTON_SHORT_MAX_MS) {
                    UiEvent_Push(APP_UI_EVENT_SHORT_PRESS);
                }

                btn_long_press_fired = false;
            }
        }
    }

    /* Kích hoạt mở Settings ngay khi giữ đủ 3 giây, tránh phát sự kiện trùng lúc thả */
    if (btn_stable_state && !btn_long_press_fired) {
        const uint32_t held_ms = (uint32_t)(now_ms - btn_press_tick);
        if (held_ms >= BUTTON_SETTINGS_MS) {
            btn_long_press_fired = true;
            UiEvent_Push(APP_UI_EVENT_SETTINGS);
        }
    }
}

static void Sensor_Process(void)
{
    uint16_t adc_average = 0U;

    if (!MQ6_ADC_Read(&adc_average)) {
        app_snapshot.mq6_ok = false;
        app_snapshot.mq6_over_range = false;
        app_snapshot.ppm = 0U;
        app_snapshot.gas_level = GAS_LEVEL_SENSOR_ERROR;
        return;
    }

    MQ6_Result_t result;
    memset(&result, 0, sizeof(result));
    MQ6_Process(adc_average, &result);

    app_snapshot.adc_raw = result.adc_raw;
    app_snapshot.adc_voltage_mv = result.adc_voltage_mv;
    app_snapshot.mq6_voltage_mv = result.sensor_voltage_mv;
    app_snapshot.mq6_ok = result.valid;
    app_snapshot.mq6_over_range = result.over_range;

    if (result.valid) {
        if (result.ppm <= 0.0f) {
            app_snapshot.ppm = 0U;
        } else if (result.ppm >= MQ6_PPM_MAX) {
            app_snapshot.ppm = (uint16_t)MQ6_PPM_MAX;
        } else {
            app_snapshot.ppm = (uint16_t)(result.ppm + 0.5f);
        }
    } else {
        app_snapshot.ppm = 0U;
    }

    app_snapshot.gas_level = AppBackend_ClassifyGasLevel(
        app_snapshot.ppm,
        app_snapshot.threshold_1,
        app_snapshot.threshold_2,
        app_snapshot.mq6_ok,
        app_snapshot.mq6_over_range);
}

static void Led_ApplyState(GasLevel_t level, bool blink_on)
{
    switch (level) {
        case GAS_LEVEL_SAFE:
            HAL_GPIO_WritePin(LED_GREEN_GPIO_Port, LED_GREEN_Pin, GPIO_PIN_SET);
            HAL_GPIO_WritePin(LED_RED_GPIO_Port, LED_RED_Pin, GPIO_PIN_RESET);
            break;

        case GAS_LEVEL_WARNING:
        case GAS_LEVEL_DANGER:
            HAL_GPIO_WritePin(LED_GREEN_GPIO_Port,
                              LED_GREEN_Pin,
                              blink_on ? GPIO_PIN_SET : GPIO_PIN_RESET);
            HAL_GPIO_WritePin(LED_RED_GPIO_Port,
                              LED_RED_Pin,
                              blink_on ? GPIO_PIN_SET : GPIO_PIN_RESET);
            break;

        case GAS_LEVEL_SENSOR_ERROR:
        default:
            HAL_GPIO_WritePin(LED_GREEN_GPIO_Port,
                              LED_GREEN_Pin,
                              blink_on ? GPIO_PIN_SET : GPIO_PIN_RESET);
            HAL_GPIO_WritePin(LED_RED_GPIO_Port,
                              LED_RED_Pin,
                              blink_on ? GPIO_PIN_RESET : GPIO_PIN_SET);
            break;
    }
}

static void Led_Process(uint32_t now_ms)
{
    const GasLevel_t level = app_snapshot.gas_level;

    if (!led_level_initialized || level != led_last_level) {
        led_level_initialized = true;
        led_last_level = level;
        led_tick = now_ms;
        led_blink_state = true;
        Led_ApplyState(level, led_blink_state);
        return;
    }

    uint32_t period_ms = 0U;
    switch (level) {
        case GAS_LEVEL_SAFE:
            return;

        case GAS_LEVEL_WARNING:
            period_ms = LED_WARNING_PERIOD_MS;
            break;

        case GAS_LEVEL_DANGER:
            period_ms = LED_DANGER_PERIOD_MS;
            break;

        case GAS_LEVEL_SENSOR_ERROR:
        default:
            period_ms = LED_ERROR_PERIOD_MS;
            break;
    }

    if ((uint32_t)(now_ms - led_tick) >= period_ms) {
        led_tick = now_ms;
        led_blink_state = !led_blink_state;
        Led_ApplyState(level, led_blink_state);
    }
}

static void RTC_Process(void)
{
    DS1307_Time_t time;
    memset(&time, 0, sizeof(time));

    if (!DS1307_IsReady()) {
        app_snapshot.rtc_ok = false;
        return;
    }

    if (!DS1307_ReadTime(&time)) {
        app_snapshot.rtc_ok = false;
        return;
    }

    app_snapshot.rtc_ok = true;
    app_snapshot.hour = time.hour;
    app_snapshot.minute = time.minute;
    app_snapshot.second = time.second;
    app_snapshot.date = time.date;
    app_snapshot.month = time.month;
    app_snapshot.year = time.year;
}

static const char *GasLevel_ToString(GasLevel_t level)
{
    switch (level) {
        case GAS_LEVEL_SAFE:
            return "SAFE";

        case GAS_LEVEL_WARNING:
            return "WARNING";

        case GAS_LEVEL_DANGER:
            return "DANGER";

        case GAS_LEVEL_SENSOR_ERROR:
        default:
            return "SENSOR_ERROR";
    }
}

static void UART_Process(void)
{
    if (huart1.gState != HAL_UART_STATE_READY) {
        return;
    }

    const int length = snprintf(
        uart_buffer,
        sizeof(uart_buffer),
        "GAS,20%02u-%02u-%02u,%02u:%02u:%02u,"
        "ADC=%u,ADC_MV=%u,MQ6_MV=%u,PPM=%u,"
        "LEVEL=%s,T1=%u,T2=%u,RTC=%u,MQ6=%u\r\n",
        (unsigned)app_snapshot.year,
        (unsigned)app_snapshot.month,
        (unsigned)app_snapshot.date,
        (unsigned)app_snapshot.hour,
        (unsigned)app_snapshot.minute,
        (unsigned)app_snapshot.second,
        (unsigned)app_snapshot.adc_raw,
        (unsigned)app_snapshot.adc_voltage_mv,
        (unsigned)app_snapshot.mq6_voltage_mv,
        (unsigned)app_snapshot.ppm,
        GasLevel_ToString(app_snapshot.gas_level),
        (unsigned)app_snapshot.threshold_1,
        (unsigned)app_snapshot.threshold_2,
        app_snapshot.rtc_ok ? 1U : 0U,
        app_snapshot.mq6_ok ? 1U : 0U);

    if (length <= 0) {
        return;
    }

    uint16_t tx_len = (uint16_t)length;
    if ((size_t)length >= sizeof(uart_buffer)) {
        tx_len = (uint16_t)(sizeof(uart_buffer) - 1U);
    }

    (void)HAL_UART_Transmit_DMA(&huart1, (uint8_t *)uart_buffer, tx_len);
}

static bool Rfid_IsCardAuthorized(const MFRC522_Card_t *card)
{
    if (card == NULL || !card->valid) {
        return false;
    }

    if (card->uid_size == 0U || card->uid_size > APP_RFID_MAX_UID_SIZE) {
        return false;
    }

    for (uint8_t i = 0U; i < allowed_uid_count; i++) {
        if (allowed_uids[i].size == card->uid_size &&
            memcmp(allowed_uids[i].uid, card->uid, card->uid_size) == 0) {
            return true;
        }
    }

    return false;
}

static void Rfid_Process(uint32_t now_ms)
{
    if (!settings_visible) {
        rfid_authorization_latched = false;
        app_snapshot.rfid_authorized = false;
        app_snapshot.rfid_status = RFID_STATUS_IDLE;
        return;
    }

    if (rfid_authorization_latched) {
        app_snapshot.rfid_authorized = true;
        app_snapshot.rfid_status = RFID_STATUS_AUTHORIZED;
        return;
    }

    if (!rfid_force_scan && (uint32_t)(now_ms - rfid_tick) < APP_RFID_PERIOD_MS) {
        return;
    }

    rfid_force_scan = false;
    rfid_tick = now_ms;

    if (!app_snapshot.rc522_ok) {
        app_snapshot.rc522_ok = MFRC522_CheckConnection();
        if (!app_snapshot.rc522_ok) {
            app_snapshot.rfid_authorized = false;
            app_snapshot.rfid_status = RFID_STATUS_ERROR;
            return;
        }
    }

    MFRC522_Card_t card;
    memset(&card, 0, sizeof(card));

    if (!MFRC522_ReadCard(&card)) {
        app_snapshot.rfid_authorized = false;
        if (app_snapshot.rfid_status == RFID_STATUS_DENIED) {
            if ((uint32_t)(now_ms - rfid_denied_tick) >= APP_RFID_DENIED_HOLD_MS) {
                app_snapshot.rfid_status = RFID_STATUS_WAITING;
            }
        } else {
            app_snapshot.rfid_status = RFID_STATUS_WAITING;
        }
        return;
    }

    MFRC522_Halt();

    if (Rfid_IsCardAuthorized(&card)) {
        rfid_authorization_latched = true;
        app_snapshot.rfid_authorized = true;
        app_snapshot.rfid_status = RFID_STATUS_AUTHORIZED;
    } else {
        app_snapshot.rfid_authorized = false;
        app_snapshot.rfid_status = RFID_STATUS_DENIED;
        rfid_denied_tick = now_ms;
    }
}

GasLevel_t AppBackend_ClassifyGasLevel(uint16_t ppm,
                                       uint16_t threshold_1,
                                       uint16_t threshold_2,
                                       bool sensor_valid,
                                       bool over_range)
{
    if (!sensor_valid) {
        return GAS_LEVEL_SENSOR_ERROR;
    }

    /* Vượt dải đo của MQ-6 luôn là DANGER, kể cả khi T2 = 9999 */
    if (over_range) {
        return GAS_LEVEL_DANGER;
    }

    if (ppm < threshold_1) {
        return GAS_LEVEL_SAFE;
    }

    if (ppm <= threshold_2) {
        return GAS_LEVEL_WARNING;
    }

    return GAS_LEVEL_DANGER;
}

void AppBackend_Init(void)
{
    memset(&app_snapshot, 0, sizeof(app_snapshot));
    app_snapshot.threshold_1 = APP_DEFAULT_THRESHOLD_1;
    app_snapshot.threshold_2 = APP_DEFAULT_THRESHOLD_2;
    app_snapshot.gas_level = GAS_LEVEL_SAFE;
    app_snapshot.rfid_status = RFID_STATUS_IDLE;

    ui_event_head = 0U;
    ui_event_tail = 0U;
    ui_event_count = 0U;

    btn_previous_raw = false;
    btn_stable_state = false;
    btn_long_press_fired = false;
    btn_debounce_tick = 0U;
    btn_press_tick = 0U;

    led_last_level = GAS_LEVEL_SAFE;
    led_level_initialized = false;
    led_blink_state = false;
    led_tick = 0U;

    scheduler_initialized = false;
    sensor_tick = 0U;
    uart_tick = 0U;
    graph_tick = 0U;
    rtc_tick = 0U;
    rfid_tick = 0U;

    settings_visible = false;
    rfid_authorization_latched = false;
    rfid_force_scan = false;
    rfid_denied_tick = 0U;

    graph_head = 0U;
    graph_count = 0U;
    memset(graph_history, 0, sizeof(graph_history));

    (void)AppBackend_SetAllowedUids(
        DEFAULT_ALLOWED_UIDS,
        (uint8_t)(sizeof(DEFAULT_ALLOWED_UIDS) / sizeof(DEFAULT_ALLOWED_UIDS[0])));

    /* Đưa chân điều khiển RC522 về trạng thái an toàn trước khi khởi tạo SPI */
    HAL_GPIO_WritePin(RC522_CS_GPIO_Port, RC522_CS_Pin, GPIO_PIN_SET);
    HAL_GPIO_WritePin(RC522_RST_GPIO_Port, RC522_RST_Pin, GPIO_PIN_SET);

    app_snapshot.rc522_ok = MFRC522_Init();
    app_snapshot.mq6_ok = MQ6_ADC_Start();
    if (!app_snapshot.mq6_ok) {
        app_snapshot.gas_level = GAS_LEVEL_SENSOR_ERROR;
    }

    /* Khởi tạo preset RTC 1 lần nếu chưa từng cấu hình (marker lưu trong RAM DS1307) */
    {
        const DS1307_Time_t initial_time = {
            .second = 0U,
            .minute = 0U,
            .hour = 9U,
            .day_of_week = 1U,
            .date = 1U,
            .month = 1U,
            .year = 26U
        };
        bool was_applied = false;

        if (DS1307_IsReady()) {
            (void)DS1307_ApplyTimePresetOnce(&initial_time, 0x01U, &was_applied);
        }
    }

    /* Chờ chu kỳ 100 ms đầu tiên để DMA điền đủ 32 mẫu trước khi gọi MQ6_ADC_Read() */
    RTC_Process();
}

void AppBackend_Tick(uint32_t now_ms)
{
    if (!scheduler_initialized) {
        scheduler_initialized = true;
        sensor_tick = now_ms;
        uart_tick = now_ms;
        graph_tick = now_ms;
        rtc_tick = now_ms;
        rfid_tick = now_ms;
        btn_debounce_tick = now_ms;
        led_tick = now_ms;
    }

    Button_Process(now_ms);

    if ((uint32_t)(now_ms - rtc_tick) >= APP_RTC_PERIOD_MS) {
        rtc_tick = now_ms;
        RTC_Process();
    }

    if ((uint32_t)(now_ms - sensor_tick) >= APP_SENSOR_PERIOD_MS) {
        sensor_tick = now_ms;
        Sensor_Process();
    }

    if ((uint32_t)(now_ms - graph_tick) >= APP_GRAPH_PERIOD_MS) {
        graph_tick = now_ms;
        GraphHistory_Push(app_snapshot.ppm);
    }

    if ((uint32_t)(now_ms - uart_tick) >= APP_UART_PERIOD_MS) {
        uart_tick = now_ms;
        UART_Process();
    }

    Rfid_Process(now_ms);
    Led_Process(now_ms);
}

void AppBackend_GetSnapshot(AppSnapshot_t *snapshot)
{
    if (snapshot != NULL) {
        *snapshot = app_snapshot;
    }
}

AppUiEvent_t AppBackend_GetAndClearUiEvent(void)
{
    if (ui_event_count == 0U) {
        return APP_UI_EVENT_NONE;
    }

    const AppUiEvent_t event = ui_event_queue[ui_event_head];
    ui_event_head = (uint8_t)((ui_event_head + 1U) % UI_EVENT_QUEUE_CAPACITY);
    ui_event_count--;

    return event;
}

bool AppBackend_SetThresholds(uint16_t threshold_1, uint16_t threshold_2)
{
    if (!app_snapshot.rfid_authorized) {
        return false;
    }

    if (threshold_1 >= threshold_2 || threshold_2 > APP_THRESHOLD_MAX) {
        return false;
    }

    app_snapshot.threshold_1 = threshold_1;
    app_snapshot.threshold_2 = threshold_2;

    app_snapshot.gas_level = AppBackend_ClassifyGasLevel(
        app_snapshot.ppm,
        app_snapshot.threshold_1,
        app_snapshot.threshold_2,
        app_snapshot.mq6_ok,
        app_snapshot.mq6_over_range);

    return true;
}

void AppBackend_SetSettingsVisible(bool visible)
{
    settings_visible = visible;

    if (visible) {
        rfid_force_scan = true;
        if (!rfid_authorization_latched) {
            app_snapshot.rfid_status = app_snapshot.rc522_ok
                ? RFID_STATUS_WAITING
                : RFID_STATUS_ERROR;
        }
    } else {
        rfid_force_scan = false;
        rfid_authorization_latched = false;
        app_snapshot.rfid_authorized = false;
        app_snapshot.rfid_status = RFID_STATUS_IDLE;
    }
}

uint16_t AppBackend_GetGraphHistory(uint16_t *out_ppm, uint16_t max_count)
{
    if (out_ppm == NULL || max_count == 0U || graph_count == 0U) {
        return 0U;
    }

    const uint16_t oldest_index =
        (uint16_t)((graph_head + APP_GRAPH_HISTORY_CAPACITY - graph_count) %
                   APP_GRAPH_HISTORY_CAPACITY);

    const uint16_t to_copy = (graph_count <= max_count) ? graph_count : max_count;
    const uint16_t skip = (uint16_t)(graph_count - to_copy);

    for (uint16_t i = 0U; i < to_copy; i++) {
        const uint16_t idx =
            (uint16_t)((oldest_index + skip + i) % APP_GRAPH_HISTORY_CAPACITY);
        out_ppm[i] = graph_history[idx];
    }

    return to_copy;
}

bool AppBackend_SetAllowedUids(const AppRfidUid_t *uids, uint8_t count)
{
    if (uids == NULL || count == 0U || count > APP_RFID_MAX_ALLOWED_CARDS) {
        return false;
    }

    for (uint8_t i = 0U; i < count; i++) {
        if (uids[i].size == 0U || uids[i].size > APP_RFID_MAX_UID_SIZE) {
            return false;
        }
    }

    memset(allowed_uids, 0, sizeof(allowed_uids));
    memcpy(allowed_uids, uids, sizeof(AppRfidUid_t) * count);
    allowed_uid_count = count;

    return true;
}
