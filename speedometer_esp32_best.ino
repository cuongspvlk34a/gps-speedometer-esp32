/************************************************************************************
 *  Dự án   : GPS Speedometer — Đồng hồ tốc độ GPS
 *  Nền tảng : ESP32 DevKit thường (không phải ESP32-C3)
 *  Phiên bản: Best — tổng hợp ưu điểm từ 2 bản code
 *
 *  TỔNG HỢP TỪ 2 BẢN CODE:
 *  ✅ Anti-jitter tốc độ (moving average 5 mẫu)     ← từ code ESP32-C3
 *  ✅ Hiển thị HDOP (độ chính xác GPS)              ← từ code ESP32-C3
 *  ✅ Hiển thị "NO FIX" khi chưa bắt được vệ tinh  ← từ code ESP32-C3
 *  ✅ LED báo trạng thái GPS (GPIO2)                ← từ code tôi
 *  ✅ Lệnh UBX tăng GPS lên 5Hz                    ← từ code tôi
 *  ✅ Lệnh UBX tắt NMEA thừa                       ← từ code tôi
 *  ✅ Múi giờ UTC+7, AM/PM đúng chuẩn              ← từ code tôi
 *  ✅ clearBuffer/sendBuffer (không nhấp nháy)      ← từ code tôi
 *
 *  KẾT NỐI PHẦN CỨNG:
 *  ┌─────────────┬───────────────────────────────┐
 *  │  NEO-6MV2   │        ESP32 DevKit           │
 *  ├─────────────┼───────────────────────────────┤
 *  │     TX      │  GPIO 16 (RX2)                │
 *  │     RX      │  GPIO 17 (TX2)                │
 *  │     VCC     │  5V                           │
 *  │     GND     │  GND                          │
 *  └─────────────┴───────────────────────────────┘
 *  ┌─────────────┬───────────────────────────────┐
 *  │ OLED SSD1306│        ESP32 DevKit           │
 *  ├─────────────┼───────────────────────────────┤
 *  │     SDA     │  GPIO 21                      │
 *  │     SCL     │  GPIO 22                      │
 *  │     VCC     │  3.3V                         │
 *  │     GND     │  GND                          │
 *  └─────────────┴───────────────────────────────┘
 *
 *  LED GPIO2 (có sẵn trên DevKit):
 *  - Nháy 10Hz → Không nhận dữ liệu GPS (kiểm tra dây TX/RX)
 *  - Nháy  1Hz → Đang tìm vệ tinh (mang ra ngoài trời)
 *  - Nháy  5Hz → Đã bắt được sóng GPS ✅
 *
 *  THƯ VIỆN CẦN CÀI:
 *  - U8g2      by olikraus
 *  - TinyGPS++ by Mikal Hart (v1.0.3)
 *
 *  Board URL:
 *  https://dl.espressif.com/dl/package_esp32_index.json
 ************************************************************************************/

#include <Arduino.h>
#include <Wire.h>
#include <U8g2lib.h>
#include <HardwareSerial.h>
#include <TinyGPS++.h>

// ---------------------------------------------------------------------------
// OLED SSD1306 128x64 — I2C phần cứng ESP32 thường (SDA=21, SCL=22)
// ---------------------------------------------------------------------------
U8G2_SSD1306_128X64_NONAME_F_HW_I2C u8g2(U8G2_R0, U8X8_PIN_NONE);

// ---------------------------------------------------------------------------
// GPS NEO-6MV2 — UART2 của ESP32 thường
// ---------------------------------------------------------------------------
#define GPS_RX_PIN 16
#define GPS_TX_PIN 17
HardwareSerial neogps(2);
TinyGPSPlus gps;

// ---------------------------------------------------------------------------
// LED BÁO TRẠNG THÁI — GPIO2 có sẵn trên ESP32 DevKit
// ---------------------------------------------------------------------------
#define LED_PIN 2

enum GPSStatus { NO_SERIAL, NO_FIX, HAS_FIX };
GPSStatus    gpsStatus  = NO_SERIAL;
unsigned long lastBlink  = 0;
bool          ledState   = false;

// ---------------------------------------------------------------------------
// MÚI GIỜ Việt Nam UTC+7
// ---------------------------------------------------------------------------
const int TIMEZONE_HOURS = 8;

