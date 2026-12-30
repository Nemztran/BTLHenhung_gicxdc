#include "app_backend.h"
#include "mock_peripherals.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

/*
 * Giá trị ADC mẫu đối chiếu theo đường cong MQ-6 thật trong src/mq6/mq6.c
 * (MQ6_R0 = 3665 Ohm, ngưỡng mặc định T1 = 100 ppm, T2 = 200 ppm):
 * - ADC_SAFE      = 1620 (~53 ppm)
 * - ADC_WARNING   = 1850 (~118 ppm)
 * - ADC_DANGER    = 2000 (~260 ppm)
 * - ADC_OVERRANGE = 2215 (9999 ppm, over_range = true)
 * - ADC_INVALID   = 0    (sensor_voltage < 0.02 V, valid = false)
 */
#define ADC_SAFE      1620U
#define ADC_WARNING   1850U
#define ADC_DANGER    2000U
#define ADC_OVERRANGE 2215U
#define ADC_INVALID   0U

static void run_ticks_with_adc(uint32_t *now_ms,
                               uint32_t duration_ms,
                               uint32_t step_ms,
                               bool feed_adc,
                               uint16_t adc_raw)
{
    uint32_t elapsed = 0U;
    while (elapsed < duration_ms) {
        if (feed_adc) {
            MockPeripherals_FeedAdc(adc_raw);
        }
        *now_ms += step_ms;
        elapsed += step_ms;
        AppBackend_Tick(*now_ms);
    }
}

static void test_classify_boundaries(void)
{
    assert(AppBackend_ClassifyGasLevel(0U, 1000U, 2000U, true, false) == GAS_LEVEL_SAFE);
    assert(AppBackend_ClassifyGasLevel(999U, 1000U, 2000U, true, false) == GAS_LEVEL_SAFE);
    assert(AppBackend_ClassifyGasLevel(1000U, 1000U, 2000U, true, false) == GAS_LEVEL_WARNING);
    assert(AppBackend_ClassifyGasLevel(1500U, 1000U, 2000U, true, false) == GAS_LEVEL_WARNING);
    assert(AppBackend_ClassifyGasLevel(2000U, 1000U, 2000U, true, false) == GAS_LEVEL_WARNING);
    assert(AppBackend_ClassifyGasLevel(2001U, 1000U, 2000U, true, false) == GAS_LEVEL_DANGER);
    assert(AppBackend_ClassifyGasLevel(9999U, 1000U, 2000U, true, false) == GAS_LEVEL_DANGER);

    /* Quy tắc của Mạnh: over_range luôn là DANGER ngay cả khi T2 = 9999 */
    assert(AppBackend_ClassifyGasLevel(9999U, 1000U, 9999U, true, true) == GAS_LEVEL_DANGER);
    assert(AppBackend_ClassifyGasLevel(500U, 1000U, 2000U, false, false) == GAS_LEVEL_SENSOR_ERROR);
    assert(AppBackend_ClassifyGasLevel(9999U, 1000U, 2000U, false, true) == GAS_LEVEL_SENSOR_ERROR);
}

