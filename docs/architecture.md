# Kiến trúc hệ thống & Quy chuẩn giao tiếp

Tài liệu chốt kiến trúc (Task 1) cho đề tài **Hệ thống giám sát và cảnh báo rò rỉ khí gas** trên **STM32F429 Discovery + TouchGFX**.

## 1. Mô hình thực thi & phân lớp

![Sơ đồ kiến trúc hệ thống 4 lớp](images/system-architecture.png)

![Sơ đồ luồng chạy hệ thống](images/execution-flow.png)

![Sơ đồ luồng dữ liệu MQ-6](images/data-flow.png)

Hệ thống chạy bộ lập lịch **non-blocking cooperative scheduler** (`AppBackend_Tick(HAL_GetTick())`) bên trong `Model::tick()` của `GUI_Task` (FreeRTOS + TouchGFX 60 Hz), loại bỏ hoàn toàn các lệnh blocking (`HAL_Delay`, `HAL_UART_Transmit`) trong vòng lặp chính và bảo đảm cảm ứng `STMPE811` với `DS1307` truy cập tuần tự trên bus `I2C3`:

```c
AppBackend_Init();

while (1)
{
    MX_TouchGFX_Process();
    AppBackend_Tick(HAL_GetTick());
}
```

### Phân ranh giới 4 lớp

| Lớp | Thư mục / Tệp | Phụ trách | Trách nhiệm chính |
|---|---|---|---|
| **Hardware Drivers** | `Core/Inc/ds1307.h`, `Core/Inc/mfrc522.h`, `Core/Src/ds1307.c`, `Core/Src/mfrc522.c` | Kiên | Giao tiếp I2C3 (DS1307), SPI4 (RC522), xử lý lỗi trả về `bool` rõ ràng, không block dài |
| **Sensor & Signal** | `src/mq6/mq6_adc.h/.c`, `src/mq6/mq6.h/.c` | Mạnh | Thu mẫu ADC1 bằng DMA circular (32 mẫu, `MQ6_ADC_Start`/`MQ6_ADC_Read`), lọc trung bình, tính điện áp/Rs/ppm, cờ `valid`/`over_range` |
| **App Backend** | `Core/Inc/app_backend.h`, `Core/Src/app_backend.c` | Nam | Lập lịch non-blocking, phân loại cảnh báo, kiểm tra ngưỡng, nút B1, 2 LED PG13/PG14, USART1 DMA, RFID whitelist, ring buffer Graph |
| **UI (TouchGFX MVP)** | `TouchGFX/gui/include/gui/model/*`, `TouchGFX/gui/src/model/*`, 3 màn hình | Huy | `Model::tick()` lấy `AppSnapshot_t` + sự kiện B1 + lịch sử Graph, hiển thị Dashboard / Graph / Settings |

## 2. Quy ước điều kiện biên & hành vi hệ thống

### 2.1. Phân loại mức cảnh báo (`GasLevel_t`)
- Mặc định: `T1 = 100 ppm`, `T2 = 200 ppm` (phù hợp demo an toàn với nguồn hơi gas nhỏ từ bật lửa).
- Ràng buộc cấu hình ngưỡng: `0 <= T1 < T2 <= 9999`, chỉ lưu được khi đã xác thực RFID (`rfid_authorized == true`).
- Quy tắc phân loại:
  - `sensor_valid == false` → `GAS_LEVEL_SENSOR_ERROR`
  - `over_range == true` → `GAS_LEVEL_DANGER` (vượt dải đo luôn báo `DANGER`, kể cả khi `T2 = 9999`)
  - `ppm < T1` → `GAS_LEVEL_SAFE`
  - `T1 <= ppm <= T2` → `GAS_LEVEL_WARNING` (giá trị đúng bằng `T2` thuộc `WARNING`)
  - `ppm > T2` → `GAS_LEVEL_DANGER`
- Khi đổi `T1` hoặc `T2` thành công, backend tính lại `gas_level` **ngay lập tức**.

