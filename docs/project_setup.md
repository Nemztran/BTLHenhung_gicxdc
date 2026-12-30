# Checklist tạo firmware cho STM32F429I Discovery

Mục tiêu là nạp firmware lên kit, mở Dashboard và nhận dữ liệu qua UART ở 115200 8N1. Dùng TouchGFX Designer để tạo project cho kit, CubeMX để cấu hình ngoại vi và CubeIDE để build, nạp và debug.

## 1. Tạo project trong TouchGFX Designer

- [ ] Mở **TouchGFX Designer 4.25.0**, chọn **Create New**, tìm `F429` và chọn **STM32F429I Discovery**. Chọn phiên bản khớp với kit. [Cấu hình của repo](../TouchGFX/target.config) tham chiếu `STM32F429I_DISCO_REV_D01`.
- [ ] Chọn màn hình **240 × 320**, Portrait, 16 bit và **No OS** nếu có tùy chọn. Vòng lặp của nhóm gọi `MX_TouchGFX_Process()`.
- [ ] Đặt **Application Name** là `GasMonitorF429` và **Application Directory** là thư mục trống ngoài repo, ví dụ `C:/STM32/Projects`. Bấm **Create**.
- [ ] Trong project mới, chọn **Edit → Import GUI → Browse**, mở [GasMonitorF429.touchgfx](../TouchGFX/GasMonitorF429.touchgfx) từ repo.
- [ ] Kiểm tra đủ ba màn hình `DashboardScreen`, `GraphScreen`, `SettingsScreen`. Chọn `DashboardScreen` làm màn hình khởi động.
- [ ] Bấm **Generate Code** và lưu. Kiểm tra thư mục mới có file `.ioc` và `TouchGFX/generated/gui_generated/`. Nếu thiếu `.ioc`, kiểm tra lại mẫu bo mạch đã chọn.

