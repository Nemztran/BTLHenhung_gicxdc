# Báo cáo Kiểm thử & Kịch bản Demo

Tài liệu tổng hợp kết quả kiểm thử tự động (host unit tests), kết quả biên dịch/nạp trên kit **STM32F429I-DISC1**, bảng kịch bản kiểm thử hệ thống và kịch bản trình diễn bảo vệ.

---

## 1. Kiểm thử tự động trên máy tính (`make test`)

Toàn bộ logic cốt lõi (phân loại mức khí gas, xử lý MQ-6, state machine nút B1, điều khiển LED, UART DMA CSV, xác thực RFID whitelist, ring buffer Graph, cầu nối C/C++ TouchGFX Model và driver DS1307/MFRC522) được kiểm thử tự động với cờ biên dịch nghiêm ngặt `-Wall -Wextra -Werror`.

### Lệnh chạy
```bash
make clean && make test
```

### Kết quả thực tế
| Bộ kiểm thử | Mã nguồn | Trạng thái | Nội dung kiểm chứng |
|---|---|---|---|
| **Backend + MQ-6 Integration** | [tests/test_backend.c](../tests/test_backend.c) | **PASS** | Biên `0 / 999 / 1000 / 2000 / 2001 / 9999`, `over_range` luôn `DANGER` (kể cả khi `T2 = 9999`), lỗi cảm biến / DMA stall, RFID whitelist + giữ `DENIED` 1.5 s + khóa quyền khi thoát Settings, chống dội & nhấn ngắn/giữ 3 s nút B1, LED & UART DMA khi mở Settings (0 lần gọi blocking), ring buffer Graph quay vòng 130 mẫu, chịu lỗi ngoại vi và tràn `uint32_t` (`0xFFFFFF80 → 0x00000430`) |
| **TouchGFX Model C++ Bridge** | [tests/test_model_cpp.cpp](../tests/test_model_cpp.cpp) | **PASS** | Liên thông C/C++ giữa `AppBackend` và `Model`/`ModelListener`, cập nhật snapshot, sự kiện nút B1 và đọc lịch sử Graph |
| **TouchGFX Simulator Compile** | [TouchGFX/gui/src/model/Model.cpp](../TouchGFX/gui/src/model/Model.cpp) | **PASS** | Biên dịch sạch với `-DSIMULATOR -std=c++17 -Wall -Wextra -Werror` |
| **Hardware Drivers (Mock HAL)** | [tests/test_drivers.c](../tests/test_drivers.c) | **PASS** | `DS1307` (BCD, năm nhuận 2024/2026, chế độ 12h/24h, phát hiện `CH=1`, preset 1 lần qua reset, phục hồi bus I2C), `MFRC522` (UID 4/7 byte, CRC16 phần cứng, HLTA, chặn UID toàn `0x00`, lỗi SPI/version), `RfidAuth` (fail-closed), `I2C_Scanner` & `PeripheralTest` |

---

## 2. Kết quả biên dịch & nạp trên kit STM32F429I Discovery

- **Toolchain:** `arm-none-eabi-gcc 13.3.1` (STM32CubeIDE 2.0.0) + TouchGFX 4.25.0 + STM32CubeProgrammer CLI v2.21.0
- **Board kiểm thử:** `32F429IDISCOVERY` (STM32F429ZIT6, ST-LINK V2J48M35)
- **Mức sử dụng bộ nhớ:**
  - **FLASH:** `227.6 KB / 2 MB` (`10.85%`)
  - **RAM:** `84 KB / 192 KB` (`43.75%`)
  - **SDRAM:** `450 KB / 8 MB` (`5.49%`, framebuffer TouchGFX 240×320 RGB565)
- **Thông số firmware đã nạp:** `T1 = 100 ppm`, `T2 = 200 ppm`, `MQ6_R0 = 3665 Ω`, `MQ6_V_LOW_ERR = 0.15 V`, RFID whitelist `B3:C0:8F:34`.
- **Trạng thái nạp:** `Download verified successfully` (địa chỉ `0x08000000`, 0 lỗi, 0 cảnh báo mã ứng dụng).
- **Xác minh thực tế qua `USART1` (ST-LINK Virtual COM Port `115200 8N1`, chu kỳ `100 ms`):**
  - **Không khí sạch (MQ-6 cấp nguồn `5 V` ổn định):** `ADC ≈ 985`, `ADC_MV ≈ 795 mV`, `MQ6_MV ≈ 2.22 V`, **`PPM ≈ 11–12 ppm` (`LEVEL=SAFE`, `MQ6=1`)**.
  - **Test nguồn khí (bật lửa không đánh lửa):** tăng mượt qua `T1 = 100` (`WARNING`, 2 LED nháy chậm `500 ms`) và vượt `T2 = 200` (`DANGER`, ghi nhận `240+ ppm`, 2 LED nháy nhanh `125 ms`), sau đó hồi về `SAFE`.
  - **DS1307 RTC:** đọc thành công (`RTC=1`, đồng hồ tăng đều từng giây).
  - **RC522 & cảm ứng SettingsScreen:** đọc được thẻ thật **`B3:C0:8F:34`**, xác thực `AUTHORIZED`, nhập và lưu ngưỡng mới trực tiếp trên màn hình cảm ứng.

---

## 3. Bảng kịch bản kiểm thử hệ thống