// ---------------------------------------------------------------------------
// THÔNG SỐ MÀN HÌNH
// ---------------------------------------------------------------------------
const int X_MAX    = 128;
const int Y_MAX    = 62;
const int X_CENTER = X_MAX / 2;
const int Y_CENTER = Y_MAX / 2 + 14;
const int ARC      = 22;

int needle_pos = 0;
int xx         = 0;

// ---------------------------------------------------------------------------
// BITMAP LOGO VỆ TINH (20x20)
// ---------------------------------------------------------------------------
#define SAT_LOGO_W 20
#define SAT_LOGO_H 20
const unsigned char sat_logo[] = {
  0x00,0x01,0x00, 0x80,0x07,0x00, 0xc0,0x06,0x00, 0x60,0x30,0x00,
  0x60,0x78,0x00, 0xc0,0xfc,0x00, 0x00,0xfe,0x01, 0x00,0xff,0x01,
  0x80,0xff,0x00, 0xc0,0x7f,0x06, 0xc0,0x3f,0x06, 0x80,0x1f,0x0c,
  0x80,0x4f,0x06, 0x19,0xc6,0x03, 0x1b,0x80,0x01, 0x73,0x00,0x00,
  0x66,0x00,0x00, 0x0e,0x00,0x00, 0x3c,0x00,0x00, 0x70,0x00,0x00
};

// ---------------------------------------------------------------------------
// BIẾN GPS
// ---------------------------------------------------------------------------
double lat      = 0.0, lng = 0.0;
String gps_hour = "00", gps_min = "00";
String ampm_str = "AM";
int    gps_sec  = 0;
int    num_sat  = 0;
int    gps_speed = 0;
String heading  = "--";
float  hdop_val = 99.9;   // ← HDOP: <1.0 xuất sắc, <2.0 tốt, >5.0 kém
bool   gps_fix  = false;

// ---------------------------------------------------------------------------
// ANTI-JITTER TỐC ĐỘ — Moving average 5 mẫu
// Kim đồng hồ không giật lắc khi GPS dao động nhẹ
// ---------------------------------------------------------------------------
#define SPEED_SAMPLES 5
int speed_buf[SPEED_SAMPLES] = {0, 0, 0, 0, 0};
int speed_idx = 0;

int smoothSpeed(int raw) {
  speed_buf[speed_idx] = raw;
  speed_idx = (speed_idx + 1) % SPEED_SAMPLES;
  int sum = 0;
  for (int i = 0; i < SPEED_SAMPLES; i++) sum += speed_buf[i];
  return sum / SPEED_SAMPLES;
}

// ===========================================================================
// CẤU HÌNH GPS QUA CHÂN TX — Lệnh UBX
// ===========================================================================
void sendUBX(const uint8_t *cmd, uint16_t len) {
  neogps.write(cmd, len);
  delay(100);
}

void disableUnnecessaryNMEA() {
  // Tắt GLL, GSV, VTG, GSA — chỉ giữ GGA và RMC
  const uint8_t off_GLL[] = {0xB5,0x62,0x06,0x01,0x08,0x00,0xF0,0x01,0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x2A};
  const uint8_t off_GSV[] = {0xB5,0x62,0x06,0x01,0x08,0x00,0xF0,0x03,0x00,0x00,0x00,0x00,0x00,0x00,0x02,0x38};
  const uint8_t off_VTG[] = {0xB5,0x62,0x06,0x01,0x08,0x00,0xF0,0x05,0x00,0x00,0x00,0x00,0x00,0x00,0x04,0x46};
  const uint8_t off_GSA[] = {0xB5,0x62,0x06,0x01,0x08,0x00,0xF0,0x02,0x00,0x00,0x00,0x00,0x00,0x00,0x01,0x31};
  sendUBX(off_GLL, sizeof(off_GLL));
  sendUBX(off_GSV, sizeof(off_GSV));
  sendUBX(off_VTG, sizeof(off_VTG));
  sendUBX(off_GSA, sizeof(off_GSA));
  Serial.println("[GPS] Da tat NMEA khong can thiet");
}

