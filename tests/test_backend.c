#include "app_backend.h"
#include "mock_peripherals.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static void run_ticks(uint32_t *now_ms, uint32_t duration_ms, uint32_t step_ms)
{
    uint32_t elapsed = 0U;
    while (elapsed < duration_ms) {
        *now_ms += step_ms;
        elapsed += step_ms;
        AppBackend_Tick(*now_ms);
    }
}

static void test_classify_boundaries(void)
{
    assert(AppBackend_ClassifyGasLevel(0U, 1000U, 2000U, true) == GAS_LEVEL_SAFE);
    assert(AppBackend_ClassifyGasLevel(999U, 1000U, 2000U, true) == GAS_LEVEL_SAFE);
    assert(AppBackend_ClassifyGasLevel(1000U, 1000U, 2000U, true) == GAS_LEVEL_WARNING);
    assert(AppBackend_ClassifyGasLevel(1500U, 1000U, 2000U, true) == GAS_LEVEL_WARNING);
    assert(AppBackend_ClassifyGasLevel(2000U, 1000U, 2000U, true) == GAS_LEVEL_WARNING);
    assert(AppBackend_ClassifyGasLevel(2001U, 1000U, 2000U, true) == GAS_LEVEL_DANGER);
    assert(AppBackend_ClassifyGasLevel(9999U, 1000U, 2000U, true) == GAS_LEVEL_DANGER);
    assert(AppBackend_ClassifyGasLevel(500U, 1000U, 2000U, false) == GAS_LEVEL_SENSOR_ERROR);
}