static void test_mq6_real_integration_and_overrange(void)
{
    MockPeripherals_Reset();
    AppBackend_Init();

    /* Sau Init chỉ gọi MQ6_ADC_Start() 1 lần, không gọi MQ6_ADC_Read() sớm */
    assert(mock_hw.adc_dma_start_count == 1U);
    assert(mock_hw.adc_dma_running == true);

    uint32_t now = 0U;
    AppBackend_Tick(now);

    /* Chu kỳ 100 ms với ADC_WARNING (~118 ppm) */
    run_ticks_with_adc(&now, 100U, 50U, true, ADC_WARNING);
    AppSnapshot_t snap;
    AppBackend_GetSnapshot(&snap);
    assert(snap.mq6_ok == true);
    assert(snap.mq6_over_range == false);
    assert(snap.adc_raw == ADC_WARNING);
    assert(snap.ppm >= 105U && snap.ppm <= 135U);
    assert(snap.gas_level == GAS_LEVEL_WARNING);

    /* Xác thực RFID và đặt T2 = 9999, sau đó bơm mẫu vượt dải -> vẫn phải báo DANGER */
    const AppRfidUid_t wl[] = { { .uid = { 0x11, 0x22, 0x33, 0x44 }, .size = 4U } };
    assert(AppBackend_SetAllowedUids(wl, 1U) == true);
    AppBackend_SetSettingsVisible(true);
    mock_hw.rc522_card_present = true;
    mock_hw.rc522_card.valid = true;
    mock_hw.rc522_card.uid_size = 4U;
    memcpy(mock_hw.rc522_card.uid, (uint8_t[]){ 0x11, 0x22, 0x33, 0x44 }, 4U);
    run_ticks_with_adc(&now, 200U, 100U, true, ADC_OVERRANGE);
    assert(AppBackend_SetThresholds(1000U, 9999U) == true);

    AppBackend_GetSnapshot(&snap);
    assert(snap.mq6_ok == true);
    assert(snap.mq6_over_range == true);
    assert(snap.ppm == 9999U);
    assert(snap.gas_level == GAS_LEVEL_DANGER);

    /* Đưa tín hiệu về 0 V -> MQ6_Process trả valid = false -> SENSOR_ERROR */
    run_ticks_with_adc(&now, 100U, 50U, true, ADC_INVALID);
    AppBackend_GetSnapshot(&snap);
    assert(snap.mq6_ok == false);
    assert(snap.gas_level == GAS_LEVEL_SENSOR_ERROR);

    /* Không có DMA callback mới (DMA stall) -> MQ6_ADC_Read tự restart DMA và báo lỗi cảm biến */
    const uint32_t starts_before = mock_hw.adc_dma_start_count;
    run_ticks_with_adc(&now, 100U, 50U, false, 0U);
    AppBackend_GetSnapshot(&snap);
    assert(snap.mq6_ok == false);
    assert(snap.gas_level == GAS_LEVEL_SENSOR_ERROR);
    assert(mock_hw.adc_dma_start_count > starts_before);
}

static void test_thresholds_and_rfid_whitelist(void)
{
    MockPeripherals_Reset();
    AppBackend_Init();

    uint32_t now = 100U;
    AppBackend_Tick(now);
    run_ticks_with_adc(&now, 100U, 50U, true, ADC_WARNING);

    AppSnapshot_t snap;
    AppBackend_GetSnapshot(&snap);
    assert(snap.threshold_1 == 100U);
    assert(snap.threshold_2 == 200U);
    assert(snap.gas_level == GAS_LEVEL_WARNING);
    assert(snap.rc522_ok == true);
    assert(snap.rfid_authorized == false);

    /* Chưa xác thực RFID -> từ chối đổi ngưỡng */
    assert(AppBackend_SetThresholds(800U, 1200U) == false);

    const AppRfidUid_t whitelist[] = {
        { .uid = { 0x11, 0x22, 0x33, 0x44 }, .size = 4U }
    };
    assert(AppBackend_SetAllowedUids(whitelist, 1U) == true);
    assert(AppBackend_SetAllowedUids(NULL, 1U) == false);

    AppBackend_SetSettingsVisible(true);

    /* Quét thẻ KHÔNG thuộc whitelist */
    mock_hw.rc522_card_present = true;
    mock_hw.rc522_card.valid = true;
    mock_hw.rc522_card.uid_size = 4U;
    memcpy(mock_hw.rc522_card.uid, (uint8_t[]){ 0xAA, 0xBB, 0xCC, 0xDD }, 4U);

    AppBackend_Tick(now);
    AppBackend_GetSnapshot(&snap);
    assert(snap.rfid_authorized == false);
    assert(snap.rfid_status == RFID_STATUS_DENIED);
    assert(AppBackend_SetThresholds(800U, 1200U) == false);

    /* Rút thẻ ra: DENIED giữ 1500 ms rồi về WAITING */
    mock_hw.rc522_card_present = false;
    run_ticks_with_adc(&now, 600U, 100U, true, ADC_WARNING);
    AppBackend_GetSnapshot(&snap);
    assert(snap.rfid_status == RFID_STATUS_DENIED);

    run_ticks_with_adc(&now, 1200U, 100U, true, ADC_WARNING);
    AppBackend_GetSnapshot(&snap);
    assert(snap.rfid_status == RFID_STATUS_WAITING);

    /* Quét thẻ hợp lệ */
    mock_hw.rc522_card_present = true;
    memcpy(mock_hw.rc522_card.uid, (uint8_t[]){ 0x11, 0x22, 0x33, 0x44 }, 4U);
    run_ticks_with_adc(&now, 200U, 100U, true, ADC_WARNING);
    AppBackend_GetSnapshot(&snap);
    assert(snap.rfid_authorized == true);
    assert(snap.rfid_status == RFID_STATUS_AUTHORIZED);

    /* Lấy thẻ ra vẫn giữ quyền trong phiên Settings hiện tại */
    mock_hw.rc522_card_present = false;
    run_ticks_with_adc(&now, 400U, 100U, true, ADC_WARNING);
    AppBackend_GetSnapshot(&snap);
    assert(snap.rfid_authorized == true);

    /* Ngưỡng sai bị chặn */
    assert(AppBackend_SetThresholds(2000U, 2000U) == false);
    assert(AppBackend_SetThresholds(2500U, 2000U) == false);
    assert(AppBackend_SetThresholds(1000U, 10000U) == false);

    /* Ngưỡng hợp lệ: ppm ~118 > T2=110 -> chuyển DANGER ngay lập tức */
    assert(AppBackend_SetThresholds(80U, 110U) == true);
    AppBackend_GetSnapshot(&snap);
    assert(snap.threshold_1 == 80U);
    assert(snap.threshold_2 == 110U);
    assert(snap.gas_level == GAS_LEVEL_DANGER);

    assert(AppBackend_SetThresholds(0U, 9999U) == true);

    /* Đóng Settings -> thu hồi quyền */
    AppBackend_SetSettingsVisible(false);
    AppBackend_GetSnapshot(&snap);
    assert(snap.rfid_authorized == false);
    assert(snap.rfid_status == RFID_STATUS_IDLE);
    assert(AppBackend_SetThresholds(500U, 1000U) == false);
}