void setGPS_5Hz() {
  // UBX-CFG-RATE: 200ms = 5Hz
  const uint8_t rate5Hz[] = {
    0xB5,0x62,0x06,0x08,0x06,0x00,
    0xC8,0x00, 0x01,0x00, 0x01,0x00,
    0xDE,0x6A
  };
  sendUBX(rate5Hz, sizeof(rate5Hz));
  Serial.println("[GPS] Da set 5Hz");
}

// ===========================================================================
// LED BÁO TRẠNG THÁI
// ===========================================================================
void updateStatusLED() {
  unsigned long now = millis();

  if (gps.charsProcessed() < 10)    gpsStatus = NO_SERIAL;
  else if (!gps_fix)                 gpsStatus = NO_FIX;
  else                               gpsStatus = HAS_FIX;

  uint16_t interval = (gpsStatus == NO_SERIAL) ? 100 :
                      (gpsStatus == NO_FIX)    ? 1000 : 200;

  if (now - lastBlink > interval) {
    ledState = !ledState;
    digitalWrite(LED_PIN, ledState);
    lastBlink = now;
  }
}

// ===========================================================================
// CHUYỂN ĐỔI MÚI GIỜ UTC → UTC+7 + AM/PM
// ===========================================================================
void convertToLocalTime(int &hour, int &minute) {
  hour += TIMEZONE_HOURS;
  if (hour >= 24) hour -= 24;
  if (hour < 0)   hour += 24;

  if      (hour == 0)  { ampm_str = "AM"; hour = 12; }
  else if (hour < 12)  { ampm_str = "AM"; }
  else if (hour == 12) { ampm_str = "PM"; }
  else                 { ampm_str = "PM"; hour -= 12; }
}

// ===========================================================================
// VẼ ĐỒNG HỒ TRÊN OLED
// ===========================================================================
void gauge(uint8_t angle) {

  u8g2.setFont(u8g2_font_chikita_tr);

  // Viền đồng hồ
  u8g2.drawCircle(X_CENTER, Y_CENTER, ARC+6, U8G2_DRAW_UPPER_RIGHT);
  u8g2.drawCircle(X_CENTER, Y_CENTER, ARC+4, U8G2_DRAW_UPPER_RIGHT);
  u8g2.drawCircle(X_CENTER, Y_CENTER, ARC+6, U8G2_DRAW_UPPER_LEFT);
  u8g2.drawCircle(X_CENTER, Y_CENTER, ARC+4, U8G2_DRAW_UPPER_LEFT);

  // Số mặt đồng hồ
  u8g2.drawStr(30,  47, "0");
  u8g2.drawStr(24,  35, "25");
  u8g2.drawStr(33,  24, "50");
  u8g2.drawStr(59,  16, "100");
  u8g2.drawStr(87,  24, "150");
  u8g2.drawStr(94,  35, "175");
  u8g2.drawStr(96,  47, "200");

  u8g2.setCursor(54, 32);
  u8g2.print("km/h");
  u8g2.setCursor(50, 39);
  u8g2.print("SPEED");

  // Kim đồng hồ
  float x1 = sin(2.0 * angle * 2.0 * 3.14159 / 360.0);
  float y1 = cos(2.0 * angle * 2.0 * 3.14159 / 360.0);
  u8g2.drawLine(X_CENTER, Y_CENTER,
                (int)(X_CENTER + ARC * x1),
                (int)(Y_CENTER - ARC * y1));
  u8g2.drawDisc(X_CENTER, Y_CENTER, 5, U8G2_DRAW_UPPER_LEFT);
  u8g2.drawDisc(X_CENTER, Y_CENTER, 5, U8G2_DRAW_UPPER_RIGHT);

  // Góc trên trái: logo vệ tinh + số vệ tinh
  u8g2.drawXBM(0, 0, SAT_LOGO_W, SAT_LOGO_H, sat_logo);
  u8g2.setCursor(21, 14); u8g2.print(num_sat);

  // HDOP dưới logo vệ tinh — chỉ hiện khi có dữ liệu hợp lệ
  u8g2.setCursor(0, 26);
  if (hdop_val < 50.0) {
    u8g2.print("H:"); u8g2.print(hdop_val, 1);
  } else {
    u8g2.print("H:--");
  }

  // Góc trên phải: hướng di chuyển
  u8g2.setCursor(108, 14); u8g2.print(heading);

  // Dưới trái: tọa độ hoặc NO FIX
  if (gps_fix) {
    u8g2.setCursor(0, 55); u8g2.print(lat, 4);
    u8g2.setCursor(0, 62); u8g2.print(lng, 4);
  } else {
    u8g2.setCursor(0, 55); u8g2.print("NO FIX");
    u8g2.setCursor(0, 62);
    u8g2.print("Sat:"); u8g2.print(num_sat);
  }

  // Dưới phải: thời gian HH:MM AM/PM
  u8g2.setFont(u8g2_font_profont11_tr);
  u8g2.setCursor(83, 58); u8g2.print(gps_hour);
  u8g2.drawStr(96, 58, (gps_sec % 2 == 0) ? ":" : " ");
  u8g2.setCursor(101, 58); u8g2.print(gps_min);
  u8g2.setCursor(113, 58); u8g2.print(ampm_str);

  // Giữa dưới: số tốc độ lớn
  u8g2.setFont(u8g2_font_profont22_tr);
  u8g2.setCursor((gps_speed > 99) ? 47 : 54, 62);
  if (gps_speed < 10) u8g2.print("0");
  u8g2.print(gps_speed);
}

