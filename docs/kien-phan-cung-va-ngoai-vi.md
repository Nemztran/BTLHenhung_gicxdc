# Hướng dẫn Phần cứng và Giao tiếp Ngoại vi (Phần việc của Kiên)

**Đề tài:** Hệ thống giám sát và cảnh báo rò rỉ khí gas – STM32F429 + TouchGFX (IT4210)  
**Phụ trách:** Kiên (Phần cứng, sơ đồ kết nối, cấu hình GPIO/I2C3/SPI4, driver DS1307 & MFRC522, phân quyền UID demo, kiểm thử và hướng dẫn lắp đặt)  
**Repository tham khảo:** [`hoangthi36/HeNhungIT4210_L5`](https://github.com/hoangthi36/HeNhungIT4210_L5)

> [!WARNING]
> Tất cả các thông số chân và cấu hình bên dưới được trích xuất trực tiếp từ `GASL5.ioc`, `Core/Inc/main.h`, `Core/Src/main.c`, `Core/Src/stm32f4xx_hal_msp.c`, `Core/Src/mq6.c` và `Core/Src/lcd_ili9341.c` của repository tham khảo. Trước khi cấp nguồn trên kit thật, **bắt buộc dùng đồng hồ vạn năng kiểm tra nguồn, cực tính và điện áp mạch chia áp**.

---

## 1. Danh sách linh kiện & dụng cụ cần chuẩn bị (BOM)

| STT | Linh kiện / Dụng cụ | Số lượng | Điện áp làm việc | Ghi chú quan trọng |
|---|---|---:|---|---|
| 1 | Kit STM32F429I-DISC1 (STM32F429ZIT6) | 1 | 5 V qua USB / 3.3 V logic | Đã tích hợp LCD ILI9341 (LTDC + SPI5), cảm ứng STMPE811 (I2C3), nút B1 (PA0), LED PG13/PG14 |
| 2 | Module cảm biến khí gas MQ-6 | 1 | **5 V** (heater ~150–180 mA) | Ngõ ra analog `AO` có thể lên tới ~5 V → **bắt buộc qua mạch chia áp** |
| 3 | Module RTC DS1307 (thường là Tiny RTC) | 1 | **5 V** (4.5–5.5 V) | Gồm pin backup; kiểm tra điện trở pull-up 5 V & mạch sạc pin (xem mục 3.2) |
| 4 | Module RFID MFRC522 (RC522) + thẻ/keyfob 13.56 MHz | 1 bộ | **CHỈ 3.3 V** | Cấp 5 V sẽ hỏng module; giao tiếp SPI mức 3.3 V |
| 5 | Module chuyển đổi USB–TTL (CP2102 / FT232 / CH340) | 1 | **Mức logic 3.3 V** | Kết nối `USART1` (`PA9` TX, `PA10` RX) về máy tính |
| 6 | Điện trở mạch chia áp cho MQ-6 (`18 kΩ` và `10 kΩ`) | 1 bộ | 0.25 W, sai số 1% | Giống tham chiếu: `Rtop = 18 kΩ` (`9k + 9k`), `Rbottom = 10 kΩ` (`9k + 1k`) |
| 7 | Nguồn 5 V ổn định (≥ 500 mA) | 1 | 5 V DC | Ưu tiên cấp riêng cho MQ-6 + DS1307, **nối chung GND** với STM32F429 |
| 8 | Tụ lọc nguồn (100 nF gốm + 100 µF hóa) | vài tụ | ≥ 10 V | Đặt sát chân nguồn MQ-6 và RC522 để giảm nhiễu |
| 9 | Breadboard, dây jumper đực–đực / đực–cái / cái–cái | 1 bộ | — | Giữ dây SPI4 và I2C3 ngắn (< 15–20 cm) |
| 10 | Đồng hồ vạn năng (VOM) | 1 | — | Đo áp 5 V, 3.3 V, điện áp sau chia áp, đo thông mạch & giá trị thực `Rtop`/`Rbottom`/`RL` |

---

## 2. Sơ đồ chân và kiểm tra xung đột trên STM32F429I-DISC1

### 2.1. Bảng ánh xạ chân ngoại vi ngoài (theo `GASL5.ioc`)

| Linh kiện | Chân module | Chân STM32F429 | Tín hiệu / Label | Mode / Alternate Function | Mức logic |
|---|---|---|---|---|---|
| MQ-6 | `VCC` | Nguồn 5 V | +5 V | — | 5 V |
| MQ-6 | `GND` | `GND` | GND chung | — | 0 V |
| MQ-6 | `AO` | Qua chia áp → **`PA5`** | `ADC1_IN5` | Analog, No pull | **≤ 3.3 V** |
| DS1307 | `VCC` | Nguồn 5 V | +5 V | — | 5 V |
| DS1307 | `GND` | `GND` | GND chung | — | 0 V |
| DS1307 | `SCL` | **`PA8`** | `I2C3_SCL` | `AF4_I2C3`, Open-Drain, No pull* | **3.3 V (xem lưu ý)** |
| DS1307 | `SDA` | **`PC9`** | `I2C3_SDA` | `AF4_I2C3`, Open-Drain, No pull* | **3.3 V (xem lưu ý)** |
| RC522 | `3.3V` | **`3V`** trên kit | +3.3 V | — | **3.3 V (KHÔNG 5 V)** |
| RC522 | `GND` | `GND` | GND chung | — | 0 V |
| RC522 | `SCK` | **`PE2`** | `SPI4_SCK` | `AF5_SPI4`, Push-Pull, Very High | 3.3 V |
| RC522 | `MISO` | **`PE5`** | `SPI4_MISO` | `AF5_SPI4`, Push-Pull, Very High | 3.3 V |
| RC522 | `MOSI` | **`PE6`** | `SPI4_MOSI` | `AF5_SPI4`, Push-Pull, Very High | 3.3 V |
| RC522 | `SDA` (`SS`/`CS`) | **`PE4`** | `RC522_CS` | GPIO Output PP, Init **HIGH** | 3.3 V |
| RC522 | `RST` | **`PE3`** | `RC522_RST` | GPIO Output PP, High, Init **HIGH** | 3.3 V |
| RC522 | `IRQ` | Không nối | — | Driver dùng polling | — |
| USB–TTL | `RXD` | **`PA9`** | `USART1_TX` | `AF7_USART1`, Push-Pull, Very High | 3.3 V |
| USB–TTL | `TXD` | **`PA10`** | `USART1_RX` | `AF7_USART1`, Push-Pull, Very High | 3.3 V |
| USB–TTL | `GND` | `GND` | GND chung | — | 0 V |
| Nút B1 (onboard) | — | **`PA0`** | `B1_USER` | GPIO Input, Pull-Down | 3.3 V |
| LED xanh (onboard) | — | **`PG13`** | `LED_GREEN` | GPIO Output PP, Init **LOW** | 3.3 V |
| LED đỏ (onboard) | — | **`PG14`** | `LED_RED` | GPIO Output PP, Init **LOW** | 3.3 V |

> *Ghi chú `I2C3`: Trên kit STM32F429I-DISC1 đã có sẵn điện trở pull-up lên 3.3 V cho `PA8`/`PC9` vì bus này nối với chip cảm ứng STMPE811.

### 2.2. Kiểm tra xung đột với ngoại vi có sẵn trên kit

| Ngoại vi onboard | Chân sử dụng | Có xung đột với phần của nhóm không? |
|---|---|---|
| LCD ILI9341 (`SPI5` lệnh) | `PF7`, `PF8`, `PF9`, `PC2` (CS), `PD13` (DC), `PD12` (RDX) | **Không** — RC522 dùng `SPI4` (`PE2/PE3/PE4/PE5/PE6`), tách biệt hoàn toàn |
| Gyro L3GD20 (`SPI5`) | `PC1` (CS) + `SPI5` | **Không** (`lcd_ili9341.c` đã kéo `PC1` lên HIGH để tắt Gyro) |
| LTDC (RGB565) | `PF10`, `PA3/4/6/11/12`, `PB0/1/8/9/10/11`, `PC6/7`, `PD3`, `PG6/7/10/11/12` | **Không** — không đụng `PA0/5/8/9/10`, `PC9`, `PE2–PE6`, `PG13/14` |
| Cảm ứng **STMPE811** (`I2C3`) | `PA8` (SCL), `PC9` (SDA), địa chỉ 7-bit **`0x41`** | **Dùng chung bus I2C3** — khác địa chỉ với DS1307 (`0x68`) và AT24C32 (`0x50`), nên **hoạt động chung được** miễn là cùng mức logic pull-up **3.3 V**! |
| `PA5` (`ADC1_IN5`) | Rảnh trên header Discovery | **Không xung đột** |

---

## 3. Sơ đồ mạch & kiểm tra mức logic

### 3.1. Sơ đồ khối kết nối

```mermaid
flowchart LR
    PWR5["Nguồn 5V (>=500mA)"] --> MQ6["MQ-6 (5V)"]
    PWR5 --> RTC["DS1307 Tiny RTC (5V)"]
    MQ6 -->|"AO (0..5V)"| DIV["Mạch chia áp\nRtop=18k, Rbottom=10k"]
    DIV -->|"PA5 <= 1.79V"| MCU["STM32F429I-DISC1"]
    RTC <-->|"I2C3 (3.3V)\nSCL=PA8, SDA=PC9\n0x68"| MCU
    TOUCH["STMPE811 onboard\n0x41 (3.3V)"] <-->|"I2C3"| MCU
    MCU <-->|"SPI4 (3.3V)\nPE2/PE5/PE6 + CS=PE4 + RST=PE3"| RC522["MFRC522 (CHỈ 3.3V)"]
    MCU -->|"3.3V rail"| RC522
    MCU <-->|"USART1 (3.3V)\nPA9/PA10"| TTL["USB-TTL -> PC"]
```

### 3.2. Chi tiết mạch chia áp cho MQ-6 (bắt buộc)

Chân `PA5` (`ADC1_IN5`) **không chịu được 5 V** ở chế độ analog (`VDDA = 3.3 V`). Mạch chia áp theo repository tham khảo (`Core/Src/mq6.c`):

```text
MQ-6 AO (0 .. 5.0 V) ──[ R_top = 18 kΩ ]──┬──> PA5 (ADC1_IN5)
                                          │
                                   [ R_bottom = 10 kΩ ]
                                          │
                                         GND
```

Kiểm tra tính toán:
- Hệ số chia: `k = R_bottom / (R_top + R_bottom) = 10k / (18k + 10k) = 10 / 28 ≈ 0.3571`
- Khi `V_AO = 5.0 V`: `V_ADC = 5.0 × 0.3571 ≈ 1.786 V` (**an toàn tuyệt đối** dưới 3.3 V).
- Công thức khôi phục trong code của Mạnh (`mq6.c`): `V_AO = V_ADC / k = V_ADC × (R_top + R_bottom) / R_bottom`.

> [!TIP]
> Dùng điện trở sai số 1% và **đo lại giá trị thực tế** của `R_top`, `R_bottom` (và `RL` trên module MQ-6) bằng đồng hồ vạn năng để bàn giao cho **Mạnh** cập nhật `MQ6_R_TOP_OHM`, `MQ6_R_BOTTOM_OHM`, `MQ6_RL_OHM` trong `mq6.c`. Nếu muốn tăng độ phân giải ADC hơn nữa (ví dụ `10 kΩ / 15 kΩ` → max 3.0 V ở 5 V), cả Kiên và Mạnh phải thống nhất cập nhật đồng bộ.

### 3.3. Hai cảnh báo phần cứng cực kỳ quan trọng với module DS1307 (Tiny RTC)

1. **Pull-up 5 V dùng chung `I2C3` với STMPE811 (3.3 V):**
   - Nhiều module Tiny RTC (DS1307 + AT24C32) hàn sẵn 2 điện trở kéo lên **5 V** (`R2`, `R3`, thường 3.3 kΩ) trên đường `SDA`/`SCL`.
   - Khi nối vào `PA8`/`PC9` của STM32F429I-DISC1, mức 5 V có thể chạy ngược qua bus I2C3 vào **chip cảm ứng STMPE811** (chạy 3.3 V).
   - **Cách xử lý chuẩn:** Gỡ bỏ 2 điện trở pull-up lên 5 V trên module DS1307 (khi đó bus dùng pull-up 3.3 V có sẵn trên kit Discovery), **hoặc** chèn mạch chuyển mức I2C hai chiều (`5 V ↔ 3.3 V`) giữa DS1307 và STM32.
   - Kiểm tra trước khi nối: cấp nguồn 5 V cho riêng DS1307 (chưa nối `SCL`/`SDA` vào kit) và đo áp ở `SCL`/`SDA`. Nếu thấy ~5 V → cần xử lý như trên!

2. **Pin CR2032 vs LIR2032 (mạch sạc trên Tiny RTC):**
   - Module Tiny RTC thường tích hợp mạch sạc nhỏ giọt (`D1`, `R4`, `R5`, `R6`) dành cho pin sạc **LIR2032 (3.6 V)**.
   - Nếu lắp pin **CR2032 không sạc (3 V)** thông thường mà không ngắt mạch sạc, pin có thể nóng, phồng hoặc rò rỉ.
   - **Cách xử lý:** Kiểm tra ký hiệu pin; nếu dùng CR2032 thì tháo `D1`, `R5`, `R6` (và nối tắt `R4` nếu cần) theo đúng schematic module của bạn.

### 3.4. Quy tắc an toàn cho RC522, USB–TTL và nguồn

- **RC522:** Nối chân `3.3V` vào nguồn `3V` của kit (không nối `5V`). Nên đặt thêm tụ `100 nF` sát chân `3.3V–GND` nếu dây dài.
- **USB–TTL:** Bắt buộc đặt jumper/loại module **3.3 V**. Nối chéo `TX ↔ RX`:
  - USB–TTL `RXD` ← STM32 `PA9` (`USART1_TX`)
  - USB–TTL `TXD` → STM32 `PA10` (`USART1_RX`)
  - USB–TTL `GND` ↔ STM32 `GND`
- **GND chung:** Toàn bộ `GND` của kit STM32, nguồn 5 V ngoài, MQ-6, DS1307, RC522 và USB–TTL phải nối chung 1 điểm/ray mass.

---

## 4. Hướng dẫn cấu hình STM32CubeMX (`.ioc`)

Áp dụng khi tạo project mới hoặc đối chiếu với `GASL5.ioc` của repository tham khảo.

### 4.1. `I2C3` (DS1307 + STMPE811)
- Mode: **I2C**
- Chân: `PA8` → `I2C3_SCL`, `PC9` → `I2C3_SDA`
- Parameter Settings:
  - Clock Speed: **100000 Hz** (Standard Mode — DS1307 chỉ hỗ trợ tối đa 100 kHz!)
  - Rise time / Duty Cycle: mặc định (`I2C_DUTYCYCLE_2`)
  - Primary Address Length: **7-bit**
  - Analog Filter: **Enabled**, Digital Filter: **0**
- GPIO Settings: `AF Open-Drain`, `No pull-up and no pull-down`, Speed `Very High`.

### 4.2. `SPI4` (MFRC522)
- Mode: **Full-Duplex Master**
- Chân: `PE2` → `SPI4_SCK`, `PE5` → `SPI4_MISO`, `PE6` → `SPI4_MOSI`
- Hardware NSS Signal: **Disable** (điều khiển CS bằng phần mềm qua `PE4`)
- Parameter Settings:
  - Data Size: **8 Bits**, First Bit: **MSB First**
  - Prescaler: **32** → Baud Rate ≈ **2.8125 MBit/s** (với APB2 = 90 MHz; MFRC522 hỗ trợ tối đa 10 MBit/s nên 2.8 MBit/s rất ổn định với dây jumper)
  - Clock Polarity (`CPOL`): **Low**
  - Clock Phase (`CPHA`): **1 Edge** (SPI Mode 0)
  - CRC Calculation: **Disabled**

### 4.3. `GPIO` (RC522, B1, LED)

| Chân | Signal | User Label | Output Level | Mode | Pull-up/Pull-down | Speed |
|---|---|---|---|---|---|---|
| `PE3` | `GPIO_Output` | `RC522_RST` | **High** (`GPIO_PIN_SET`) | Output Push-Pull | No pull | **High** |
| `PE4` | `GPIO_Output` | `RC522_CS` | **High** (`GPIO_PIN_SET`) | Output Push-Pull | No pull | Low |
| `PA0` | `GPIO_Input` | `B1_USER` | — | Input | **Pull-down** | — |
| `PG13` | `GPIO_Output` | `LED_GREEN` | **Low** (`GPIO_PIN_RESET`) | Output Push-Pull | No pull | Low |
| `PG14` | `GPIO_Output` | `LED_RED` | **Low** (`GPIO_PIN_RESET`) | Output Push-Pull | No pull | Low |

### 4.4. Tham chiếu nhanh các ngoại vi khác (phối hợp với Mạnh & Nam)
- **`ADC1`** (Mạnh): `PA5` (`ADC1_IN5`), 12-bit, Continuous Conversion = Enable, Sampling Time = 56 cycles, DMA2 Stream 0 Circular (HalfWord).
- **`USART1`** (Nam): `PA9` (TX), `PA10` (RX), Asynchronous, **115200 bps, 8N1**, DMA2 Stream 7 TX Normal (Byte), bật `USART1_IRQn`.
- **Clock:** HSE 8 MHz → PLL `M=8, N=360, P=2` → SYSCLK **180 MHz**, APB1 = 45 MHz, APB2 = 90 MHz, Timebase = **TIM6** (dùng chung TouchGFX).

---

## 5. Driver bàn giao & cải tiến so với repository tham khảo

Toàn bộ driver đặt sẵn theo đúng cấu trúc STM32CubeIDE (`Core/Inc` và `Core/Src`), **giữ tương thích ngược API** với `HeNhungIT4210_L5`:

| Tệp | Chức năng |
|---|---|
| [ds1307.h](../Core/Inc/ds1307.h) / [ds1307.c](../Core/Src/ds1307.c) | Driver RTC DS1307 |
| [mfrc522.h](../Core/Inc/mfrc522.h) / [mfrc522.c](../Core/Src/mfrc522.c) | Driver RFID MFRC522 (SPI4) |
| [rfid_auth.h](../Core/Inc/rfid_auth.h) / [rfid_auth.c](../Core/Src/rfid_auth.c) | Quản lý danh sách UID được phép (demo, fail-closed) |
| [i2c_scanner.h](../Core/Inc/i2c_scanner.h) / [i2c_scanner.c](../Core/Src/i2c_scanner.c) | Quét & nhận diện địa chỉ trên bus `I2C3` |
| [peripheral_test.h](../Core/Inc/peripheral_test.h) / [peripheral_test.c](../Core/Src/peripheral_test.c) | Module bring-up & kiểm thử độc lập từng ngoại vi |

### 5.1. Các lỗi trong repository tham khảo đã được khắc phục

| Module | Vấn đề ở `HeNhungIT4210_L5` | Cách đã sửa ở driver mới |
|---|---|---|
| `ds1307.c` | In debug UART blocking trực tiếp trong `DS1307_ReadTime()` (4 lệnh `HAL_UART_Transmit(..., 100)` mỗi giây) | Mặc định tắt (`DS1307_ENABLE_UART_DEBUG = 0`), giảm timeout I2C còn 50 ms |
| `ds1307.c` | Không kiểm tra số ngày theo tháng / năm nhuận (vd chấp nhận 31/02) | Kiểm tra đầy đủ ngày trong tháng và năm nhuận 2000–2099 |
| `ds1307.c` | Chưa xử lý bit chế độ 12h/24h (`reg[2] & 0x40`) khi đọc | Tự động giải mã đúng cả 12h (AM/PM) lẫn 24h; khi ghi luôn đặt 24h & xóa `CH` |
| `ds1307.c` | `DS1307_ApplyTimePresetOnce()` bỏ qua kiểm tra `CH=1` nếu marker còn tồn tại; không verify lại marker | Đọc kiểm tra cả `marker` lẫn thời gian đang chạy hợp lệ; verify marker sau khi ghi |
| `ds1307.c` | Không có hàm chẩn đoán lỗi & khôi phục bus khi rút nóng | Thêm `DS1307_Status_t`, `DS1307_IsClockHalted()`, `DS1307_RecoverI2CBus()`, `DS1307_FormatTime/Date()` |
| `ds1307.h` | Thiếu guard `#ifdef __cplusplus` | Đã bổ sung đầy đủ |
| `mfrc522.c` | Bỏ qua giá trị trả về `(void)` của `HAL_SPI_Transmit/Receive` | Chuyển sang `HAL_SPI_TransmitReceive`, kiểm tra `HAL_StatusTypeDef` ở mọi giao dịch thanh ghi |
| `mfrc522.c` | Chỉ đọc UID CL1 (4 byte), không verify `SELECT` / `CRC_A`, `HALT` thiếu CRC16 | Bổ sung `MFRC522_CalculateCRC()` bằng phần cứng MFRC522; hỗ trợ UID **4 / 7 / 10 byte** và gửi `HLTA` đúng chuẩn ISO 14443-A |
| `mfrc522.c` | Không chặn UID toàn `0x00` (có thể qua kiểm tra XOR `0^0^0^0 == 0` khi nhiễu) | Thêm kiểm tra `MFRC522_ERR_ZERO_UID` |
| `mfrc522.c` | Khi rút nóng RC522 không phân biệt lỗi SPI/version với "chưa có thẻ" | Kiểm tra kết nối trước khi `REQA/WUPA`; trả rõ mã lỗi `MFRC522_Error_t`, hỗ trợ `MFRC522_ReadVersion()` |
| `app_backend.c` | `Rfid_IsAccepted()` luôn `return true;` (chấp nhận mọi thẻ!) | Tách module `rfid_auth.c` với danh sách UID được phép (mặc định **rỗng / fail-closed**) |
| `app_backend.c` | `RTC_Process()` return sớm khi `HAL_I2C_IsDeviceReady != OK` nhưng **không đặt `rtc_ok = false`** | Đã ghi rõ đoạn code tích hợp đúng cho Nam ở mục 5.2 |

### 5.2. Gợi ý tích hợp cho Nam (`Core/Src/app_backend.c`)

1. Include thêm `#include "rfid_auth.h"`.
2. Trong `AppBackend_Init()`, gọi `RfidAuth_Init();` ngay sau `MFRC522_Init();`.
3. Thay `Rfid_IsAccepted()` bằng:
   ```c
   static bool Rfid_IsAccepted(const MFRC522_Card_t *card)
   {
       return RfidAuth_IsAuthorized(card);
   }
   ```
4. Sửa `RTC_Process()` bỏ toàn bộ UART debug blocking và **cập nhật `app_snapshot.rtc_ok = false`** khi lỗi:
   ```c
   static void RTC_Process(void)
   {
       DS1307_Time_t time;

       if (!DS1307_ReadTime(&time)) {
           app_snapshot.rtc_ok = false;
           if (DS1307_GetLastStatus() == DS1307_STATUS_I2C_ERROR) {
               (void)DS1307_RecoverI2CBus();
           }
           return;
       }

       app_snapshot.rtc_ok = true;
       app_snapshot.hour   = time.hour;
       app_snapshot.minute = time.minute;
       app_snapshot.second = time.second;
       app_snapshot.date   = time.date;
       app_snapshot.month  = time.month;
       app_snapshot.year   = time.year;
   }
   ```
5. Trong `Rfid_Process()`, cập nhật `app_snapshot.rc522_ok = MFRC522_CheckConnection();` và nếu mất kết nối thì gọi định kỳ `MFRC522_Init()` (không gọi liên tục mỗi vòng lặp để tránh `HAL_Delay` trong init chặn đo gas; ví dụ mỗi 1000–2000 ms).

---

## 6. Quy trình lắp đặt & bring-up từng bước

### Bước 1: Kiểm tra trước khi cấp nguồn (nguội)
- [ ] So khớp toàn bộ dây theo bảng mục 2.1.
- [ ] Đo thông mạch giữa các điểm `GND` của tất cả module.
- [ ] Đảm bảo **chân `VCC` và `GND` không chập** (đo điện trở).
- [ ] Kiểm tra riêng mạch chia áp MQ-6: nối nguồn 5 V vào `AO` giả lập (hoặc chân 5 V), đo tại điểm giữa trước khi cắm vào `PA5` → phải ra khoảng **`1.75–1.85 V`**.
- [ ] Kiểm tra riêng DS1307: cấp 5 V (chưa nối `SCL`/`SDA` vào STM32), đo áp `SCL` và `SDA` → nếu ~5 V thì xử lý pull-up trước (xem mục 3.3).
- [ ] Xác nhận RC522 đang đấu vào chân **`3V`**, không phải `5V`.

### Bước 2: Chạy firmware bring-up (`PeripheralTest_*`)
Trong `main.c` (chỉ khi test riêng phần cứng):
```c
#include "peripheral_test.h"

/* Trong USER CODE BEGIN 2 (sau MX_GPIO_Init, MX_I2C3_Init, MX_SPI4_Init, MX_USART1_UART_Init): */
PeripheralTest_RunStartupChecks(&huart1, &hi2c3);

/* Trong while (1): */
uint32_t now = HAL_GetTick();
PeripheralTest_PollRtc(&huart1, now);
PeripheralTest_PollRfid(&huart1, now);
```
Mở Hercules / Serial Terminal: **115200 bps, 8N1, No flow control**.

### Bước 3: Kiểm tra kết quả trên Serial Terminal
1. **I2C3 Scan:** kỳ vọng thấy `0x41` (STMPE811 onboard) và `0x68` (DS1307). Nếu dùng Tiny RTC sẽ thấy thêm `0x50` (AT24C32).
2. **DS1307:** lần đầu khởi tạo giờ mặc định (`CH=0`). Đợi 5–10 giây thấy giây tăng đều. Bấm nút **RESET** trên kit (hoặc ngắt nguồn kit 30 giây nhưng giữ pin RTC) → cấp lại → xác nhận `[RTC] PASS - Gio dang chay hop le` và giờ không quay về mốc cũ.
3. **MFRC522:** kỳ vọng `VersionReg=0x91` (v1.0), `0x92` (v2.0) hoặc `0x88` (clone FM17522). Nếu ra `0x00` hoặc `0xFF` → kiểm tra lại nguồn 3.3 V, dây `PE2/PE3/PE4/PE5/PE6` và tiếp xúc breadboard.
4. **Lấy UID thẻ thật:** đưa từng thẻ/keyfob lại gần anten (1–3 cm). Ghi lại chuỗi `UID=XX:XX:XX:XX` in trên UART rồi điền vào `rfid_default_cards[]` trong [rfid_auth.c](../Core/Src/rfid_auth.c). Build & nạp lại → thẻ đã khai báo phải báo `AUTHORIZED`, thẻ lạ phải báo `DENIED`.
5. **Kiểm tra xử lý mất kết nối:**
   - Tạm rút dây `SDA` hoặc `SCL` của DS1307 → phải in `[RTC] ERROR: NOT_CONNECTED` / `I2C_ERROR` và **không treo chương trình** (vẫn polling RFID bình thường). Cắm lại → phải tự phục hồi.
   - Tạm rút dây `MISO` hoặc `CS` của RC522 → phải in `[RFID] WARN - Mat ket noi RC522` và **không treo chương trình** (vẫn đọc RTC bình thường). Cắm lại → phải tự nhận lại.

### Bước 4: Xử lý sự cố nhanh

| Hiện tượng | Nguyên nhân thường gặp | Cách xử lý |
|---|---|---|
| `I2C3 SCAN` không thấy `0x68` | Chưa nối chung GND, ngược SDA/SCL, thiếu nguồn 5 V cho DS1307 | Kiểm tra `PA8=SCL`, `PC9=SDA`, đo 5 V tại chân `VCC–GND` module |
| `I2C3 SCAN` treo / `LAST_ERR` khác 0 | Chập bus hoặc pull-up 5 V làm sai mức/khóa bus | Ngắt nguồn, đo điện trở SDA/SCL–GND và kiểm tra mục 3.3 |
| DS1307 báo `CLOCK_HALTED` | Pin backup hết/chưa lắp hoặc module mới xuất xưởng | Lắp pin, gọi `DS1307_InitializeIfNeeded()` hoặc `DS1307_SetTime()` |
| DS1307 mất giờ sau khi tắt nguồn kit | Pin hết / tiếp xúc đế pin lỏng / `D1` mạch sạc | Đo pin (~3.0 V cho CR2032), kiểm tra cực tính & chân đế |
| RC522 báo `VersionReg=0x00` hoặc `0xFF` | Cắm nhầm 5 V, dây `MISO/MOSI` đảo, thiếu 3.3 V, `CS`/`RST` sai | Đo 3.3 V tại RC522, kiểm tra `PE2=SCK`, `PE5=MISO`, `PE6=MOSI`, `PE4=CS`, `PE3=RST` |
| RC522 nhận `VersionReg` đúng nhưng không đọc được thẻ | Nguồn 3.3 V yếu / nhiễu, thẻ khác tần số (125 kHz EM4100) | Thử tụ `100 nF` sát VCC–GND, kiểm tra thẻ là **13.56 MHz (Mifare/NTAG)** |

---

## 7. Bảng kiểm thử phần cứng (điền kết quả thật trên kit)

> [!IMPORTANT]
> Chưa chạy trên phần cứng vật lý tại máy phát triển; các ô dưới đây để **Kiên điền sau khi kiểm thử thực tế trên kit STM32F429**.

| Mã | Hạng mục kiểm thử | Tiêu chí đạt | Kết quả thực tế | Trạng thái |
|---|---|---|---|---|
| HW-01 | Đo điện áp nguồn 5 V (có tải MQ-6) | 4.75 V – 5.25 V ổn định | _Chưa đo_ | `[ ]` |
| HW-02 | Đo điện áp nguồn 3.3 V cấp RC522 | 3.20 V – 3.40 V | _Chưa đo_ | `[ ]` |
| HW-03 | Đo `R_top`, `R_bottom`, `RL` thực tế | Ghi rõ sai số để bàn giao Mạnh | _Chưa đo_ | `[ ]` |
| HW-04 | Đo `V_ADC` tại `PA5` khi `V_AO = 5 V` | ≈ 1.79 V (< 3.3 V) | _Chưa đo_ | `[ ]` |
| HW-05 | Quét `I2C3` | Thấy `0x41` (STMPE811) và `0x68` (DS1307) | _Chưa đo_ | `[ ]` |
| HW-06 | DS1307 chạy liên tục & giữ giờ khi reset | Sai số ≤ 1 s trong 10 phút; không về mốc cũ khi reset | _Chưa đo_ | `[ ]` |
| HW-07 | DS1307 mất kết nối (rút SDA/SCL) | Báo lỗi, không treo; tự phục hồi khi cắm lại | _Chưa đo_ | `[ ]` |
| HW-08 | RC522 đọc `VersionReg` | Khác `0x00` và `0xFF` (thường `0x91`/`0x92`/`0x88`) | _Chưa đo_ | `[ ]` |
| HW-09 | RC522 đọc UID thẻ được phép | Trả đúng UID, trạng thái `AUTHORIZED` | _Chưa đo_ | `[ ]` |
| HW-10 | RC522 từ chối thẻ lạ | Trạng thái `DENIED` | _Chưa đo_ | `[ ]` |
| HW-11 | RC522 mất kết nối | Báo lỗi, không treo; tự nhận lại khi cắm lại | _Chưa đo_ | `[ ]` |
| HW-12 | Nút B1 (`PA0`) và LED `PG13`/`PG14` | Đọc đúng HIGH/LOW; LED sáng/tắt đúng | _Chưa đo_ | `[ ]` |

### Danh sách ảnh mạch cần chụp bàn giao (`docs/images/`)
- [ ] `docs/images/toan-canh-mach.jpg`: ảnh tổng thể kết nối kit + MQ-6 + DS1307 + RC522 + USB–TTL.
- [ ] `docs/images/mach-chia-ap-mq6.jpg`: cận cảnh mạch chia áp `18 kΩ / 10 kΩ` và phép đo VOM.
- [ ] `docs/images/log-uart-bringup.png`: ảnh chụp Hercules hiển thị `I2C3 SCAN`, `RTC PASS`, `RFID PASS`, `AUTHORIZED/DENIED`.