static void test_button_b1_state_machine(void)
{
    MockPeripherals_Reset();
    AppBackend_Init();

    uint32_t now = 0U;
    AppBackend_Tick(now);
    assert(AppBackend_GetAndClearUiEvent() == APP_UI_EVENT_NONE);

    /* Dội phím 15 ms -> bỏ qua */
    mock_hw.button_pressed = true;
    run_ticks_with_adc(&now, 15U, 5U, true, ADC_SAFE);
    mock_hw.button_pressed = false;
    run_ticks_with_adc(&now, 40U, 5U, true, ADC_SAFE);
    assert(AppBackend_GetAndClearUiEvent() == APP_UI_EVENT_NONE);

    /* Nhấn ngắn 150 ms -> SHORT_PRESS */
    mock_hw.button_pressed = true;
    run_ticks_with_adc(&now, 150U, 10U, true, ADC_SAFE);
    mock_hw.button_pressed = false;
    run_ticks_with_adc(&now, 40U, 10U, true, ADC_SAFE);
    assert(AppBackend_GetAndClearUiEvent() == APP_UI_EVENT_SHORT_PRESS);
    assert(AppBackend_GetAndClearUiEvent() == APP_UI_EVENT_NONE);

    /* Giữ trung gian 1000 ms -> không sinh sự kiện */
    mock_hw.button_pressed = true;
    run_ticks_with_adc(&now, 1000U, 10U, true, ADC_SAFE);
    mock_hw.button_pressed = false;
    run_ticks_with_adc(&now, 40U, 10U, true, ADC_SAFE);
    assert(AppBackend_GetAndClearUiEvent() == APP_UI_EVENT_NONE);

    /* Giữ >= 3000 ms -> kích hoạt SETTINGS ngay tại 3000 ms và KHÔNG trùng khi thả */
    mock_hw.button_pressed = true;
    run_ticks_with_adc(&now, 2950U, 10U, true, ADC_SAFE);
    assert(AppBackend_GetAndClearUiEvent() == APP_UI_EVENT_NONE);

    run_ticks_with_adc(&now, 100U, 10U, true, ADC_SAFE);
    assert(AppBackend_GetAndClearUiEvent() == APP_UI_EVENT_SETTINGS);

    run_ticks_with_adc(&now, 500U, 10U, true, ADC_SAFE);
    mock_hw.button_pressed = false;
    run_ticks_with_adc(&now, 60U, 10U, true, ADC_SAFE);
    assert(AppBackend_GetAndClearUiEvent() == APP_UI_EVENT_NONE);
}

