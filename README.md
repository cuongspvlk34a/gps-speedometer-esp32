# 🛰️ GPS Speedometer với ESP32 + NEO-6MV2 + OLED 0.96"

Đồng hồ tốc độ GPS hiển thị trên màn hình OLED 128x64, sử dụng ESP32 DevKit và module GPS NEO-6MV2. Dự án thực tế đã được kiểm nghiệm ngoài đường.

---

## 📸 Demo

> *(Thêm ảnh thực tế của bạn vào đây — chụp màn hình OLED đang chạy)*

---

## ✨ Tính năng

- 🏎️ Hiển thị **tốc độ km/h** dạng đồng hồ kim + số lớn
- 🧭 Hiển thị **hướng di chuyển** (N / S / E / W)
- 📍 Hiển thị **tọa độ GPS** (latitude / longitude)
- 🕐 Hiển thị **thời gian thực** UTC+8 (có thể chỉnh múi giờ), định dạng 12h AM/PM
- 🛰️ Hiển thị **số vệ tinh** đang kết nối + logo vệ tinh
- 📶 Hiển thị **HDOP** — chỉ số chất lượng tín hiệu GPS
- ❌ Hiển thị **"NO FIX"** rõ ràng khi chưa bắt được vệ tinh
- 💡 **LED GPIO2** báo trạng thái GPS trực quan (3 chế độ nháy)
- ⚡ Gửi lệnh **UBX** tăng GPS lên **5Hz** (mặc định 1Hz)
- 🔇 Tắt các câu NMEA không cần thiết — giảm tải xử lý
- 🎯 **Anti-jitter** tốc độ bằng moving average 5 mẫu

---

## 🧰 Linh kiện cần chuẩn bị

| Linh kiện | Số lượng | Ghi chú |
|-----------|----------|---------|
| ESP32 DevKit V1 | 1 | Board thường, không phải ESP32-C3 hay S2 |
| Module GPS NEO-6MV2 | 1 | GY-GPS6MV2, có antenna gốm nhỏ kèm theo |
| Màn hình OLED 0.96" SSD1306 | 1 | Giao tiếp I2C, 128x64 pixel |
| Dây cắm (jumper wire) | vài sợi | Loại đực-cái |
| Cáp USB | 1 | Nạp code và cấp nguồn |

---

## 🔌 Sơ đồ đấu nối

### NEO-6MV2 → ESP32

```
NEO-6MV2          ESP32 DevKit
   TX      ──────►  GPIO 16  (RX2)
   RX      ◄──────  GPIO 17  (TX2)
   VCC     ──────►  5V
   GND     ──────►  GND
```

> ⚠️ **Quan trọng:** Dùng **5V** cho NEO-6MV2, không dùng 3.3V — module cần đủ dòng khi khởi động.
> ⚠️ **TX nối RX, RX nối TX** — không nối cùng tên!

### OLED SSD1306 → ESP32

```
OLED SSD1306      ESP32 DevKit
   SDA     ──────►  GPIO 21
   SCL     ──────►  GPIO 22
   VCC     ──────►  3.3V
   GND     ──────►  GND
```

> ⚠️ OLED dùng **3.3V**, không dùng 5V.

### LED báo trạng thái

```
LED xanh có sẵn trên ESP32 DevKit = GPIO 2
Không cần đấu dây thêm.
```

---

## 💡 Ý nghĩa LED GPIO2

| Kiểu nháy | Tốc độ | Ý nghĩa | Cần làm |
|-----------|--------|---------|---------|
| Nháy rất nhanh | 10Hz | Không nhận dữ liệu GPS | Kiểm tra lại dây TX/RX |
| Nháy chậm | 1Hz | Đang tìm vệ tinh | Mang ra ngoài trời, chờ 1–3 phút |
| Nháy nhanh | 5Hz | Đã bắt được sóng GPS ✅ | Hoạt động bình thường |

---

## 📦 Cài đặt thư viện (Arduino IDE)

Vào **Sketch → Include Library → Manage Libraries**, tìm và cài:

| Thư viện | Tác giả | Phiên bản |
|----------|---------|-----------|
| **U8g2** | olikraus | Mới nhất |
| **TinyGPS++** | Mikal Hart | 1.0.3 |

---

## ⚙️ Thêm board ESP32 vào Arduino IDE

1. Vào **File → Preferences**
2. Dán URL sau vào **"Additional boards manager URLs"**:
```
https://dl.espressif.com/dl/package_esp32_index.json
```
3. Vào **Tools → Board → Boards Manager**, tìm **esp32** và cài
4. Chọn board: **Tools → Board → ESP32 Dev Module**

---

## 🚀 Nạp code

1. Kết nối ESP32 với máy tính qua cáp USB
2. Chọn đúng **Port** trong Arduino IDE
3. Mở file `speedometer_esp32_best.ino`
4. Nhấn **Upload** (Ctrl+U)
5. Đấu dây các module theo sơ đồ trên
6. Mang ra ngoài trời, chờ LED nháy nhanh 5Hz là GPS đã bắt được sóng ✅

---

## 🔧 Tùy chỉnh

Bạn có thể chỉnh các thông số sau ở đầu file `.ino`:

```cpp
// Múi giờ — đổi thành 7 nếu dùng UTC+7
const int TIMEZONE_HOURS = 8;

// Pin GPS
#define GPS_RX_PIN 16
#define GPS_TX_PIN 17

// Pin LED báo trạng thái
#define LED_PIN 2

// Số mẫu làm mượt tốc độ (tăng lên nếu kim giật)
#define SPEED_SAMPLES 5
```

---

## 📖 Hiểu về chỉ số HDOP

HDOP (Horizontal Dilution of Precision) hiển thị dưới dạng **H:x.x** trên màn hình:

| Giá trị HDOP | Chất lượng |
|-------------|------------|
| < 1.0 | Xuất sắc |
| 1.0 – 2.0 | Tốt |
| 2.0 – 5.0 | Chấp nhận được |
| > 5.0 | Kém, tốc độ có thể không chính xác |

---

## ❓ Câu hỏi thường gặp

**Q: Màn hình OLED không hiện gì?**
> Kiểm tra lại dây SDA/SCL. Thử đổi địa chỉ I2C: nếu module dùng `0x3C` thì giữ nguyên, nếu dùng `0x3D` thì cần sửa trong code.

**Q: LED nháy rất nhanh (10Hz), không thấy dữ liệu GPS?**
> Kiểm tra lại dây TX/RX — TX của NEO-6MV2 phải nối vào GPIO16, RX nối vào GPIO17. Không nối ngược.

**Q: Thời gian hiện 00:00 dù đã kết nối đúng dây?**
> GPS chưa bắt được vệ tinh. Mang ra ngoài trời thoáng, chờ 1–3 phút. LED sẽ chuyển từ nháy chậm sang nháy nhanh khi có fix.

**Q: LED nháy chậm 1Hz mãi không đổi?**
> Đang tìm vệ tinh. Đảm bảo ra ngoài trời, không đứng gần tòa nhà cao hay mái che. Lần đầu (cold start) có thể mất 3–5 phút.

**Q: Tốc độ hiện không chính xác?**
> HDOP còn cao (>2.0), cần ra nơi thoáng hơn để GPS bắt thêm vệ tinh. Hướng chỉ chính xác khi đi trên 5 km/h.

---

## 📜 License

MIT License — tự do sử dụng, chỉnh sửa và chia sẻ. Nếu hữu ích, hãy ⭐ star repo này!

---

## 🙏 Credits

- Code gốc tham khảo: [Tauseef Ahmad](https://www.youtube.com/channel/UCOXYfOHgu-C-UfGyDcu5sYw/) (speedometer-v2, 22 August 2022)
- Thư viện [TinyGPS++](http://arduiniana.org/libraries/tinygpsplus/) by Mikal Hart
- Thư viện [U8g2](https://github.com/olikraus/u8g2) by olikraus
- Datasheet NEO-6M: [u-blox official](https://content.u-blox.com/sites/default/files/products/documents/NEO-6_DataSheet_(GPS.G6-HW-09005).pdf)