// ===========================================================================
// ĐỌC VÀ XỬ LÝ DỮ LIỆU GPS
// ===========================================================================
void Get_GPS() {
  num_sat = gps.satellites.value();

  // HDOP — độ chính xác định vị
  if (gps.hdop.isValid()) {
    hdop_val = gps.hdop.value() / 100.0f;
  }

  // Vị trí + tốc độ (có anti-jitter)
  if (gps.location.isValid()) {
    gps_fix   = true;
    gps_speed = smoothSpeed((int)gps.speed.kmph());
    lat       = gps.location.lat();
    lng       = gps.location.lng();
    heading   = String(gps.cardinal(gps.course.value()));
  } else {
    gps_fix   = false;
    gps_speed = smoothSpeed(0);  // giảm mượt về 0 khi mất fix
  }

  // Thời gian + múi giờ
  if (gps.time.isValid()) {
    int h = gps.time.hour();
    int m = gps.time.minute();
    gps_sec = gps.time.second();

    convertToLocalTime(h, m);

    gps_hour = (h < 10) ? "0" + String(h) : String(h);
    gps_min  = (m < 10) ? "0" + String(m) : String(m);
  }
}

void Read_GPS() {
  boolean newData = false;
  // Lần đầu boot GPS chưa ổn định → chờ 1000ms
  // Sau khi GPS đã có dữ liệu → chỉ cần 200ms (phù hợp 5Hz)
  uint16_t timeout = (gps.charsProcessed() < 10) ? 1000 : 200;

  for (unsigned long start = millis(); millis() - start < timeout;) {
    while (neogps.available()) {
      if (gps.encode(neogps.read())) {
        newData = true;
        break;
      }
    }
  }
  if (newData) Get_GPS();
}

// ===========================================================================
// SETUP
// ===========================================================================
void setup() {
  Serial.begin(115200);
  Serial.println("\n[BOOT] GPS Speedometer ESP32 - Best Version");

  pinMode(LED_PIN, OUTPUT);
  digitalWrite(LED_PIN, LOW);

  // ESP32 thường: SDA=21, SCL=22 (mặc định, không cần Wire.begin())
  u8g2.begin();
  Serial.println("[OLED] SSD1306 san sang");

  neogps.begin(9600, SERIAL_8N1, GPS_RX_PIN, GPS_TX_PIN);
  Serial.println("[GPS] UART2 san sang @ 9600 baud");

  delay(1000);
  disableUnnecessaryNMEA();
  setGPS_5Hz();

  Serial.println("[BOOT] San sang!");
}

// ===========================================================================
// LOOP
// ===========================================================================
void loop() {
  Read_GPS();
  updateStatusLED();

  needle_pos = map(gps_speed, 0, 200, 0, 90);
  xx = needle_pos;
  if (xx < 45) xx += 135;
  else         xx -= 45;

  // clearBuffer/sendBuffer — không nhấp nháy (tốt hơn firstPage/nextPage)
  u8g2.clearBuffer();
  gauge((uint8_t)xx);
  u8g2.sendBuffer();
}
