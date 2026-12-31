# Hệ thống giám sát và cảnh báo rò rỉ khí gas

**Bài tập lớn môn Hệ nhúng – IT4210**

- **Vi điều khiển:** STM32F429
- **Giao diện:** TouchGFX
- **Thành viên:** Nam, Kiên, Mạnh, Huy
- **Repository tham khảo:** [HeNhungIT4210_L5](https://github.com/hoangthi36/HeNhungIT4210_L5)

## 1. Giới thiệu và mục tiêu

Đề tài xây dựng hệ thống nhúng giám sát nồng độ khí gas theo thời gian thực. Thiết bị sử dụng cảm biến MQ-6 để thu thập dữ liệu, STM32F429 để xử lý tín hiệu và màn hình TouchGFX để hiển thị nồng độ, thời gian, đồ thị và trạng thái cảnh báo.

Mục tiêu của nhóm là thiết kế nguyên mẫu có khả năng đo liên tục, cảnh báo khi vượt ngưỡng, cho phép người dùng cấu hình ngưỡng và truyền dữ liệu về máy tính. Hệ thống hướng đến mô hình ứng dụng tại hộ gia đình, nhà hàng nhỏ và bếp ăn tập thể.

### Cấu trúc repository & tài liệu nhanh

| Thư mục / Tệp | Nội dung |
|---|---|
| `Core/Inc/`, `Core/Src/` | Backend ứng dụng (`app_backend`), driver RTC (`ds1307`), RFID (`mfrc522`, `rfid_auth`), quét I2C & bring-up (`i2c_scanner`, `peripheral_test`) |
| `src/mq6/` | Module thu mẫu ADC1 + DMA (`mq6_adc`) và xử lý tín hiệu/quy đổi ppm MQ-6 (`mq6`) — xem [src/mq6/README.md](src/mq6/README.md) |
| `TouchGFX/` | Thiết kế giao diện [GasMonitorF429.touchgfx](TouchGFX/GasMonitorF429.touchgfx) (TouchGFX 4.25.0) và mã nguồn MVP (`Model`, `DashboardScreen`, `GraphScreen`, `SettingsScreen`) |
| `firmware/` | **Project firmware STM32Cube + TouchGFX + FreeRTOS hoàn chỉnh để build & nạp trực tiếp lên kit** (`firmware/MyApplication/`) kèm bản nhị phân đã kiểm chứng [firmware/bin/target.elf](firmware/bin/target.elf) |
| `tests/`, [Makefile](Makefile) | Bộ kiểm thử đơn vị & tích hợp trên host (`make test`, pass 100% với `-Wall -Wextra -Werror`) |
| [docs/architecture.md](docs/architecture.md), `docs/images/` | Đặc tả kiến trúc 4 lớp, quy ước biên cảnh báo, timing budget và 3 sơ đồ trực quan (kiến trúc, luồng chạy, luồng dữ liệu) |
| [docs/kien-phan-cung-va-ngoai-vi.md](docs/kien-phan-cung-va-ngoai-vi.md) | BOM, sơ đồ chân, mạch chia áp MQ-6, lưu ý pull-up DS1307 và hướng dẫn lắp mạch |
| [docs/project_setup.md](docs/project_setup.md) | Checklist tạo project TouchGFX/CubeMX, cấu hình ngoại vi, build và nạp lên kit STM32F429I Discovery |
| [docs/test_report.md](docs/test_report.md) | Kết quả `make test`, thông số build/nạp trên kit thật, bảng kịch bản kiểm thử và kịch bản demo |

## 2. Yêu cầu của bài tập lớn

### 2.1. Yêu cầu chức năng

| Mã | Chức năng | Mô tả |
|---|---|---|
| FR01 | Thu thập dữ liệu | Đọc liên tục tín hiệu analog từ MQ-6 bằng ADC, ưu tiên DMA. |
| FR02 | Xử lý dữ liệu | Lọc nhiễu, chuyển ADC sang điện áp (V) và nồng độ ước lượng (ppm). |
| FR03 | Phân loại cảnh báo | Phân loại thành ba mức theo ngưỡng T1 và T2. |
| FR04 | Thời gian thực | Đọc ngày giờ từ DS1307 qua I2C. |
| FR05 | Dashboard | Hiển thị voltage, ppm, ngày giờ, mức cảnh báo và vạch ngưỡng. |
| FR06 | Graph | Hiển thị đồ thị ppm theo thời gian và đường ngưỡng cảnh báo. |
| FR07 | Điều hướng | Nhấn ngắn B1 để chuyển đổi giữa Dashboard và Graph. |
| FR08 | Settings | Giữ B1 trong 3 giây để mở màn hình cài đặt. |
| FR09 | Cấu hình ngưỡng | Nhập ngưỡng từ 0000 đến 9999 bằng bàn phím cảm ứng. |
| FR10 | Xác thực | Sử dụng RC522 để xác thực quyền sửa ngưỡng. |
| FR11 | Cảnh báo LED | Hai LED PG13 và PG14 nhấp nháy khi vượt ngưỡng cảnh báo. |
| FR12 | Truyền dữ liệu | Liên tục gửi dữ liệu giám sát qua USART về máy tính. |

### 2.2. Các mức cảnh báo mặc định

| Mức | Nồng độ ppm ước lượng | Trạng thái minh họa |
|---|---:|---|
| 1 | Dưới 100 | SAFE – dưới ngưỡng demo |
| 2 | Từ 100 đến 200 | WARNING – cảnh báo rò rỉ |
| 3 | Trên 200 | DANGER – cảnh báo nguy hiểm |

Hai ngưỡng mặc định đặt `T1 = 100` và `T2 = 200 ppm` để thuận tiện kiểm thử demo an toàn bằng hơi gas nhỏ từ bật lửa (có thể cấu hình lại bất kỳ giá trị nào thỏa `0 <= T1 < T2 <= 9999` qua màn hình Settings). Giá trị đúng bằng `T2` thuộc mức `WARNING`.

Các mức trên phục vụ thuật toán và demo, không phải ngưỡng an toàn đã được kiểm định.

### 2.3. Yêu cầu phi chức năng

- **Thời gian thực:** Thu thập dữ liệu và cảnh báo liên tục, kể cả khi người dùng đang cài đặt ngưỡng.
- **Độ chính xác:** Lọc nhiễu ADC, hiệu chuẩn cảm biến, hiển thị rõ khi có lỗi hoặc vượt dải đo.
- **Độ tin cậy:** Lỗi RTC, RFID hoặc kết nối máy tính không được làm dừng giám sát gas.
- **Khả năng sử dụng:** Giao diện trực quan, phân biệt rõ các mức cảnh báo.
- **Bảo mật:** Chỉ cho phép thẻ được cấp quyền thay đổi ngưỡng.
- **Khả năng bảo trì:** Tách riêng driver, backend và giao diện.

## 3. Kiến trúc hệ thống

![Sơ đồ kiến trúc hệ thống 4 lớp](docs/images/system-architecture.png)

```mermaid
flowchart LR
    MQ[MQ-6] --> ADC[ADC / DMA]
    ADC --> BE[STM32F429 Backend]
    RTC[DS1307] -->|I2C| BE
    RFID[RC522] -->|SPI| BE
    B1[User Button B1] -->|GPIO| BE
    BE --> SNAP[AppSnapshot]
    SNAP --> UI[TouchGFX]
    UI --> DASH[Dashboard]
    UI --> GRAPH[Graph]
    UI --> SET[Settings]
    SET -->|Ngưỡng hợp lệ| BE
    BE --> LED[LED PG13 và PG14]
    BE -->|USART| PC[Máy tính]
```

### 3.1. Linh kiện và kết nối thực tế

Sơ đồ chân dưới đây đã được lắp đặt, kiểm tra xung đột ngoại vi và chạy thực tế ổn định trên kit **STM32F429I Discovery**:

| Linh kiện | Vai trò | Giao tiếp / chân | Ghi chú phần cứng |
|---|---|---|---|
| STM32F429 Discovery | Bộ xử lý trung tâm, LCD 240×320 | LTDC / TouchGFX + cảm ứng `STMPE811` (`I2C3`, `0x41`) | Đã tắt 4 chân debug TouchGFX `PE2–PE5` để tránh xung đột với RC522 |
| MQ-6 | Đo nồng độ khí LPG | `ADC1_IN5` – `PA5` (`DMA2_Stream0` Circular) | Cấp nguồn `5 V` riêng cho dây đốt nóng; đầu ra `AO` qua cầu chia áp `18 kΩ / 10 kΩ` |
| DS1307 | Đồng hồ thời gian thực (RTC) | `I2C3`: `SCL PA8`, `SDA PC9` (`0x68`) | Dùng chung bus `I2C3` (`100 kHz`, 3.3 V) tuần tự trong `GUI_Task` với cảm ứng |
| RC522 | Đọc thẻ RFID xác thực | `SPI4`: `SCK PE2`, `MISO PE5`, `MOSI PE6`; `CS PE4`, `RST PE3` | Nguồn `3.3 V`, `SPI4` Prescaler 32 (~2.8 MHz) |
| Nút B1 | Điều hướng & mở Settings | `PA0` (`Pull-Down`, kích mức cao) | Nhấn ngắn `< 500 ms` đổi màn hình; giữ `≥ 3000 ms` mở/đóng Settings |
| LED xanh, đỏ | Cảnh báo tại chỗ | `PG13` (xanh), `PG14` (đỏ) | Hoạt động liên tục ở mọi màn hình (kể cả khi mở Settings) |
| ST-LINK VCP / USB–TTL | Gửi dữ liệu giám sát sang PC | `USART1`: `TX PA9`, `RX PA10` (`DMA2_Stream7`, `115200 8N1`) | Truyền trực tiếp qua ST-LINK Virtual COM Port (`COM3`) bằng cáp Mini-USB (có thể dùng USB–TTL rời nếu cần) |
| Điện trở & nguồn | Mạch chia áp, cấp nguồn | `18 kΩ` (`AO→PA5`), `10 kΩ` (`PA5→GND`), chung `GND` | Đảm bảo `V_PA5 ≤ 1.79 V < 3.3 V` ngay cả khi `V_MQ6 = 5.0 V` |

### 3.2. Luồng xử lý dữ liệu

![Sơ đồ luồng dữ liệu và xử lý tín hiệu](docs/images/data-flow.png)

```text
MQ-6 → Điện áp analog → Mạch chia áp → ADC1 + DMA (32 mẫu) → Lọc trung bình
     → Quy đổi điện áp → Tính Rs/R0 → Ước lượng ppm
     → Phân mức cảnh báo (SAFE / WARNING / DANGER / SENSOR_ERROR)
     → Cập nhật đồng thời LED / LCD TouchGFX / Ring Buffer Graph / USART1 DMA
```

Chuỗi công thức xử lý trong [`src/mq6/mq6.c`](src/mq6/mq6.c):

- $V_{\text{ADC}} = \dfrac{\text{ADC}_{\text{raw}}}{4095} \times V_{\text{REF}}$ (ADC 12-bit, $V_{\text{REF}} = 3.3\text{ V}$).
- $V_{\text{MQ6}} = V_{\text{ADC}} \times \dfrac{R_{\text{top}} + R_{\text{bottom}}}{R_{\text{bottom}}}$ (khôi phục điện áp gốc chân `AO` qua cầu chia áp $18\text{ k}\Omega / 10\text{ k}\Omega$).
- $R_s = R_L \times \dfrac{V_c - V_{\text{MQ6}}}{V_{\text{MQ6}}}$ (với $V_c = 5.0\text{ V}$, $R_L = 10\text{ k}\Omega$).
- $\text{ppm} = 10^{\left(\frac{\log_{10}(R_s / R_0) - B}{M}\right)}$ (đường đặc tuyến LPG log-log từ datasheet Winsen MQ-6).

Các tham số thực tế ($R_0 = 3665\ \Omega$, $M = -0.766$, $B = 1.319$, ngưỡng lỗi áp thấp $0.15\text{ V}$) đã được đo đạc, hiệu chuẩn trên nguồn `5 V` và tổng hợp đầy đủ tại mục 3.3.

### 3.3. Thông số kỹ thuật & hiệu chuẩn thực tế

#### Thông số mạch, cảm biến MQ-6 & ngoại vi

| Nhóm | Thông số | Giá trị áp dụng | Ghi chú |
|---|---|---|---|
| **ADC1 + DMA** | Độ phân giải / mẫu lọc | 12-bit (`0..4095`), **32 mẫu** | `PA5` (`ADC1_IN5`), `DMA2_Stream0` Circular, Sampling Time `480 cycles` |
| **Mạch chia áp** | `MQ6_R_TOP` / `MQ6_R_BOTTOM` | `18 kΩ` / `10 kΩ` | Hệ số chia `10/28 ≈ 0.357` → khi `V_MQ6 = 5.0 V`, `V_PA5 ≈ 1.79 V` (an toàn `< 3.3 V`) |
| **Cảm biến MQ-6** | `MQ6_VC` / `MQ6_VREF` | `5.0 V` / `3.3 V` | Bắt buộc cấp đủ `5 V` cho dây đốt nóng (`~33 Ω / ~150 mA`) để cảm biến ổn định |
| **Đặc tuyến MQ-6** | `MQ6_RL` / `MQ6_R0` / `M` / `B` | `10 kΩ` / `3665 Ω` / `-0.766` / `1.319` | Đường C₃H₈ (Winsen MQ-6 Fig. 3); `MQ6_R0` đã hiệu chuẩn theo nền thực tế |
| **Phát hiện lỗi MQ-6** | Áp thấp / Vượt dải | `< 0.15 V` (`SENSOR_ERROR`) / `> 4.98 V` hoặc `> 9999 ppm` (`DANGER`) | Tránh hiểu nhầm mất nguồn cảm biến thành `0 ppm / SAFE` |
| **Ngưỡng cảnh báo** | `T1` / `T2` mặc định | **`100 ppm`** / **`200 ppm`** | Cho phép chỉnh `0 <= T1 < T2 <= 9999` qua Settings; `ppm == T2` thuộc `WARNING` |
| **Nút B1 (`PA0`)** | Chống dội / Ngắn / Giữ | `30 ms` / `< 500 ms` / `≥ 3000 ms` | Hàng đợi FIFO 4 sự kiện; giữ 3 s mở Settings ngay, không lặp khi thả |
| **LED `PG13`/`PG14`** | Chu kỳ nhấp nháy | `SAFE`: xanh sáng; `WARNING`: `500 ms`; `DANGER`: `125 ms`; `ERROR`: luân phiên `250 ms` | Hoạt động liên tục ở mọi màn hình (kể cả khi mở Settings) |
| **RFID (`SPI4`)** | Thẻ được cấp quyền | UID **`B3:C0:8F:34`** (4 byte) | Hỗ trợ tối đa 8 thẻ (`APP_RFID_MAX_ALLOWED_CARDS`); `SPI4` Prescaler 32 (~2.8 MHz) |
| **RTC (`I2C3`)** | DS1307 + cảm ứng STMPE811 | `100 kHz` (7-bit: `0x68` & `0x41`) | Dùng chung `I2C3` mức 3.3 V; hỗ trợ phục hồi bus khi lỗi |
| **USART1 (`DMA`)** | Cấu hình & chu kỳ | `115200 8N1`, **`100 ms`**, `DMA2_Stream7` | Định dạng CSV: `GAS,YYYY-MM-DD,HH:MM:SS,ADC=...,ADC_MV=...,MQ6_MV=...,PPM=...,LEVEL=...,T1=...,T2=...,RTC=...,MQ6=...` |
| **Lịch sử Graph** | Ring buffer | **120 điểm** × `500 ms` = **60 giây** | Lưu tại backend, không bị xóa khi chuyển màn hình |

#### Tài nguyên & kết quả đo thực tế trên kit STM32F429I Discovery

- **Biên dịch (`arm-none-eabi-gcc 13.3`, TouchGFX 4.25.0):**
  - **FLASH:** `227.6 KB / 2 MB` (`10.85%`)
  - **RAM:** `84 KB / 192 KB` (`43.75%`)
  - **SDRAM:** `450 KB / 8 MB` (`5.49%`, framebuffer LCD 240×320 16-bit)
- **Kiểm thử tự động trên host (`make test`):** **PASS 100%** (0 lỗi, 0 cảnh báo ở `-Wall -Wextra -Werror`) — chi tiết tại [docs/test_report.md](docs/test_report.md).
- **Đo thực tế trên kit (nguồn MQ-6 `5 V` ổn định, `COM3 115200 8N1`):**
  - **Không khí sạch:** `ADC ≈ 985`, `ADC_MV ≈ 795 mV`, `MQ6_MV ≈ 2.22 V`, **`PPM ≈ 11–12 ppm` (`LEVEL=SAFE`)**.
  - **Nguồn khí test (bật lửa):** tăng vượt **`T1 = 100 ppm` (`WARNING`)** và **`T2 = 200 ppm` (`DANGER`, ghi nhận `240+ ppm`)**, sau khi quạt thoáng hồi về `SAFE`.
  - **Xác thực RFID & cảm ứng:** nhận thẻ `B3:C0:8F:34` (`AUTHORIZED`), chặn thẻ lạ (`DENIED`), lưu ngưỡng mới bằng bàn phím cảm ứng và cập nhật tức thì lên LCD/UART.

### 3.4. Thiết kế giao diện

| Màn hình | Nội dung |
|---|---|
| Dashboard | Nồng độ ppm, voltage, ngày giờ, trạng thái, thanh phân mức và vạch ngưỡng. |
| Graph | Đồ thị line của ppm theo thời gian, hai đường ngưỡng và trạng thái cảnh báo. |
| Settings | Xác thực RFID, bàn phím số 0–9, xóa, lưu và thoát; kiểm tra tính hợp lệ của ngưỡng. |

### 3.5. Luồng chạy & Chu kỳ lập lịch thời gian thực trong hệ thống

![Sơ đồ luồng chạy hệ thống và bộ lập lịch non-blocking](docs/images/execution-flow.png)

Toàn bộ các tác vụ nền được điều phối **non-blocking** bên trong `AppBackend_Tick(HAL_GetTick())` (gọi mỗi khung hình từ `Model::tick()` trong `GUI_Task`), sử dụng phép trừ không dấu `(uint32_t)(now_ms - last_tick) >= period` để tự chống tràn bộ đếm 32-bit và **không sử dụng `HAL_Delay()`**:

| Tác vụ | Chu kỳ thực tế | Cơ chế thực hiện |
|---|---|---|
| Thu mẫu `ADC1_IN5` | Liên tục (phần cứng) | `DMA2_Stream0` Circular 32 mẫu, báo xong qua ngắt `HAL_ADC_ConvCpltCallback` |
| Lọc trung bình & tính `ppm` | `100 ms` (10 Hz) | `Sensor_Process()` lấy trung bình 32 mẫu, quy đổi `ppm` và cập nhật `gas_level` |
| Phân loại cảnh báo | Tức thì | Chạy ngay sau mỗi chu kỳ đọc MQ-6 và ngay khi lưu ngưỡng `T1`/`T2` mới |
| Làm mới UI TouchGFX | `~16 ms` (60 Hz) | `Model::tick()` sao chép `AppSnapshot_t` cho Dashboard / Graph / Settings |
| Lưu lịch sử đồ thị | `500 ms` (2 Hz) | `GraphHistory_Push()` ghi nền vào ring buffer 120 điểm (60 giây gần nhất) |
| Đọc thời gian thực DS1307 | `1000 ms` (1 Hz) | `RTC_Process()` đọc `I2C3`, lỗi đặt `rtc_ok = false` nhưng không dừng đo gas |
| Truyền log `USART1` về PC | `100 ms` (10 Hz) | `UART_Process()` gửi CSV không chặn qua `HAL_UART_Transmit_DMA` |
| Quét thẻ RFID RC522 | `200 ms` *(chỉ khi mở Settings)* | `Rfid_Process()` kiểm tra whitelist; tắt hẳn khi ở ngoài Settings |
| Nút B1 & 2 LED `PG13`/`PG14` | Mỗi tick (`~16 ms`) | Chống dội B1 `30 ms` + hàng đợi FIFO 4 sự kiện; LED phản ứng tức thì khi đổi mức |

### 3.6. Các cải tiến & phần mở rộng đã thực hiện

So với yêu cầu cơ bản và repository tham khảo `HeNhungIT4210_L5`, nhóm đã thiết kế mới và mở rộng thêm các tính năng kỹ thuật sau:

| Hạng mục mở rộng / cải tiến | Repo tham khảo / Mức cơ bản | Giải pháp nhóm đã triển khai & kiểm chứng |
|---|---|---|
| **Thu mẫu ADC1 + DMA tự phục hồi** | Đọc ADC polling trong vòng lặp | `ADC1` + `DMA2_Stream0` Circular 32 mẫu (`mq6_adc.c`), không chiếm CPU và tự động gọi lại `MQ6_ADC_Start()` nếu mất vòng DMA. |
| **Phát hiện lỗi cảm biến & an toàn vượt dải** | Chưa phân biệt rút dây nguồn cảm biến với `0 ppm` | Bổ sung ngưỡng áp thấp `MQ6_V_LOW_ERR = 0.15 V` → báo rõ `SENSOR_ERROR` (`ERR` trên LCD + 2 LED nháy luân phiên `250 ms`); khi `over_range` (`> 4.98 V` hoặc `> 9999 ppm`) luôn ép mức `DANGER` kể cả khi `T2 = 9999`. |
| **Truyền dữ liệu `USART1 DMA` non-blocking** | Gọi `HAL_UART_Transmit` blocking kèm log debug `POINT A/B/C/D` | Loại bỏ hoàn toàn UART blocking; dùng 1 kênh `HAL_UART_Transmit_DMA` với buffer tĩnh 192 byte và kiểm tra `HAL_UART_STATE_READY`, gửi CSV đều 10 Hz không làm giật TouchGFX. |
| **Xác thực RFID Whitelist & Quản lý phiên Settings** | `Rfid_IsAccepted()` trả về `true` cho mọi thẻ | Quản lý danh sách trắng tối đa 8 UID (đã nạp thẻ thật `B3:C0:8F:34`), hiển thị đủ 5 trạng thái (`IDLE/WAITING/AUTHORIZED/DENIED/ERROR`), giữ `DENIED` `1.5 s`, chốt quyền suốt phiên để người dùng rảnh tay bấm phím cảm ứng và **tự thu hồi quyền ngay khi thoát Settings**. |
| **Máy trạng thái nút B1 + hàng đợi FIFO** | Mở Settings sau khi thả nút, dễ sót bấm | Chống dội `30 ms`, bỏ qua vùng trung gian `500..2999 ms`, giữ đủ `3000 ms` mở Settings **ngay lập tức** không lặp khi thả, kết hợp hàng đợi FIFO 4 phần tử cho UI. |
| **Ring Buffer 120 điểm & Auto-scale trục đo** | Chuyển màn hình bị mất lịch sử đồ thị; thang cố định khó nhìn khi đổi ngưỡng | Lưu nền 120 điểm (`60 s`) tại backend giúp khôi phục trọn vẹn đồ thị khi quay lại Graph; thanh mức Dashboard và trục Y của Graph tự co giãn theo `scaleMax = max(300, 1.5 × T2)` để vạch `T1`/`T2` luôn dễ quan sát. |
| **Cách ly lỗi & Phục hồi bus phần cứng** | Lỗi ngoại vi dễ làm treo hệ thống hoặc lỗi cảm ứng khi reset | Gỡ xung đột chân `PE2–PE5` TouchGFX/RC522; chạy `AppBackend_Tick()` tuần tự trong `GUI_Task` tránh tranh chấp `I2C3` giữa cảm ứng STMPE811 và DS1307; bổ sung phục hồi bus `I2C3` (16 xung SCL + STOP, timeout `50 ms`) và kiểm tra `TsDrv == NULL` + retry `ReadID` trong `STM32TouchController.cpp` chống `MemManage Fault`. |
| **Bộ kiểm thử tự động trên host & công cụ bring-up** | Kiểm thử thủ công hoàn toàn | Xây dựng bộ unit/integration test với mock HAL (`Makefile`, `tests/test_backend.c`, `tests/test_model_cpp.cpp`, `tests/test_drivers.c`) pass 100% ở `-Wall -Wextra -Werror`, kèm `i2c_scanner` và `peripheral_test` phục vụ kiểm tra nhanh phần cứng. |

## 4. Môi trường phát triển & Hướng dẫn kiểm thử nhanh

| Công cụ | Mục đích |
|---|---|
| STM32CubeIDE / `arm-none-eabi-gcc 13.3` | Viết, biên dịch và debug firmware STM32F429. |
| STM32CubeMX | Cấu hình ADC1+DMA, I2C3, SPI4, USART1+DMA, GPIO, FreeRTOS và TouchGFX. |
| TouchGFX Designer 4.25.0 | Thiết kế, sinh mã giao diện và chạy mô phỏng Simulator. |
| ST-LINK / `STM32_Programmer_CLI` | Nạp chương trình, verify Flash và debug trên kit. |
| Hercules / Serial Terminal | Nhận và giám sát gói tin CSV qua `USART1` (`115200 8N1`). |
| GNU Make + GCC/G++ (host) | Chạy bộ kiểm thử đơn vị & tích hợp tự động (`make test`). |
| Git / GitHub & Đồng hồ vạn năng | Quản lý mã nguồn, đo nguồn `5 V`/`3.3 V` và điện trở mạch chia áp. |

### Chạy kiểm thử tự động trên máy tính

```bash
make clean && make test
```

Kết quả mong đợi: cả 3 bộ kiểm thử (`test_backend`, `test_model_cpp`, `test_drivers`) cùng kiểm tra biên dịch Simulator (`model_sim_check.o`) đều **PASS 100%** với `-Wall -Wextra -Werror`.

### Giám sát dữ liệu trực tiếp qua Hercules (`USART1 DMA`)

- Cắm cáp Mini-USB vào cổng ST-LINK của kit → mở **Hercules** → tab **Serial** → chọn cổng `COM` tương ứng (VD: `COM3`), cấu hình **`115200`, `8`, `none`, `1`**, **Handshake: `OFF`** → bấm **Open**.
- Mẫu gói tin CSV thực tế nhận được mỗi `100 ms`:

```text
GAS,2026-01-01,09:00:12,ADC=985,ADC_MV=795,MQ6_MV=2226,PPM=12,LEVEL=SAFE,T1=100,T2=200,RTC=1,MQ6=1
GAS,2026-01-01,09:00:18,ADC=1510,ADC_MV=1217,MQ6_MV=3407,PPM=142,LEVEL=WARNING,T1=100,T2=200,RTC=1,MQ6=1
GAS,2026-01-01,09:00:21,ADC=1685,ADC_MV=1358,MQ6_MV=3802,PPM=245,LEVEL=DANGER,T1=100,T2=200,RTC=1,MQ6=1
GAS,2026-01-01,09:00:35,ADC=18,ADC_MV=14,MQ6_MV=40,PPM=0,LEVEL=SENSOR_ERROR,T1=100,T2=200,RTC=1,MQ6=0
```

> Hướng dẫn chi tiết cấu hình CubeMX/TouchGFX, build/nạp kit xem tại [docs/project_setup.md](docs/project_setup.md); bảng kịch bản kiểm thử và quy trình demo xem tại [docs/test_report.md](docs/test_report.md).

## 5. Phân công nhiệm vụ

| Thành viên | Phụ trách chính | Sản phẩm bàn giao |
|---|---|---|
| **Nam** | Kiến trúc hệ thống, backend và tích hợp | Backend tích hợp, logic cảnh báo, xử lý B1, USART, sơ đồ hệ thống. |
| **Kiên** | Phần cứng và ngoại vi | Sơ đồ kết nối, mạch phần cứng, driver RTC và RC522, cấu hình GPIO/I2C/SPI. |
| **Mạnh** | Thu thập và xử lý dữ liệu | ADC + DMA, lọc dữ liệu, chuyển đổi điện áp/ppm, đánh giá sai số và timing. |
| **Huy** | Giao diện TouchGFX | Dashboard, Graph, Settings, kết nối Model–View–Presenter với backend. |

### Nam – Kiến trúc hệ thống và tích hợp

- Phân tích yêu cầu, thiết kế kiến trúc 4 lớp và hợp đồng giao tiếp `AppSnapshot_t`.
- Xây dựng hoàn chỉnh tầng backend điều phối non-blocking (`app_backend.c`) với bộ lập lịch đa chu kỳ và ring buffer lịch sử đồ thị 120 điểm.
- Triển khai xử lý nút B1 (chống dội, giữ 3 s mở ngay, hàng đợi FIFO), phân mức cảnh báo, điều khiển 2 LED `PG13`/`PG14` và truyền CSV `USART1 DMA`.
- Tích hợp xác thực RFID theo whitelist/phiên Settings, validate ngưỡng `T1`/`T2` và cơ chế cách ly lỗi.
- Xây dựng bộ kiểm thử tự động (`make test`), xử lý tích hợp phần cứng trên STM32F429 (`PE2–PE5`, đồng bộ/phục hồi `I2C3`, bản vá `STM32TouchController`) và tổng hợp báo cáo kiểm thử.

> **Sản phẩm bàn giao của Nam:**
> - Đặc tả kiến trúc & hướng dẫn dựng firmware: [docs/architecture.md](docs/architecture.md), [docs/project_setup.md](docs/project_setup.md), [docs/test_report.md](docs/test_report.md)
> - Backend tích hợp: [app_backend.h](Core/Inc/app_backend.h), [app_backend.c](Core/Src/app_backend.c)
> - Bộ kiểm thử tự động: [Makefile](Makefile), [test_backend.c](tests/test_backend.c), [test_model_cpp.cpp](tests/test_model_cpp.cpp)

### Kiên – Phần cứng và giao tiếp ngoại vi

- Chuẩn bị STM32F429, MQ-6, DS1307, RC522, dây nối và nguồn.
- Thiết kế sơ đồ mạch, kiểm tra mạch chia áp và mức logic.
- Cấu hình I2C3, SPI4, GPIO; kiểm tra driver `ds1307.c` và `mfrc522.c`.
- Kiểm thử đọc ngày giờ, đọc UID thẻ và xử lý mất kết nối ngoại vi.
- Bàn giao sơ đồ chân, ảnh mạch và hướng dẫn lắp đặt.

> **Tài liệu & mã nguồn đã hoàn thiện cho phần việc của Kiên:**
> - Hướng dẫn phần cứng, sơ đồ chân, mạch chia áp, cấu hình CubeMX & bảng kiểm thử: [docs/kien-phan-cung-va-ngoai-vi.md](docs/kien-phan-cung-va-ngoai-vi.md)
> - Driver ngoại vi: [ds1307.c](Core/Src/ds1307.c) ([ds1307.h](Core/Inc/ds1307.h)), [mfrc522.c](Core/Src/mfrc522.c) ([mfrc522.h](Core/Inc/mfrc522.h))
> - Xác thực UID (demo, fail-closed): [rfid_auth.c](Core/Src/rfid_auth.c) ([rfid_auth.h](Core/Inc/rfid_auth.h))
> - Quét I2C3 & module bring-up: [i2c_scanner.c](Core/Src/i2c_scanner.c), [peripheral_test.c](Core/Src/peripheral_test.c)
> - Kiểm thử đơn vị chạy trên máy tính (mock HAL): [tests/test_drivers.c](tests/test_drivers.c)

### Mạnh – Thu thập và xử lý dữ liệu

- Cấu hình ADC1 và DMA, kiểm tra tính liên tục của mẫu đo.
- Lọc trung bình 32 mẫu, quy đổi ADC sang điện áp và ước lượng ppm.
- Nghiên cứu đặc tuyến MQ-6, hiệu chuẩn tham số và xử lý ngoài dải.
- Kiểm tra các điểm biên cảnh báo (`99, 100, 200, 201 ppm` mặc định và các ngưỡng cấu hình tùy chỉnh trong dải `0..9999`) bằng dữ liệu mô phỏng và khí test thực tế.
- Đánh giá nhiễu, chu kỳ lấy mẫu và độ trễ xử lý; bàn giao `mq6.c` và bảng kiểm thử.

> **Sản phẩm bàn giao của Mạnh:**
> - Mã nguồn & hướng dẫn hiệu chuẩn: [src/mq6/mq6.h](src/mq6/mq6.h), [src/mq6/mq6.c](src/mq6/mq6.c), [src/mq6/mq6_adc.h](src/mq6/mq6_adc.h), [src/mq6/mq6_adc.c](src/mq6/mq6_adc.c), [src/mq6/README.md](src/mq6/README.md)
> - Tài liệu đặc tuyến & kiểm thử: [docs/MQ6DataSheet.pdf](docs/MQ6DataSheet.pdf), [docs/MQ6Test.pdf](docs/MQ6Test.pdf)

### Huy – Thiết kế giao diện TouchGFX

- Thiết kế Dashboard hiển thị voltage, ppm, RTC và mức cảnh báo.
- Thiết kế Graph với đường line và hai đường ngưỡng thay đổi được.
- Thiết kế Settings, trạng thái xác thực RFID và bàn phím nhập ngưỡng 4 chữ số.
- Liên kết giao diện với backend qua Model–View–Presenter.
- Kiểm thử chuyển màn hình bằng B1, lịch sử đồ thị và lỗi hiển thị.

> **Sản phẩm bàn giao của Huy:**
> - Dự án giao diện TouchGFX: [TouchGFX/GasMonitorF429.touchgfx](TouchGFX/GasMonitorF429.touchgfx)
> - Lớp MVP & 3 màn hình: [Model.cpp](TouchGFX/gui/src/model/Model.cpp), [DashboardScreenView.cpp](TouchGFX/gui/src/dashboardscreen_screen/DashboardScreenView.cpp), [GraphScreenView.cpp](TouchGFX/gui/src/graphscreen_screen/GraphScreenView.cpp), [SettingsScreenView.cpp](TouchGFX/gui/src/settingsscreen_screen/SettingsScreenView.cpp)

**Trách nhiệm chung:** Cả bốn thành viên tham gia kiểm thử tích hợp trên kit thật, rà soát báo cáo và chuẩn bị demo bảo vệ.

## 6. Các môi trường ứng dụng

| Môi trường | Nhu cầu | Hướng ứng dụng |
|---|---|---|
| Hộ gia đình | Theo dõi khu vực bếp LPG | Hiển thị đơn giản, cảnh báo tại chỗ, dễ quan sát. |
| Nhà hàng, quán ăn | Theo dõi sự thay đổi nồng độ trong bếp | Đồ thị thời gian thực, xác thực quản lý bằng RFID và log máy tính. |
| Bếp ăn tập thể, căng tin | Quản lý nhiều thiết bị sử dụng gas | Giám sát tập trung; có thể mở rộng thêm cảm biến. |
| Phòng thí nghiệm, đào tạo | Nghiên cứu hệ nhúng và cảm biến | Kiểm thử bằng dữ liệu mô phỏng hoặc nguồn tín hiệu analog an toàn. |

**Đối tượng trọng tâm:** Hộ gia đình và nhà hàng nhỏ. Các khu vực công nghiệp, kho gas hoặc môi trường nguy hiểm cần thiết bị chuyên dụng và yêu cầu chứng nhận riêng; nguyên mẫu sinh viên không phù hợp để thay thế hệ thống an toàn đã được kiểm định.

## 7. Hướng phát triển tiếp theo

Ngoài các phần mở rộng kỹ thuật đã triển khai ở mục 3.6, hệ thống có thể tiếp tục nâng cấp theo các hướng sau:

- Lưu bền vững ngưỡng `T1`/`T2` và danh sách thẻ RFID vào Flash nội / EEPROM để giữ cấu hình sau khi mất nguồn.
- Bổ sung còi cảnh báo âm thanh (buzzer) và rơ-le ngắt van gas tự động khi vào trạng thái `DANGER`.
- Kết nối Wi-Fi/MQTT (ESP32/ESP8266) để ghi log dài hạn và gửi cảnh báo từ xa qua điện thoại.
- Mở rộng nhiều cảm biến (nhiệt độ, độ ẩm, khói CO) cho mô hình giám sát đa điểm.

## 8. Tài liệu tham khảo

- [Repository tham khảo – HeNhungIT4210_L5](https://github.com/hoangthi36/HeNhungIT4210_L5)
- [STM32F429/439 – STMicroelectronics](https://www.st.com/en/microcontrollers-microprocessors/stm32f429-439/documentation.html)
- [MQ-6 – Datasheet của nhà sản xuất Winsen](https://www.winsen-sensor.com/d/files/manual/mq-6.pdf)
- [TouchGFX Documentation](https://support.touchgfx.com/docs/introduction/welcome)

> **Lưu ý an toàn:** Đây là nguyên mẫu học tập, giá trị ppm và ngưỡng cảnh báo cần được hiệu chuẩn, đánh giá trước khi sử dụng ngoài môi trường demo. Không tạo rò rỉ gas thật để thử nghiệm, không dùng nguyên mẫu thay cho thiết bị cảnh báo gas được kiểm định.