static void test_thresholds_and_rfid_whitelist(void)
{
    MockPeripherals_Reset();
    mock_hw.mq6_ppm = 1500.0f;
    AppBackend_Init();

    AppSnapshot_t snap;
    AppBackend_GetSnapshot(&snap);
    assert(snap.threshold_1 == 1000U);
    assert(snap.threshold_2 == 2000U);
    assert(snap.gas_level == GAS_LEVEL_WARNING);
    assert(snap.rc522_ok == true);
    assert(snap.rfid_authorized == false);

    /* Chưa xác thực RFID -> từ chối đổi ngưỡng */
    assert(AppBackend_SetThresholds(800U, 1200U) == false);

    /* Cấu hình whitelist riêng */
    const AppRfidUid_t whitelist[] = {
        { .uid = { 0x11, 0x22, 0x33, 0x44 }, .size = 4U }
    };
    assert(AppBackend_SetAllowedUids(whitelist, 1U) == true);
    assert(AppBackend_SetAllowedUids(NULL, 1U) == false);

    uint32_t now = 100U;
    AppBackend_Tick(now);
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

    /* Rút thẻ ra: trạng thái DENIED giữ 1500 ms rồi quay về WAITING */
    mock_hw.rc522_card_present = false;
    run_ticks(&now, 600U, 100U);
    AppBackend_GetSnapshot(&snap);
    assert(snap.rfid_status == RFID_STATUS_DENIED);

    run_ticks(&now, 1200U, 100U);
    AppBackend_GetSnapshot(&snap);
    assert(snap.rfid_status == RFID_STATUS_WAITING);

    /* Quét thẻ hợp lệ trong whitelist */
    mock_hw.rc522_card_present = true;
    memcpy(mock_hw.rc522_card.uid, (uint8_t[]){ 0x11, 0x22, 0x33, 0x44 }, 4U);
    run_ticks(&now, 200U, 100U);
    AppBackend_GetSnapshot(&snap);
    assert(snap.rfid_authorized == true);
    assert(snap.rfid_status == RFID_STATUS_AUTHORIZED);

    /* Lấy thẻ ra vẫn giữ quyền trong phiên Settings hiện tại */
    mock_hw.rc522_card_present = false;
    run_ticks(&now, 400U, 100U);
    AppBackend_GetSnapshot(&snap);
    assert(snap.rfid_authorized == true);

    /* Kiểm tra các ngưỡng sai */
    assert(AppBackend_SetThresholds(2000U, 2000U) == false);
    assert(AppBackend_SetThresholds(2500U, 2000U) == false);
    assert(AppBackend_SetThresholds(1000U, 10000U) == false);

    /* Ngưỡng hợp lệ: 0 <= T1 < T2 <= 9999 và cập nhật gas_level tức thì (ppm=1500 > T2=1200 -> DANGER) */
    assert(AppBackend_SetThresholds(800U, 1200U) == true);
    AppBackend_GetSnapshot(&snap);
    assert(snap.threshold_1 == 800U);
    assert(snap.threshold_2 == 1200U);
    assert(snap.gas_level == GAS_LEVEL_DANGER);

    assert(AppBackend_SetThresholds(0U, 9999U) == true);

    /* Đóng Settings -> thu hồi quyền ngay */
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
    run_ticks(&now, 15U, 5U);
    mock_hw.button_pressed = false;
    run_ticks(&now, 40U, 5U);
    assert(AppBackend_GetAndClearUiEvent() == APP_UI_EVENT_NONE);

    /* Nhấn ngắn 150 ms -> SHORT_PRESS */
    mock_hw.button_pressed = true;
    run_ticks(&now, 150U, 10U);
    mock_hw.button_pressed = false;
    run_ticks(&now, 40U, 10U);
    assert(AppBackend_GetAndClearUiEvent() == APP_UI_EVENT_SHORT_PRESS);
    assert(AppBackend_GetAndClearUiEvent() == APP_UI_EVENT_NONE);

    /* Giữ trung gian 1000 ms -> không sinh sự kiện */
    mock_hw.button_pressed = true;
    run_ticks(&now, 1000U, 10U);
    mock_hw.button_pressed = false;
    run_ticks(&now, 40U, 10U);
    assert(AppBackend_GetAndClearUiEvent() == APP_UI_EVENT_NONE);

    /* Giữ >= 3000 ms -> kích hoạt SETTINGS ngay tại 3000 ms và KHÔNG trùng khi thả */
    mock_hw.button_pressed = true;
    run_ticks(&now, 2950U, 10U);
    assert(AppBackend_GetAndClearUiEvent() == APP_UI_EVENT_NONE);

    run_ticks(&now, 100U, 10U);
    assert(AppBackend_GetAndClearUiEvent() == APP_UI_EVENT_SETTINGS);

    /* Tiếp tục giữ rồi thả -> không sinh thêm sự kiện */
    run_ticks(&now, 500U, 10U);
    mock_hw.button_pressed = false;
    run_ticks(&now, 60U, 10U);
    assert(AppBackend_GetAndClearUiEvent() == APP_UI_EVENT_NONE);
}

static void test_led_and_uart_during_settings(void)
{
    MockPeripherals_Reset();
    mock_hw.mq6_ppm = 500.0f;
    AppBackend_Init();

    uint32_t now = 0U;
    AppBackend_Tick(now);
    /* SAFE: LED xanh bật, đỏ tắt */
    assert(mock_hw.led_green_on == true);
    assert(mock_hw.led_red_on == false);

    /* Mở Settings và tăng gas lên DANGER -> LED & UART vẫn phải chạy liên tục */
    AppBackend_SetSettingsVisible(true);
    mock_hw.mq6_ppm = 2500.0f;

    run_ticks(&now, 100U, 10U);
    /* Mới chuyển sang DANGER -> cả 2 LED sáng ngay */
    assert(mock_hw.led_green_on == true);
    assert(mock_hw.led_red_on == true);

    /* Sau 130 ms (>= 125 ms) -> cả 2 LED tắt */
    run_ticks(&now, 130U, 10U);
    assert(mock_hw.led_green_on == false);
    assert(mock_hw.led_red_on == false);

    /* Sau thêm 130 ms -> cả 2 LED bật lại */
    run_ticks(&now, 130U, 10U);
    assert(mock_hw.led_green_on == true);
    assert(mock_hw.led_red_on == true);

    /* Kiểm tra UART DMA đã truyền và ZERO lời gọi blocking */
    assert(mock_hw.uart_dma_tx_count >= 3U);
    assert(mock_hw.uart_blocking_tx_count == 0U);
    assert(strstr(mock_hw.uart_last_frame, "GAS,2026-12-27,14:30:45") != NULL);
    assert(strstr(mock_hw.uart_last_frame, "PPM=2500,LEVEL=DANGER") != NULL);

    /* Nếu UART DMA đang bận -> bỏ qua an toàn, không tăng counter */
    const uint32_t prev_tx = mock_hw.uart_dma_tx_count;
    huart1.gState = HAL_UART_STATE_BUSY_TX;
    run_ticks(&now, 200U, 10U);
    assert(mock_hw.uart_dma_tx_count == prev_tx);
    huart1.gState = HAL_UART_STATE_READY;
}

