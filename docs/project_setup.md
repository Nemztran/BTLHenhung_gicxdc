# Hướng dẫn khởi tạo Project STM32CubeMX & TouchGFX mới

Repo này chứa sẵn **toàn bộ mã ứng dụng sạch** (`Core/Inc/`, `Core/Src/app_backend.c`, `TouchGFX/gui/model/`, `tests/`). Vì thư viện HAL/CMSIS và bộ sinh mã TouchGFX thuộc bộ công cụ ST (STM32CubeMX + TouchGFX Designer trên máy cài STM32CubeIDE), nhóm thực hiện bước sinh khung phần cứng 1 lần theo đúng cấu hình sau để giữ tương thích hoàn toàn với **STM32F429I-DISC1 / Discovery**.

## 1. Tạo Project mới bằng TouchGFX Designer (khuyến nghị)

1. Mở **TouchGFX Designer 4.25.0** (cùng phiên bản với repo tham khảo).
2. Chọn **Create New → STM32F429I Discovery Kit** (Application Template chuẩn cho kit STM32F429ZITx + LTDC + ILI9341 + Touch + SDRAM).
3. Đặt tên project (ví dụ `GasMonitorF429`) và trỏ về thư mục repo này (hoặc tạo ở thư mục tạm rồi chép các thư mục sinh ra `Drivers/`, `Middlewares/`, `STM32CubeIDE/`, `*.ioc`, `TouchGFX/*.touchgfx`, `TouchGFX/config/`, `TouchGFX/target/` vào repo mà **không ghi đè** `Core/Inc/app_backend.h`, `Core/Src/app_backend.c`, `TouchGFX/gui/*/model/*`).
4. Trong TouchGFX Designer, tạo 3 màn hình giống repo mẫu:
   - `DashboardScreen` (màn hình khởi động): hiển thị `ppm`, `voltage`, ngày giờ RTC, trạng thái cảnh báo (`SAFE/WARNING/DANGER/ERROR`), thanh phân mức & vạch ngưỡng `T1`, `T2`.
   - `GraphScreen`: widget `DynamicGraph` vẽ `ppm` theo thời gian + 2 đường ngang biểu diễn `T1`, `T2` + nhãn trạng thái.
   - `SettingsScreen`: trạng thái xác thực RFID (`WAITING / AUTHORIZED / DENIED / ERROR`), hiển thị `T1`/`T2` đang nhập, bàn phím số `0–9`, nút xóa, lưu, thoát.

## 2. Cấu hình ngoại vi trong STM32CubeMX (`.ioc`)

Mở file `.ioc` của project mới bằng **STM32CubeMX** (tham chiếu đúng bảng chân đã kiểm chứng từ `GASL5.ioc`):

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

Nhấn **Generate Code** (chọn Toolchain `STM32CubeIDE`, nhớ giữ cấu hình *Keep User Code when re-generating*).

Sau đó trong **STM32CubeIDE**, thêm thư mục `src/mq6` vào cả **Source Location** và **Include paths** (theo hướng dẫn trong `src/mq6/README.md`) để biên dịch module MQ-6 của Mạnh cùng `app_backend.c`.

## 3. Gắn Backend vào `Core/Src/main.c`

Trong `Core/Src/main.c` do CubeMX sinh ra, bổ sung đúng 3 đoạn `USER CODE`:

```c
/* USER CODE BEGIN Includes */
#include "app_backend.h"
/* USER CODE END Includes */
```

```c
/* USER CODE BEGIN 2 */
AppBackend_Init();
/* USER CODE END 2 */

/* Infinite loop */
/* USER CODE BEGIN WHILE */
while (1)
{
    MX_TouchGFX_Process();
    AppBackend_Tick(HAL_GetTick());
    /* USER CODE END WHILE */
    /* USER CODE BEGIN 3 */
}
/* USER CODE END 3 */
```

## 4. Chạy kiểm thử Backend ngay trên máy tính (không cần kit)

Để kiểm tra nhanh logic của Nam trên Linux/macOS/MSYS2 có `gcc` và `g++`:

```bash
make test
```

Lệnh này kiểm tra cú pháp C/C++ của toàn bộ header + chạy toàn bộ bộ unit test cho `app_backend.c` (phân mức cảnh báo, biên T1/T2, nút B1, LED, USART DMA, RFID whitelist, ring buffer Graph, chịu lỗi RTC/RC522/MQ-6 và tràn `uint32_t`).
