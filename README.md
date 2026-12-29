# Hệ thống giám sát và cảnh báo rò rỉ khí gas

**Bài tập lớn môn Hệ nhúng – IT4210**

- **Vi điều khiển:** STM32F429
- **Giao diện:** TouchGFX
- **Thành viên:** Nam, Kiên, Mạnh, Huy
- **Repository tham khảo:** [HeNhungIT4210_L5](https://github.com/hoangthi36/HeNhungIT4210_L5)

## 1. Giới thiệu và mục tiêu

Đề tài xây dựng hệ thống nhúng giám sát nồng độ khí gas theo thời gian thực. Thiết bị sử dụng cảm biến MQ-6 để thu thập dữ liệu, STM32F429 để xử lý tín hiệu và màn hình TouchGFX để hiển thị nồng độ, thời gian, đồ thị và trạng thái cảnh báo.

Mục tiêu của nhóm là thiết kế nguyên mẫu có khả năng đo liên tục, cảnh báo khi vượt ngưỡng, cho phép người dùng cấu hình ngưỡng và truyền dữ liệu về máy tính. Hệ thống hướng đến mô hình ứng dụng tại hộ gia đình, nhà hàng nhỏ và bếp ăn tập thể.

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
| 1 | Dưới 1000 | SAFE – dưới ngưỡng demo |
| 2 | Từ 1000 đến 2000 | WARNING – cảnh báo rò rỉ |
| 3 | Trên 2000 | DANGER – cảnh báo nguy hiểm |

Đề xuất dùng hai ngưỡng T1 = 1000 và T2 = 2000 ppm mặc định như project tham khảo. Khi chỉnh sửa, cần đảm bảo `0 <= T1 < T2 <= 9999`. Theo cách hiểu đề bài, giá trị đúng bằng T2 thuộc mức WARNING; nhóm cần thống nhất điều kiện biên này giữa code và tài liệu.

Các mức trên phục vụ thuật toán và demo, không phải ngưỡng an toàn đã được kiểm định.

### 2.3. Yêu cầu phi chức năng

- **Thời gian thực:** Thu thập dữ liệu và cảnh báo liên tục, kể cả khi người dùng đang cài đặt ngưỡng.
- **Độ chính xác:** Lọc nhiễu ADC, hiệu chuẩn cảm biến, hiển thị rõ khi có lỗi hoặc vượt dải đo.
- **Độ tin cậy:** Lỗi RTC, RFID hoặc kết nối máy tính không được làm dừng giám sát gas.
- **Khả năng sử dụng:** Giao diện trực quan, phân biệt rõ các mức cảnh báo.
- **Bảo mật:** Chỉ cho phép thẻ được cấp quyền thay đổi ngưỡng.
- **Khả năng bảo trì:** Tách riêng driver, backend và giao diện.

## 3. Kiến trúc hệ thống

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

### 3.1. Linh kiện và kết nối

Các chân dưới đây được tham chiếu từ file `GASL5.ioc` của repository mẫu; cần đối chiếu với kit nhóm sử dụng trước khi lắp đặt.

| Linh kiện | Vai trò | Giao tiếp / chân |
|---|---|---|
| STM32F429 Discovery | Bộ xử lý trung tâm, LCD | LTDC / TouchGFX |
| MQ-6 | Đo khí LPG | ADC1_IN5 – PA5 |
| DS1307 | Cung cấp ngày giờ | I2C3: SCL PA8, SDA PC9 |
| RC522 | Đọc thẻ RFID | SPI4: SCK PE2, MISO PE5, MOSI PE6; CS PE4, RST PE3 |
| Nút B1 | Điều hướng | PA0 |
| LED xanh, đỏ | Cảnh báo | PG13, PG14 |
| USB–TTL phù hợp mức logic | Gửi dữ liệu sang PC | USART1: TX PA9, RX PA10 |
| Điện trở và nguồn | Mạch chia áp, cấp nguồn | Kiểm tra điện áp và dòng theo linh kiện |

### 3.2. Luồng xử lý dữ liệu

```text
MQ-6 → Điện áp analog → Mạch chia áp → ADC → Lọc trung bình
     → Quy đổi điện áp → Tính Rs/R0 → Ước lượng ppm
     → So sánh ngưỡng → Cập nhật LED / LCD / USART
```

Công thức tham khảo:

- V_ADC = ADC_raw × V_REF / 4095 (ADC 12-bit).
- V_MQ6 = V_ADC × (R_top + R_bottom) / R_bottom.
- Rs = RL × (Vc − V_MQ6) / V_MQ6.
- ppm = 10^((log10(Rs/R0) − B) / M).

R0, RL và các hệ số M, B cần được xác định, hiệu chuẩn phù hợp với module và khí cần đo. Không đưa trực tiếp tín hiệu analog vượt mức điện áp cho phép của ADC vào STM32.

### 3.3. Thiết kế giao diện

| Màn hình | Nội dung |
|---|---|
| Dashboard | Nồng độ ppm, voltage, ngày giờ, trạng thái, thanh phân mức và vạch ngưỡng. |
| Graph | Đồ thị line của ppm theo thời gian, hai đường ngưỡng và trạng thái cảnh báo. |
| Settings | Xác thực RFID, bàn phím số 0–9, xóa, lưu và thoát; kiểm tra tính hợp lệ của ngưỡng. |

### 3.4. Mục tiêu thời gian xử lý

| Tác vụ | Chu kỳ đề xuất |
|---|---|
| Thu mẫu ADC | Liên tục |
| Lọc và tính ppm | 100 ms |
| Đánh giá cảnh báo | Sau mỗi lần cập nhật ppm |
| Dashboard | 100–250 ms |
| Thêm điểm đồ thị | 500 ms |
| RTC | 1 giây |
| USART | 100–500 ms |
| RFID | 200 ms khi mở Settings |
| Nút B1 | Mỗi vòng lặp |

Đây là mục tiêu thiết kế, chưa phải kết quả benchmark. Cần đo độ trễ trên kit thực tế.

## 4. Môi trường phát triển

| Công cụ | Mục đích |
|---|---|
| STM32CubeIDE | Viết, build và debug firmware. |
| STM32CubeMX | Cấu hình ADC, DMA, I2C, SPI, USART, GPIO và TouchGFX. |
| TouchGFX Designer | Thiết kế và mô phỏng giao diện. |
| ST-LINK | Nạp chương trình, debug trên kit. |
| Hercules / Serial Terminal | Nhận và kiểm tra dữ liệu USART. |
| Git / GitHub | Quản lý mã nguồn và phối hợp nhóm. |
| Đồng hồ vạn năng | Kiểm tra nguồn và tín hiệu analog. |

## 5. Phân công nhiệm vụ

| Thành viên | Phụ trách chính | Sản phẩm bàn giao |
|---|---|---|
| **Nam** | Kiến trúc hệ thống, backend và tích hợp | Backend tích hợp, logic cảnh báo, xử lý B1, USART, sơ đồ hệ thống. |
| **Kiên** | Phần cứng và ngoại vi | Sơ đồ kết nối, mạch phần cứng, driver RTC và RC522, cấu hình GPIO/I2C/SPI. |
| **Mạnh** | Thu thập và xử lý dữ liệu | ADC + DMA, lọc dữ liệu, chuyển đổi điện áp/ppm, đánh giá sai số và timing. |
| **Huy** | Giao diện TouchGFX | Dashboard, Graph, Settings, kết nối Model–View–Presenter với backend. |

### Nam – Kiến trúc hệ thống và tích hợp

- Phân tích yêu cầu và thiết kế luồng hoạt động.
- Xây dựng hoặc hoàn thiện `app_backend.c` và cấu trúc dữ liệu `AppSnapshot`.
- Xử lý nút B1, phân mức cảnh báo, nhấp nháy LED và gửi USART.
- Tích hợp kiểm tra quyền RFID, ngưỡng hợp lệ và các module.
- Tổng hợp kết quả kiểm thử, đảm bảo việc đo không bị gián đoạn khi mở Settings.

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
- Kiểm tra các điểm biên 999, 1000, 2000, 2001 ppm bằng dữ liệu mô phỏng.
- Đánh giá nhiễu, chu kỳ lấy mẫu và độ trễ xử lý; bàn giao `mq6.c` và bảng kiểm thử.

### Huy – Thiết kế giao diện TouchGFX

- Thiết kế Dashboard hiển thị voltage, ppm, RTC và mức cảnh báo.
- Thiết kế Graph với đường line và hai đường ngưỡng thay đổi được.
- Thiết kế Settings, trạng thái xác thực RFID và bàn phím nhập ngưỡng 4 chữ số.
- Liên kết giao diện với backend qua Model–View–Presenter.
- Kiểm thử chuyển màn hình bằng B1, lịch sử đồ thị và lỗi hiển thị.

**Trách nhiệm chung:** Cả bốn thành viên tham gia kiểm thử tích hợp, viết phần báo cáo phụ trách và chuẩn bị demo bảo vệ. Phân công trên là đề xuất, có thể điều chỉnh theo năng lực thực tế của nhóm.

## 6. Các điểm cần hoàn thiện từ repository tham khảo

Qua đối chiếu trước đó với README, file cấu hình và các tệp nguồn chính của project mẫu:

| Hạng mục | Công việc cần làm | Phụ trách | Trạng thái |
|---|---|---|---|
| ADC + DMA | Kiểm tra luồng mẫu ADC qua DMA. | Mạnh | Đã có ADC DMA và lấy trung bình 32 mẫu. Cần kiểm tra trên kit. |
| MQ-6 | Hệ số ppm trong code là giá trị ước lượng, cần hiệu chuẩn và xử lý ngoài dải. | Mạnh | Đã có công thức ước lượng ppm. Cần hiệu chuẩn cảm biến. |
| RFID | Kiểm tra quyền chỉnh ngưỡng theo UID thẻ trong bản demo. | Kiên, Nam | Backend đã kiểm tra danh sách UID. Cần thay UID mẫu bằng UID thẻ thật và thử trên kit. |
| RTC | Kiểm tra thời gian đúng, duy trì khi reset và báo lỗi khi mất kết nối. | Kiên | **Đã xong driver cải tiến** ([ds1307.c](Core/Src/ds1307.c)); chờ kiểm thử thực tế trên kit. |
| USART | Kiểm tra truyền liên tục và giảm bản tin debug blocking. | Nam | Backend đã gửi qua DMA. Cần kiểm tra truyền liên tục trên kit. |
| Graph | Kiểm tra lịch sử đồ thị khi vào lại màn hình. | Huy, Nam | Backend đã lưu lịch sử. Cần thử chuyển màn hình trên kit. |
| Settings | Kiểm tra nhập 0000–9999, T1 < T2 và thao tác lưu/hủy. | Huy, Nam | Đã có mã nhập và lưu ngưỡng. Cần thử thao tác trên màn hình cảm ứng. |
| Cảnh báo | Thống nhất điều kiện biên T2, xác minh hai LED hoạt động trong mọi màn hình. | Nam | T2 thuộc WARNING. Cần kiểm tra LED trên cả ba màn hình. |
| Kiểm thử | Build, nạp firmware và đánh giá trên phần cứng thật. | Cả nhóm | Đã có test mô phỏng backend, MQ-6, TouchGFX Model và driver. Cần thử trên kit. |

Cột trạng thái mô tả tiến độ của dự án hiện tại.

## 7. Các môi trường ứng dụng

| Môi trường | Nhu cầu | Hướng ứng dụng |
|---|---|---|
| Hộ gia đình | Theo dõi khu vực bếp LPG | Hiển thị đơn giản, cảnh báo tại chỗ, dễ quan sát. |
| Nhà hàng, quán ăn | Theo dõi sự thay đổi nồng độ trong bếp | Đồ thị thời gian thực, xác thực quản lý bằng RFID và log máy tính. |
| Bếp ăn tập thể, căng tin | Quản lý nhiều thiết bị sử dụng gas | Giám sát tập trung; có thể mở rộng thêm cảm biến. |
| Phòng thí nghiệm, đào tạo | Nghiên cứu hệ nhúng và cảm biến | Kiểm thử bằng dữ liệu mô phỏng hoặc nguồn tín hiệu analog an toàn. |

**Đối tượng trọng tâm:** Hộ gia đình và nhà hàng nhỏ. Các khu vực công nghiệp, kho gas hoặc môi trường nguy hiểm cần thiết bị chuyên dụng và yêu cầu chứng nhận riêng; nguyên mẫu sinh viên không phù hợp để thay thế hệ thống an toàn đã được kiểm định.

## 8. Kế hoạch thực hiện đề xuất

| Tuần | Công việc | Kết quả |
|---|---|---|
| 1 | Phân tích yêu cầu, thiết kế kiến trúc và chuẩn bị linh kiện. | Sơ đồ hệ thống, sơ đồ kết nối và kế hoạch nhóm. |
| 2 | Lắp mạch, phát triển driver, lấy mẫu ADC và thiết kế UI. | Đọc được ngoại vi; giao diện cơ bản. |
| 3 | Tích hợp backend, MQ-6, RTC, RFID, LED, USART và UI. | Ba màn hình hoạt động với dữ liệu thực hoặc mô phỏng. |
| 4 | Kiểm thử chức năng, timing, độ ổn định; viết báo cáo và chuẩn bị demo. | Firmware, mô hình, dữ liệu kiểm thử, báo cáo và slide. |

## 9. Checklist nghiệm thu

- [ ] ADC thu thập dữ liệu liên tục, DMA hoạt động đúng nếu sử dụng.
- [ ] Hiển thị voltage và ppm ước lượng; phát hiện lỗi hoặc vượt dải.
- [ ] RTC hiển thị ngày giờ chính xác, lỗi RTC không làm dừng đo.
- [ ] Phân loại đúng 3 mức cảnh báo và các trường hợp biên.
- [ ] Dashboard có thông tin và vạch ngưỡng cảnh báo.
- [ ] Graph cập nhật dữ liệu và hai vạch ngưỡng.
- [ ] Nhấn ngắn B1 chuyển giữa Dashboard và Graph.
- [ ] Giữ B1 trong 3 giây mở Settings.
- [ ] Thẻ được phân quyền mới thay đổi được cấu hình.
- [ ] Nhập ngưỡng hợp lệ trong phạm vi 0000–9999.
- [ ] LED PG13 và PG14 nhấp nháy khi vượt ngưỡng cảnh báo.
- [ ] USART tiếp tục gửi dữ liệu khi chuyển màn hình và cài đặt.
- [ ] Đánh giá độ trễ xử lý và độ ổn định khi chạy dài.
- [ ] Build và nạp firmware thành công lên kit vật lý.
- [ ] Hoàn thành báo cáo, slide và kịch bản demo.

## 10. Hướng mở rộng

- Lưu cấu hình ngưỡng qua các lần mất nguồn.
- Bổ sung buzzer, ghi log trên máy tính và giám sát từ xa.
- Mở rộng nhiều cảm biến và theo dõi nhiệt độ, độ ẩm.

## 11. Tài liệu tham khảo

- [Repository tham khảo – HeNhungIT4210_L5](https://github.com/hoangthi36/HeNhungIT4210_L5)
- [STM32F429/439 – STMicroelectronics](https://www.st.com/en/microcontrollers-microprocessors/stm32f429-439/documentation.html)
- [MQ-6 – Datasheet của nhà sản xuất Winsen](https://www.winsen-sensor.com/d/files/manual/mq-6.pdf)
- [TouchGFX Documentation](https://support.touchgfx.com/docs/introduction/welcome)

> **Lưu ý an toàn:** Đây là nguyên mẫu học tập, giá trị ppm và ngưỡng cảnh báo cần được hiệu chuẩn, đánh giá trước khi sử dụng ngoài môi trường demo. Không tạo rò rỉ gas thật để thử nghiệm, không dùng nguyên mẫu thay cho thiết bị cảnh báo gas được kiểm định.
