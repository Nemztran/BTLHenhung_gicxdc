# Module MQ-6

Đọc cảm biến khí gas MQ-6 qua ADC + DMA và tính ra nồng độ ppm.

> **Chưa hiệu chuẩn:** một số thông số vẫn là số tạm nên ppm chưa đúng. Xem mục "Số tạm" trước khi demo.

| File | Nhiệm vụ |
|---|---|
| `mq6_adc.c`, `mq6_adc.h` | Lấy số ADC từ cảm biến, trung bình 32 mẫu |
| `mq6.c`, `mq6.h` | Đổi số ADC ra điện áp và ppm, báo lỗi, báo vượt dải |

## Cách dùng

1. Thêm thư mục `src/mq6` vào Source Location và Include paths của project trong STM32CubeIDE.
2. Cấu hình ADC trong CubeMX theo bảng bên dưới.
3. Gọi `MQ6_ADC_Start()` một lần, sau khi ADC và DMA đã khởi tạo xong.
4. Chờ 100 ms, sau đó cứ 100 ms gọi `MQ6_ADC_Read()` một lần, chỉ gọi ở một nơi.
5. Nếu trả về `true`, đưa số ADC vào `MQ6_Process()` để ra ppm. Nếu trả về `false` thì không dùng số đó, module tự khởi động lại việc đo.

Cách hiểu kết quả:

| Kết quả | Nghĩa là | Cần làm |
|---|---|---|
| `MQ6_ADC_Read()` trả về `false` | Chưa có số đo mới | Báo lỗi cảm biến |
| `valid = false` | Tín hiệu gần 0 V, ví dụ MQ-6 mất nguồn. Không phát hiện được mọi kiểu đứt dây | Báo lỗi cảm biến |
| `over_range = true` | Gas vượt mức đo được, ppm dừng ở 9999 | Báo DANGER |
| Còn lại | Đo bình thường | So ppm với ngưỡng |

Theo ngưỡng của nhóm: dưới T1 là SAFE, từ T1 đến hết T2 là WARNING, trên T2 là DANGER.

## Cấu hình CubeMX

| Mục | Chọn |
|---|---|
| ADC1 | IN5, chân PA5, 12 bit |
| Continuous Conversion Mode | Enabled |
| DMA Continuous Requests | Enabled |
| Sampling Time | 480 cycles |
| DMA cho ADC1 | Circular, Half Word |
| Ngắt DMA của ADC1 trong NVIC | Enabled |

## Dễ nhầm

- **Không nối thẳng MQ-6 vào PA5.** Tín hiệu của MQ-6 có thể lên gần 5 V và làm hỏng chip, phải qua mạch chia áp.
- **Lỗi cảm biến không phải là 0 ppm.** Khi lỗi, đừng hiện 0 ppm hay SAFE, vì người dùng sẽ tưởng là an toàn.
- **Vượt dải thì báo DANGER luôn, không so với T2.** Nếu T2 đặt là 9999 mà vẫn so thì chỉ ra WARNING.
- **Chỉ để một bản code MQ-6 trong project.** Nếu nơi khác đã có `mq6.c`, `mq6.h` hoặc code đọc ADC1 riêng thì xóa đi, tránh trùng hàm và tranh nhau ADC.
- **Không viết thêm `HAL_ADC_ConvCpltCallback()`.** Hàm này đã có trong `mq6_adc.c`, cả project chỉ được có một. Cần dùng cho ADC khác thì thêm vào hàm có sẵn.

## Số tạm

Các số này nằm ở đầu `mq6.c`. Thay xong số nào thì đổi `[ ]` thành `[x]`.

Đo điện trở khi đã ngắt nguồn và tháo rời khỏi mạch, vì đo ngay trên mạch sẽ ra số sai.

| Xong | Tên | Đang để tạm | Lấy số thật ở đâu |
|---|---|---:|---|
| [ ] | `MQ6_R_TOP` | 18000 Ω | Đo điện trở nối từ MQ-6 tới PA5 |
| [ ] | `MQ6_R_BOTTOM` | 10000 Ω | Đo điện trở nối từ PA5 xuống GND |
| [ ] | `MQ6_RL` | 10000 Ω | Đo điện trở tải trên module MQ-6 |
| [ ] | `MQ6_VREF` | 3.3 V | Đo chân nguồn 3V của kit |
| [ ] | `MQ6_VC` | 5.0 V | Đo nguồn cấp cho MQ-6 |
| [x] | `MQ6_R0` | 3665 Ω | Đã hiệu chuẩn theo nền thực tế của module (không khí sạch `~11–12 ppm` ở nguồn `5 V`) |

> Lưu ý: Ngưỡng phát hiện lỗi cảm biến áp thấp `MQ6_V_LOW_ERR` trong `mq6.c` được đặt `0.15 V` (ngưỡng vượt dải trên giữ ở `Vc - 0.02 V = 4.98 V`).

Cách đo `MQ6_R0` (điện trở của cảm biến trong không khí sạch):

1. Thay hết các số còn lại trong bảng trước.
2. Cắm điện cho MQ-6 chạy trên 48 giờ. Nếu cảm biến đã cất từ 1 đến 6 tháng thì 72 giờ, trên 6 tháng thì 168 giờ.
3. Để cảm biến ở nơi thoáng, không có gas.
4. Đọc `rs_ohm` nhiều lần, chỉ lấy khi `valid = true` và `over_range = false`, tính trung bình rồi ghi vào `MQ6_R0`.

`MQ6_CURVE_M` và `MQ6_CURVE_B` lấy từ đường C3H8, Fig. 3 trong datasheet MQ-6 của Winsen, không cần thay.