static void test_graph_history_ring_buffer(void)
{
    MockPeripherals_Reset();
    AppBackend_Init();

    uint32_t now = 0U;
    AppBackend_Tick(now);

    /* Đẩy 130 mẫu (> 120 sức chứa ring buffer), mỗi mẫu cách nhau 500 ms */
    for (uint16_t i = 1U; i <= 130U; i++) {
        mock_hw.mq6_ppm = (float)(i * 10U);
        run_ticks(&now, 500U, 100U);
    }

    uint16_t full_buf[APP_GRAPH_HISTORY_CAPACITY];
    const uint16_t count = AppBackend_GetGraphHistory(full_buf, APP_GRAPH_HISTORY_CAPACITY);
    assert(count == APP_GRAPH_HISTORY_CAPACITY);
    /* 10 mẫu đầu (10..100) đã bị ghi đè; mẫu cũ nhất còn lại là mẫu thứ 11 (110 ppm) */
    assert(full_buf[0] == 110U);
    assert(full_buf[APP_GRAPH_HISTORY_CAPACITY - 1U] == 1300U);

    /* Lấy 5 điểm mới nhất theo thứ tự cũ -> mới */
    uint16_t tail_buf[5];
    const uint16_t tail_count = AppBackend_GetGraphHistory(tail_buf, 5U);
    assert(tail_count == 5U);
    assert(tail_buf[0] == 1260U);
    assert(tail_buf[4] == 1300U);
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

    /* Ngắt kết nối RTC giữa chừng */
    mock_hw.rtc_ready = false;
    mock_hw.mq6_ppm = 1500.0f;

    /* Chạy vượt qua mốc tràn 0xFFFFFFFF -> 0x00000000 tổng cộng 1200 ms */
    run_ticks(&now, 1200U, 100U);

    AppBackend_GetSnapshot(&snap);
    assert(snap.rtc_ok == false);
    /* Gas vẫn đo và cảnh báo bình thường dù RTC và RC522 đều lỗi */
    assert(snap.mq6_ok == true);
    assert(snap.ppm == 1500U);
    assert(snap.gas_level == GAS_LEVEL_WARNING);
    assert(mock_hw.uart_dma_tx_count >= 10U);
    assert(mock_hw.uart_blocking_tx_count == 0U);

    /* Lỗi ADC/DMA -> GAS_LEVEL_SENSOR_ERROR & LED nhấp nháy luân phiên */
    mock_hw.gas_read_ok = false;
    run_ticks(&now, 100U, 50U);
    AppBackend_GetSnapshot(&snap);
    assert(snap.mq6_ok == false);
    assert(snap.gas_level == GAS_LEVEL_SENSOR_ERROR);
    assert(mock_hw.led_green_on != mock_hw.led_red_on);
}

int main(void)
{
    test_classify_boundaries();
    test_thresholds_and_rfid_whitelist();
    test_button_b1_state_machine();
    test_led_and_uart_during_settings();
    test_graph_history_ring_buffer();
    test_fault_tolerance_and_u32_wrap();

    printf("ALL BACKEND TESTS PASSED!\n");
    return 0;
}