[Chọn mẫu bo mạch](https://support.touchgfx.com/docs/development/ui-development/designer-user-guide/startup-window) · [Import GUI và Generate Code](https://support.touchgfx.com/docs/development/ui-development/designer-user-guide/file-menu)

## 2. Cấu hình ngoại vi trong STM32CubeMX

- [ ] Chọn **File → Open Project** và mở file `.ioc` trong project mới. Cài gói STM32CubeF4 nếu được yêu cầu.
- [ ] Vào **Pinout & Configuration**. Giữ cấu hình màn hình, cảm ứng, SDRAM và clock của mẫu bo mạch. Đối chiếu các chân dưới đây.

| Ngoại vi | Cấu hình | Chân & Nhãn GPIO |
|---|---|---|
| **ADC1** | `IN5`, 12-bit, `ContinuousConvMode = ENABLE`, `DMAContinuousRequests = ENABLE`, `SamplingTime = 480 cycles`, `DMA2_Stream0` (Circular, HalfWord, Priority High) | `PA5` (`ADC1_IN5`) |
| **I2C3** | Standard Mode (100 kHz), 7-bit address | `PA8` (`I2C3_SCL`), `PC9` (`I2C3_SDA`) |
| **SPI4** | Full-Duplex Master, 8-bit, CPOL=Low, CPHA=1Edge | `PE2` (`SCK`), `PE5` (`MISO`), `PE6` (`MOSI`) |
| **GPIO (RC522)** | Output Push-Pull, Initial High (`GPIO_PIN_SET`) | `PE4` (`RC522_CS`), `PE3` (`RC522_RST`) |
| **GPIO (Button B1)** | Input, Pull-Down | `PA0` (`B1_USER`) |
| **GPIO (LED)** | Output Push-Pull, Initial Low | `PG13` (`LED_GREEN`), `PG14` (`LED_RED`) |
| **USART1** | Asynchronous, `115200 8N1`, `DMA2_Stream7` (USART1_TX, Normal, Byte, Priority Low) | `PA9` (`TX`), `PA10` (`RX`) |
| **NVIC** | Bật ngắt `DMA2_Stream0_IRQn`, `DMA2_Stream7_IRQn`, `USART1_IRQn` | — |

### ADC1 và DMA cho MQ-6

- [ ] **Analog → ADC1**. Bật IN5 trên PA5. Trong **Parameter Settings**, chọn 12 bits, Right Alignment, Scan Disabled, Continuous Conversion Enabled, DMA Continuous Requests Enabled, 1 conversion, Software Start, Rank 1 Channel 5.
- [ ] Đặt **Sampling Time = 480 cycles** theo [hướng dẫn MQ-6](../src/mq6/README.md#cấu-hình-cubemx). Tài liệu của Kiên dùng 56 cycles theo repo mẫu.
- [ ] **DMA Settings → Add → ADC1**. Chọn DMA2 Stream 0, Peripheral to Memory, Circular, Half Word cho cả hai phía, Memory Increment bật, Peripheral Increment tắt, Priority High.

### I2C3 và SPI4

- [ ] **Connectivity → I2C3**. Chọn I2C, PA8 SCL, PC9 SDA, 100000 Hz, 7-bit, Alternate Function Open Drain, No Pull. DS1307 dùng chung đường I2C3 với cảm ứng.
- [ ] **Connectivity → SPI4**. Chọn Full-Duplex Master, PE2 SCK, PE5 MISO, PE6 MOSI. Đặt Hardware NSS Disable, 8 bits, MSB First, Prescaler 32, CPOL Low, CPHA 1 Edge, CRC Disabled.

### GPIO

- [ ] Chọn từng chân trên sơ đồ rồi vào **System Core → GPIO** để đặt đúng User Label. Backend dùng các nhãn này để truy cập chân.
- [ ] **Lưu ý quan trọng (tránh xung đột `PE2–PE5`):** Mẫu bo mạch STM32F429I Discovery của TouchGFX mặc định gán các chân debug `VSYNC_FREQ` (`PE2`), `RENDER_TIME` (`PE3`), `FRAME_RATE` (`PE4`), `MCU_ACTIVE` (`PE5`). Cần **gỡ bỏ 4 nhãn debug này** khỏi `main.h` và `MX_GPIO_Init()` để `TouchGFXGPIO.cpp` không ghi đè lên bus `SPI4` (`PE2/PE5/PE6`) và `RC522_RST`/`RC522_CS` (`PE3/PE4`).

| Chân | User Label | Chế độ | Mức ban đầu | Pull |
|---|---|---|---|---|
| PE3 | `RC522_RST` | Output Push-Pull | High | No Pull |
| PE4 | `RC522_CS` | Output Push-Pull | High | No Pull |
| PA0 | `B1_USER` | Input | — | Pull-down |
| PG13 | `LED_GREEN` | Output Push-Pull | Low | No Pull |
| PG14 | `LED_RED` | Output Push-Pull | Low | No Pull |

### USART1 và NVIC

- [ ] **Connectivity → USART1**. Chọn Asynchronous, PA9 TX, PA10 RX, 115200 baud, 8 bits, parity None, 1 stop bit, flow control None.
- [ ] **DMA Settings → Add → USART1_TX**. Chọn DMA2 Stream 7, Memory to Peripheral, Normal, Byte cho cả hai phía, Memory Increment bật, Peripheral Increment tắt, Priority Low.
- [ ] **System Core → NVIC**. Bật cả ba ngắt DMA2 stream0, DMA2 stream7 và USART1.

## 3. Sinh mã và ghép mã của nhóm

- [ ] Trong **Project Manager**, chọn **Toolchain / IDE → STM32CubeIDE**. Trong **Code Generator**, bật **Keep User Code when re-generating**.
- [ ] Bấm **Generate Code**. Kiểm tra `Core/Src/main.c` và `Core/Inc/main.h`. Tìm các nhãn như `B1_USER_Pin`, `RC522_CS_Pin`, `LED_GREEN_Pin`.
- [ ] Mở lại file `.touchgfx` trong **project mới** và bấm **Generate Code** để cập nhật danh sách file giao diện cho IDE.
- [ ] Từ repo, chép các cặp `.h` và `.c` của `app_backend`, `ds1307`, `mfrc522`, `rfid_auth`, `i2c_scanner`, `peripheral_test` vào `Core/Inc/` và `Core/Src/` tương ứng.
- [ ] Chép `src/mq6/` và `TouchGFX/gui/` từ repo sang project mới. Giữ `main.c`, `main.h`, `TouchGFX/target/` và `TouchGFX/generated/` do công cụ vừa sinh.
- [ ] Mở **STM32CubeIDE → File → Import → General → Existing Projects into Workspace**. Chọn thư mục chứa `.project` rồi bấm **Finish**.
- [ ] Thêm `src/mq6` vào cả **Source Location** và **Include paths**. Chỉ dùng một bản `mq6_adc.c` vì file này đã định nghĩa `HAL_ADC_ConvCpltCallback()`.

## 4. Gắn backend vào main.c

Thêm từng dòng vào vùng `USER CODE` tương ứng trong `Core/Src/main.c`.

- [ ] Trong `USER CODE BEGIN Includes`

```c
/* USER CODE BEGIN Includes */
#include "app_backend.h"
/* USER CODE END Includes */
```

- [ ] Trong `USER CODE BEGIN 2`, sau các hàm khởi tạo ngoại vi

```c
/* USER CODE BEGIN 2 */
AppBackend_Init();
/* USER CODE END 2 */
```

- [ ] **Trường hợp No OS (bare-metal):** Trong `USER CODE BEGIN 3` bên trong vòng `while (1)`, giữ một lời gọi `MX_TouchGFX_Process()` và thêm:

```c
AppBackend_Tick(HAL_GetTick());
```

- [ ] **Trường hợp FreeRTOS (mặc định của mẫu STM32F429I Discovery):** Vì `osKernelStart()` không bao giờ quay về `while (1)` và cảm ứng STMPE811 dùng chung bus `I2C3` với DS1307, nên gọi `AppBackend_Tick(HAL_GetTick())` ngay đầu `Model::tick()` (trong `TouchGFX/gui/src/model/Model.cpp`, trước `AppBackend_GetSnapshot(&snapshot)`) để toàn bộ truy cập `I2C3` và `AppSnapshot_t` chạy tuần tự trên cùng `GUI_Task`, tránh xung đột luồng.
- [ ] **Khuyến nghị ổn định bus `I2C3`:** Giữ bản vá kiểm tra `TsDrv != 0` và retry `ReadID` trong [STM32TouchController.cpp](../TouchGFX/target/STM32TouchController.cpp); có thể gọi thêm chu trình nhả bus `I2C3` (16 xung `SCL` + `STOP` trên `PA8`/`PC9`) trước `MX_I2C3_Init()` để tránh kẹt `SDA` sau reset mềm.

## 5. Build, nạp và kiểm tra

- [ ] Bấm **Build Project**. Kiểm tra project build thành công.
- [ ] Trước khi cấp nguồn, kiểm tra mạch chia áp MQ-6, điện áp I2C và nguồn RC522 theo [checklist lắp mạch của Kiên](kien-phan-cung-va-ngoai-vi.md#6-quy-trình-lắp-đặt--bring-up-từng-bước).
- [ ] Cắm USB ST-LINK và chọn **Run** để nạp firmware. Kiểm tra Dashboard mở được.
- [ ] Mở Serial Terminal ở **115200 8N1**, tắt flow control. Kiểm tra có dữ liệu ADC, điện áp và RTC. Đối chiếu điện áp tại PA5 với `ADC_MV`.
- [ ] Kiểm tra B1, đồ thị và Settings. Khi có UID thẻ thật, cập nhật `DEFAULT_ALLOWED_UIDS` trong [app_backend.c](../Core/Src/app_backend.c#L35). Chương trình kiểm tra riêng của Kiên dùng danh sách trong [rfid_auth.c](../Core/Src/rfid_auth.c#L18).

## 6. Kiểm thử trên máy tính

Chạy `make test` tại thư mục gốc repo để kiểm tra backend, MQ-6, TouchGFX Model và driver với ngoại vi mô phỏng. Kết quả trên kit cần được ghi riêng.