static void test_led_and_uart_during_settings(void)
{
    MockPeripherals_Reset();
    AppBackend_Init();

    uint32_t now = 0U;
    AppBackend_Tick(now);
    run_ticks_with_adc(&now, 100U, 10U, true, ADC_SAFE);
    assert(mock_hw.led_green_on == true);
    assert(mock_hw.led_red_on == false);

    /* Mở Settings và tăng gas lên DANGER -> LED & UART vẫn chạy liên tục */
    AppBackend_SetSettingsVisible(true);

    run_ticks_with_adc(&now, 100U, 10U, true, ADC_DANGER);
    assert(mock_hw.led_green_on == true);
    assert(mock_hw.led_red_on == true);

    run_ticks_with_adc(&now, 130U, 10U, true, ADC_DANGER);
    assert(mock_hw.led_green_on == false);
    assert(mock_hw.led_red_on == false);

    run_ticks_with_adc(&now, 130U, 10U, true, ADC_DANGER);
    assert(mock_hw.led_green_on == true);
    assert(mock_hw.led_red_on == true);

    assert(mock_hw.uart_dma_tx_count >= 3U);
    assert(mock_hw.uart_blocking_tx_count == 0U);
    assert(strstr(mock_hw.uart_last_frame, "GAS,2026-12-27,14:30:45") != NULL);
    assert(strstr(mock_hw.uart_last_frame, "LEVEL=DANGER") != NULL);

    /* Khi UART DMA bận -> bỏ qua an toàn */
    const uint32_t prev_tx = mock_hw.uart_dma_tx_count;
    huart1.gState = HAL_UART_STATE_BUSY_TX;
    run_ticks_with_adc(&now, 200U, 10U, true, ADC_DANGER);
    assert(mock_hw.uart_dma_tx_count == prev_tx);
    huart1.gState = HAL_UART_STATE_READY;
}

static void test_graph_history_ring_buffer(void)
{
    MockPeripherals_Reset();
    AppBackend_Init();

    uint32_t now = 0U;
    AppBackend_Tick(now);

    /* Đẩy 130 mẫu (> 120 sức chứa), luân phiên SAFE và DANGER để kiểm chứng quay vòng */
    for (uint16_t i = 1U; i <= 130U; i++) {
        const uint16_t raw = (i <= 10U) ? ADC_SAFE : ((i == 130U) ? ADC_OVERRANGE : ADC_WARNING);
        run_ticks_with_adc(&now, 500U, 100U, true, raw);
    }

    uint16_t full_buf[APP_GRAPH_HISTORY_CAPACITY];
    const uint16_t count = AppBackend_GetGraphHistory(full_buf, APP_GRAPH_HISTORY_CAPACITY);
    assert(count == APP_GRAPH_HISTORY_CAPACITY);
    /* 10 mẫu SAFE đầu đã bị ghi đè -> mẫu cũ nhất là WARNING (~118), mới nhất là OVERRANGE (9999) */
    assert(full_buf[0] >= 105U && full_buf[0] <= 135U);
    assert(full_buf[APP_GRAPH_HISTORY_CAPACITY - 1U] == 9999U);

    uint16_t tail_buf[5];
    const uint16_t tail_count = AppBackend_GetGraphHistory(tail_buf, 5U);
    assert(tail_count == 5U);
    assert(tail_buf[4] == 9999U);
}

static void test_fault_tolerance_and_u32_wrap(void)
{
    MockPeripherals_Reset();
    mock_hw.rc522_init_ok = false;
    mock_hw.rc522_conn_ok = false;
    AppBackend_Init();

    AppSnapshot_t snap;
    AppBackend_GetSnapshot(&snap);
    assert(snap.rc522_ok == false);
    assert(snap.rtc_ok == true);
    assert(snap.mq6_ok == true);

    /* Bắt đầu gần mốc tràn uint32_t */
    uint32_t now = 0xFFFFFF80U;
    AppBackend_Tick(now);

    mock_hw.rtc_ready = false;

    run_ticks_with_adc(&now, 1200U, 100U, true, ADC_WARNING);

    AppBackend_GetSnapshot(&snap);
    assert(snap.rtc_ok == false);
    assert(snap.mq6_ok == true);
    assert(snap.gas_level == GAS_LEVEL_WARNING);
    assert(mock_hw.uart_dma_tx_count >= 10U);
    assert(mock_hw.uart_blocking_tx_count == 0U);

    /* Lỗi ADC (tín hiệu 0 V) -> SENSOR_ERROR & LED luân phiên */
    run_ticks_with_adc(&now, 100U, 50U, true, ADC_INVALID);
    AppBackend_GetSnapshot(&snap);
    assert(snap.mq6_ok == false);
    assert(snap.gas_level == GAS_LEVEL_SENSOR_ERROR);
    assert(mock_hw.led_green_on != mock_hw.led_red_on);
}

int main(void)
{
    test_classify_boundaries();
    test_mq6_real_integration_and_overrange();
    test_thresholds_and_rfid_whitelist();
    test_button_b1_state_machine();
    test_led_and_uart_during_settings();
    test_graph_history_ring_buffer();
    test_fault_tolerance_and_u32_wrap();

    printf("ALL BACKEND + MQ6 INTEGRATION TESTS PASSED!\n");
    return 0;
}