| Mã | Nhóm | Nội dung kiểm thử | Kết quả kỳ vọng | Trạng thái |
|---|---|---|---|---|
| **HW-01** | Phần cứng | Đo nguồn 5 V (MQ-6/DS1307), 3.3 V (RC522) và mạch chia áp `PA5` | 5 V ổn định, RC522 đúng 3.3 V, `V_PA5 ≤ 1.79 V` | `[ ]` *(đo VOM & điền bảng [kien-phan-cung-va-ngoai-vi.md](kien-phan-cung-va-ngoai-vi.md))* |
| **TC-01** | Chức năng | Thu mẫu ADC1 + DMA & gửi USART1 DMA (`FR01`, `FR02`, `FR12`) | Dữ liệu `ADC`, `ADC_MV`, `MQ6_MV`, `PPM` cập nhật liên tục, không giật UI | `[x]` *(Host + Kit)* |
| **TC-02** | Biên | Phân loại 3 mức `999 / 1000 / 2000 / 2001` & `over_range` (`FR03`) | `999` SAFE; `1000..2000` WARNING; `>2000` & `over_range` DANGER | `[x]` *(Host test)* |
| **TC-03** | Giao diện | Dashboard hiển thị đủ thông số, màu cảnh báo & vạch ngưỡng (`FR05`) | Hiển thị ppm, điện áp, ngày giờ, trạng thái, thanh mức & `T1`/`T2` | `[x]` *(Kit)* |
| **TC-04** | Giao diện | Graph vẽ liên tục & khôi phục lịch sử 120 điểm khi đổi màn hình (`FR06`) | Không mất lịch sử khi chuyển `Dashboard ↔ Graph`, 2 đường ngưỡng đúng | `[x]` *(Host + Kit)* |
| **TC-05** | Điều hướng | Nút B1: bỏ nhiễu `<30 ms`, nhấn ngắn `<500 ms`, giữ `3000 ms` (`FR07`, `FR08`) | Nhấn ngắn đổi Dashboard/Graph; giữ 3 s mở Settings ngay không lặp | `[x]` *(Host + Kit)* |
| **TC-06** | Bảo mật & UI | RFID whitelist (`B3:C0:8F:34`) & bàn phím cảm ứng `0000–9999` (`FR09`, `FR10`) | Chặn khi chưa quét/thẻ lạ; thẻ hợp lệ cho lưu `0 <= T1 < T2 <= 9999`; tự khóa khi thoát | `[x]` *(Host + Kit)* |
| **TC-07** | Cảnh báo | 2 LED `PG13`/`PG14` nhấp nháy ở cả 3 màn hình (`FR11`) | SAFE xanh sáng; WARNING nháy 500 ms; DANGER nháy 125 ms; lỗi nháy luân phiên 250 ms | `[x]` *(Host + Kit)* |
| **FT-01** | Chịu lỗi | Mất nguồn/tín hiệu MQ-6 (`V_MQ6 < 0.15 V`) | Báo `ERR` / `SENSOR ERR`, 2 LED nháy luân phiên, không báo nhầm SAFE | `[x]` *(Host + Kit)* |
| **FT-02** | Chịu lỗi | Rút nóng DS1307 hoặc RC522 | Hiển thị `RTC ERR` / `RFID: ERROR`, đo gas, LED & UART vẫn chạy bình thường | `[x]` *(Host + Kit)* |
| **RT-01** | Hiệu chuẩn | Hiệu chuẩn `MQ6_R0 = 3665 Ω` & test với nguồn khí bật lửa ở nguồn `5 V` | Không khí sạch `~11–12 ppm` (`SAFE`); bật lửa vượt `T1=100` (`WARNING`) & `T2=200` (`DANGER`) | `[x]` *(Kit)* |
| **RT-02** | Ổn định | Chạy liên tục (soak test) 30–60 phút & đo timing tổng hợp | Không treo, không reset, log UART liên tục `100 ms` | `[ ]` *(thực hiện trước buổi bảo vệ)* |

---

## 4. Kịch bản demo bảo vệ (5–7 phút)

1. **Dashboard & Telemetry PC (`1 phút`):** Quan sát `DashboardScreen` (ppm, điện áp MQ-6, ngày giờ DS1307, mức `SAFE`, LED `PG13` sáng) song song dòng CSV liên tục trên Serial Terminal (`115200 8N1`).
2. **Graph & Lịch sử (`1 phút`):** Nhấn ngắn B1 sang `GraphScreen`, chuyển qua lại `Dashboard ↔ Graph` chứng minh lịch sử 60 giây không bị mất.
3. **Bảo mật RFID & Settings cảm ứng (`1.5 phút`):** Giữ B1 3 giây mở `SettingsScreen` → thử `SAVE` chưa quét thẻ (bị chặn) → quét thẻ lạ (`RFID: DENIED`) → quét thẻ hợp lệ `B3:C0:8F:34` (`RFID: AUTHORIZED`) → thử ngưỡng sai `T1 >= T2` (bị chặn) → lưu ngưỡng hợp lệ → xác nhận vạch ngưỡng cập nhật trên Dashboard, Graph và PC.
4. **Cảnh báo 3 mức & Real-time (`1.5 phút`):** Kích khí test an toàn (xả nhẹ bật lửa không đánh lửa / hơi cồn) để chuyển `SAFE → WARNING → DANGER`, quan sát 2 LED `PG13`/`PG14`; mở `Settings` ngay trong lúc cảnh báo để chứng minh LED và UART không bị gián đoạn.
5. **Cách ly lỗi (`1 phút`):** Tạm ngắt tín hiệu MQ-6 → hiện `SENSOR ERR` và LED nháy luân phiên; cắm lại → tự phục hồi.