### 2.2. Điều khiển nút nhấn B1 (`PA0`)
- Chống dội phím: `30 ms`.
- Nhấn thả ngắn (`< 500 ms`): sinh `APP_UI_EVENT_SHORT_PRESS` (chuyển Dashboard ↔ Graph).
- Giữ liên tục `>= 3000 ms`: kích hoạt **ngay** `APP_UI_EVENT_SETTINGS` (mở/đóng Settings) và khóa không sinh sự kiện lặp khi người dùng thả nút.
- Vùng giữ trung gian (`500 ms .. < 3000 ms`): bỏ qua an toàn (tránh thao tác nhầm).
- Hàng đợi sự kiện FIFO (4 phần tử) tránh mất sự kiện nếu UI đọc trễ 1 nhịp.

### 2.3. Điều khiển cảnh báo 2 LED (`PG13` xanh, `PG14` đỏ)
Hoạt động liên tục ở mọi màn hình (Dashboard, Graph, Settings):
- `SAFE`: PG13 sáng, PG14 tắt.
- `WARNING`: PG13 và PG14 cùng nhấp nháy chậm (`500 ms`).
- `DANGER`: PG13 và PG14 cùng nhấp nháy nhanh (`125 ms`).
- `SENSOR_ERROR`: PG13 và PG14 nhấp nháy luân phiên (`250 ms`).

### 2.4. Truyền thông USART1 (`PA9/PA10`, 115200 8N1, DMA)
- Chu kỳ gửi mặc định: `100 ms` (có thể chỉnh bằng `APP_UART_PERIOD_MS`).
- Chỉ dùng `HAL_UART_Transmit_DMA()`, **không** gọi `HAL_UART_Transmit()` blocking trong vòng lặp chính.
- Định dạng bản tin CSV:
  ```text
  GAS,2026-07-29,09:43:00,ADC=1234,ADC_MV=995,MQ6_MV=1990,PPM=1250,LEVEL=WARNING,T1=1000,T2=2000,RTC=1,MQ6=1\r\n
  ```

### 2.5. Xác thực RFID (`RC522`, SPI4)
- Chỉ quét mỗi `200 ms` khi `settings_visible == true`.
- So khớp UID theo danh sách **whitelist** trong backend (cấu hình được qua `AppBackend_SetAllowedUids()` hoặc bảng mặc định).
- Trạng thái chi tiết `RfidAuthStatus_t`: `IDLE`, `WAITING`, `AUTHORIZED`, `DENIED`, `ERROR`.
- Khi thoát Settings (`AppBackend_SetSettingsVisible(false)`), quyền lập tức bị thu hồi.

### 2.6. Lưu lịch sử đồ thị (Graph Ring Buffer)
- Chu kỳ ghi mẫu: `500 ms`, sức chứa `APP_GRAPH_HISTORY_CAPACITY = 120` điểm (60 giây lịch sử gần nhất).
- Chạy liên tục ngay cả khi người dùng ở Dashboard hoặc Settings; `Model` đọc lại toàn bộ lịch sử qua `AppBackend_GetGraphHistory()` khi vào màn hình Graph.

## 3. Timing Budget

| Tác vụ | Chu kỳ | Ghi chú |
|---|---|---|
| Nút B1 & LED | Mỗi `AppBackend_Tick()` | Non-blocking, chống tràn `uint32_t` |
| Đọc cảm biến & cập nhật `gas_level` | `100 ms` | Đọc trung bình từ DMA của Mạnh |
| Gửi USART1 DMA | `100 ms` | Không truyền nếu DMA chưa `READY` |
| Ghi điểm lịch sử Graph | `500 ms` | Ring buffer 120 điểm |
| Đọc RTC DS1307 | `1000 ms` | Lỗi I2C đặt `rtc_ok = false`, không dừng đo gas |
| Quét RC522 | `200 ms` (chỉ trong Settings) | Lỗi SPI đặt `rc522_ok = false`, không dừng đo gas |
