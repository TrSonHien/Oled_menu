/*
  PROJECT: GIAO DIỆN MENU CẢM BIẾN DÙNG OLED VÀ STATE MACHINE
  Mô tả: Code Arduino sử dụng cấu trúc State Machine để quản lý các màn hình
  menu khác nhau (Nhiệt độ/Độ ẩm, Khoảng cách, Điều khiển RGB) trên màn hình OLED (SSD1306).

  Cấu trúc code mô phỏng theo phương pháp quản lý trạng thái từ dự án đồng hồ RTC.
  LƯU Ý: CẦN CÀI ĐẶT CÁC THƯ VIỆN SAU:
  1. Adafruit SSD1306
  2. Adafruit GFX
  3. DHT sensor library
*/

#include <Wire.h>
// Thư viện OLED: Cần cả hai thư viện GFX và SSD1306
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
// Thư viện Cảm biến Nhiệt độ/Độ ẩm (DHT)
#include <DHT.h>

// --- Định nghĩa Cấu hình Phần cứng ---

// Cấu hình OLED (Màn hình 128x64 I2C)
#define SCREEN_WIDTH 128 // Chiều rộng pixel
#define SCREEN_HEIGHT 64 // Chiều cao pixel
#define OLED_RESET -1    // Pin Reset (-1 nếu chia sẻ chân Arduino Reset)
Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, OLED_RESET);

// Cảm biến Nhiệt độ/Độ ẩm (Ví dụ: DHT11 hoặc DHT22)
#define DHTPIN 10     // Chân Data của DHT
#define DHTTYPE DHT11 // Hoặc DHT22
DHT dht(DHTPIN, DHTTYPE);

// Cảm biến Khoảng cách (Ultrasonic HC-SR04)
#define TRIG_PIN 9
#define ECHO_PIN 8

// LED RGB (Sử dụng 3 chân PWM để điều chỉnh độ sáng/màu)
#define LED_R_PIN 6 // PWM
#define LED_G_PIN 5 // PWM
#define LED_B_PIN 3 // PWM

// Quạt làm mát (sử dụng Digital Pin, có thể cần Relay)
#define FAN_PIN 4

// Joystick (Đầu vào Analog và Digital)
#define JOY_X A0 // Analog X
#define JOY_Y A1 // Analog Y
#define JOY_SW 7 // Digital Switch (Nút nhấn)

// Các nút bấm điều khiển Menu
#define BTN_MENU 17
#define BTN_OK 16
#define BTN_UP 15
#define BTN_DOWN 14

// --- Enum cho Quản lý Trạng thái Hệ thống (State Machine) ---

enum MenuState {
  NORMAL,                  // Màn hình chờ mặc định (ví dụ: Logo hoặc thông tin cơ bản)
  MAIN_MENU,               // Menu chính: Chọn giữa 3 chức năng
  TEMP_HUMIDITY_DISPLAY,   // Menu 1: Hiển thị T/H và điều khiển Quạt/LED
  DISTANCE_DISPLAY,        // Menu 2: Hiển thị Khoảng cách và điều khiển LED
  RGB_CONTROL,             // Menu 3: Điều chỉnh màu RGB bằng Joystick
};

enum RgbEditComponent {
  EDIT_RED,
  EDIT_GREEN,
  EDIT_BLUE
};

// --- Các Biến Toàn Cục ---

MenuState menuState = NORMAL;
int selectOptionIndex = 0; // Index cho MAIN_MENU

// Biến cho Menu 1 (T/H)
float temperature = 0.0;
float humidity = 0.0;
const float TEMP_THRESHOLD = 30.0; // Ngưỡng quá nhiệt độ (30 độ C)

// Biến cho Menu 2 (Khoảng cách)
long distance_cm = 0;
const int DISTANCE_THRESHOLD_RED = 10;
const int DISTANCE_THRESHOLD_YELLOW = 20;
const int DISTANCE_THRESHOLD_GREEN = 30;

// Biến cho Menu 3 (RGB)
int currentR = 0; // 0-255
int currentG = 0; // 0-255
int currentB = 0; // 0-255
RgbEditComponent rgbEditComponent = EDIT_RED;
const int RGB_ADJUST_STEP = 5; // Bước điều chỉnh cho giá trị RGB

// Chống dội nút
unsigned long lastButtonPressTime = 0;
const long debounceDelay = 200;

// --- Khai báo Nguyên mẫu Hàm ---
void showMenuDisplay(); // Hàm chính vẽ toàn bộ màn hình
void handleMainMenu();
void handleTempHumidity();
void handleDistance();
void handleRgbControl();
void setRgbLedColor(int r, int g, int b);
long readDistance();
bool isButtonPressed(int buttonPin);

// =======================================================
// --- Hàm Setup: Khởi tạo hệ thống ---
// =======================================================
void setup() {
  Serial.begin(115200);

  // 1. Khởi tạo OLED
  if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) { // Kiểm tra địa chỉ I2C (thường là 0x3C)
    Serial.println(F("Loi: Khong tim thay SSD1306"));
    for (;;) delay(100);
  }

  // 2. Khởi tạo Cảm biến và Pin
  dht.begin();
  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);
  pinMode(FAN_PIN, OUTPUT);
  digitalWrite(FAN_PIN, LOW); // Đảm bảo Quạt tắt ban đầu

  // LED RGB là OUTPUT PWM
  pinMode(LED_R_PIN, OUTPUT);
  pinMode(LED_G_PIN, OUTPUT);
  pinMode(LED_B_PIN, OUTPUT);
  setRgbLedColor(0, 0, 0); // Tắt LED ban đầu

  // Cấu hình Nút bấm và Joystick
  pinMode(BTN_MENU, INPUT_PULLUP);
  pinMode(BTN_OK, INPUT_PULLUP);
  pinMode(BTN_UP, INPUT_PULLUP);
  pinMode(BTN_DOWN, INPUT_PULLUP);
  pinMode(JOY_SW, INPUT_PULLUP); // Joystick Button

  // Màn hình khởi động
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(0, 0);
  display.println(F("Project Menu Cam Bien"));
  display.setTextSize(2);
  display.setCursor(0, 20);
  display.println(F("KHOI DONG..."));
  display.display();
  delay(2000);
  display.clearDisplay();
}

// ==================================================
// --- Hàm Loop: Vòng lặp chính ---
// ==================================================
void loop() {
  // Xử lý nút MENU (Chuyển trạng thái chính)
  if (isButtonPressed(BTN_MENU)) {
    if (menuState == NORMAL) {
      menuState = MAIN_MENU;
      selectOptionIndex = 0;
    } else {
      // Thoát khỏi mọi menu con về MAIN_MENU hoặc NORMAL
      if (menuState != MAIN_MENU) {
         menuState = MAIN_MENU;
      } else {
        menuState = NORMAL;
      }
    }
    display.clearDisplay(); // Xóa màn hình khi chuyển trạng thái menu lớn
  }

  // Xử lý logic dựa trên trạng thái hiện tại
  switch (menuState) {
    case NORMAL:
      // Hiển thị màn hình chờ đơn giản
      display.clearDisplay();
      display.setTextSize(2);
      display.setCursor(0, 0);
      display.println(F("CAM BIEN MENU"));
      display.setTextSize(1);
      display.setCursor(0, 20);
      display.println(F("Nhan MENU de bat dau"));
      display.setCursor(0, 35);
      display.println(F("Trang thai: NORMAL"));
      display.display();
      break;
    case MAIN_MENU:
      handleMainMenu();
      break;
    case TEMP_HUMIDITY_DISPLAY:
      handleTempHumidity();
      break;
    case DISTANCE_DISPLAY:
      handleDistance();
      break;
    case RGB_CONTROL:
      handleRgbControl();
      break;
    default:
      // Không làm gì
      break;
  }
}

// =======================================================
// --- CÁC HÀM XỬ LÝ STATE MACHINE (handle...) ---
// =======================================================

// --- MAIN_MENU ---
const char* mainMenuOptions[] = {
  "1. Nhiet Do/Do Am",
  "2. Cam Bien Khoang Cach",
  "3. Dieu Khien RGB"
};
const int numMainMenuOptions = sizeof(mainMenuOptions) / sizeof(mainMenuOptions[0]);

void handleMainMenu() {
  // Xử lý nút LÊN/XUỐNG để di chuyển trong menu
  if (isButtonPressed(BTN_UP)) {
    selectOptionIndex = (selectOptionIndex - 1 + numMainMenuOptions) % numMainMenuOptions;
  }
  if (isButtonPressed(BTN_DOWN)) {
    selectOptionIndex = (selectOptionIndex + 1) % numMainMenuOptions;
  }

  // Xử lý nút OK để chọn mục
  if (isButtonPressed(BTN_OK)) {
    display.clearDisplay();
    switch (selectOptionIndex) {
      case 0: menuState = TEMP_HUMIDITY_DISPLAY; break;
      case 1: menuState = DISTANCE_DISPLAY; break;
      case 2: menuState = RGB_CONTROL; break;
    }
    return; // Thoát ngay để chuyển trạng thái
  }

  // Vẽ Menu
  display.clearDisplay();
  display.setTextSize(1);
  display.setCursor(0, 0);
  display.println(F("--- MENU CHINH ---"));

  for (int i = 0; i < numMainMenuOptions; i++) {
    display.setCursor(0, 15 + i * 12);
    if (i == selectOptionIndex) {
      // Đảo màu cho mục được chọn
      display.setTextColor(SSD1306_BLACK, SSD1306_WHITE);
      display.print(F("> "));
    } else {
      display.setTextColor(SSD1306_WHITE);
      display.print(F("  "));
    }
    display.println(mainMenuOptions[i]);
  }
  display.setTextColor(SSD1306_WHITE);
  display.display();
}

// --- MENU 1: Nhiệt độ/Độ ẩm ---
void handleTempHumidity() {
  // 1. Đọc cảm biến (Chỉ đọc mỗi 2 giây để tránh lỗi DHT)
  static unsigned long lastReadTime = 0;
  if (millis() - lastReadTime > 2000) {
    humidity = dht.readHumidity();
    temperature = dht.readTemperature();
    lastReadTime = millis();
    
    // Xử lý lỗi đọc cảm biến
    if (isnan(humidity) || isnan(temperature)) {
      Serial.println(F("Loi doc cam bien DHT!"));
      return;
    }
  }

  // 2. Xử lý Logic Điều khiển
  if (temperature > TEMP_THRESHOLD) {
    // Quá nhiệt: Bật quạt, LED đỏ
    digitalWrite(FAN_PIN, HIGH);
    setRgbLedColor(255, 0, 0); // Đỏ
  } else {
    // Nhiệt độ bình thường: Tắt quạt, tắt LED
    digitalWrite(FAN_PIN, LOW);
    setRgbLedColor(0, 0, 0);
  }

  // 3. Hiển thị OLED
  display.clearDisplay();
  display.setTextSize(1);
  display.setCursor(0, 0);
  display.println(F("1. NHIET DO / DO AM"));
  display.drawFastHLine(0, 10, SCREEN_WIDTH, SSD1306_WHITE);

  display.setTextSize(2);
  display.setCursor(0, 15);
  display.print(F("T: "));
  display.print(temperature, 1);
  display.print(F(" C"));

  display.setCursor(0, 35);
  display.print(F("H: "));
  display.print(humidity, 1);
  display.print(F(" %"));

  display.setTextSize(1);
  display.setCursor(0, 55);

  if (temperature > TEMP_THRESHOLD) {
    display.setTextColor(SSD1306_BLACK, SSD1306_WHITE);
    display.print(F("  QUAN LY: BAT QUAT + LED DO  "));
  } else {
    display.print(F("Trang thai: Binh thuong"));
  }
  display.setTextColor(SSD1306_WHITE);
  display.display();
}

// --- MENU 2: Khoảng cách ---
void handleDistance() {
  // 1. Đọc cảm biến
  distance_cm = readDistance();

  // 2. Xử lý Logic Điều khiển LED
  if (distance_cm < DISTANCE_THRESHOLD_RED) {
    // < 10cm: Đỏ
    setRgbLedColor(255, 0, 0);
  } else if (distance_cm < DISTANCE_THRESHOLD_YELLOW) {
    // < 20cm: Vàng (Đỏ + Xanh Lá)
    setRgbLedColor(255, 255, 0);
  } else if (distance_cm < DISTANCE_THRESHOLD_GREEN) {
    // < 30cm: Xanh lá
    setRgbLedColor(0, 255, 0);
  } else {
    // > 30cm: Tắt LED
    setRgbLedColor(0, 0, 0);
  }

  // 3. Hiển thị OLED
  display.clearDisplay();
  display.setTextSize(1);
  display.setCursor(0, 0);
  display.println(F("2. CAM BIEN KHOANG CACH"));
  display.drawFastHLine(0, 10, SCREEN_WIDTH, SSD1306_WHITE);

  display.setTextSize(2);
  display.setCursor(0, 25);
  display.print(F("KC: "));
  if (distance_cm < 200) { // Hiển thị giá trị hợp lý
    display.print(distance_cm);
    display.print(F(" cm"));
  } else {
    display.print(F("Vuot tam"));
  }

  display.setTextSize(1);
  display.setCursor(0, 55);
  display.print(F("Nguong: "));

  // Hiển thị trạng thái ngưỡng
  if (distance_cm < DISTANCE_THRESHOLD_RED) {
    display.setTextColor(SSD1306_BLACK, SSD1306_WHITE);
    display.print(F(" <10cm (DO) "));
  } else if (distance_cm < DISTANCE_THRESHOLD_YELLOW) {
    display.setTextColor(SSD1306_BLACK, SSD1306_WHITE);
    display.print(F(" <20cm (VANG) "));
  } else if (distance_cm < DISTANCE_THRESHOLD_GREEN) {
    display.setTextColor(SSD1306_BLACK, SSD1306_WHITE);
    display.print(F(" <30cm (XANH) "));
  } else {
    display.print(F("An toan"));
  }
  display.setTextColor(SSD1306_WHITE);
  display.display();
}

// --- MENU 3: Điều khiển RGB bằng Joystick ---
void handleRgbControl() {
  // Đọc giá trị Joystick
  int joyX = analogRead(JOY_X);
  int joyY = analogRead(JOY_Y);
  bool joyBtnPressed = !digitalRead(JOY_SW); // Nút nhấn Joystick (Active LOW)

  // 1. Xử lý nút OK (hoặc Joystick SW) để chuyển đổi R/G/B đang chỉnh
  if (isButtonPressed(BTN_OK) || (joyBtnPressed && isButtonPressed(JOY_SW))) {
    switch (rgbEditComponent) {
      case EDIT_RED: rgbEditComponent = EDIT_GREEN; break;
      case EDIT_GREEN: rgbEditComponent = EDIT_BLUE; break;
      case EDIT_BLUE: rgbEditComponent = EDIT_RED; break;
    }
  }

  // 2. Xử lý Joystick X (trái/phải) để điều chỉnh giá trị
  int adjustValue = 0;
  if (joyX < 300) {
    adjustValue = -RGB_ADJUST_STEP; // Sang trái: Giảm
  } else if (joyX > 700) {
    adjustValue = RGB_ADJUST_STEP; // Sang phải: Tăng
  }

  // Hoặc dùng nút UP/DOWN để điều chỉnh giá trị
  if (isButtonPressed(BTN_UP)) {
    adjustValue = RGB_ADJUST_STEP;
  } else if (isButtonPressed(BTN_DOWN)) {
    adjustValue = -RGB_ADJUST_STEP;
  }

  if (adjustValue != 0) {
    switch (rgbEditComponent) {
      case EDIT_RED:
        currentR = constrain(currentR + adjustValue, 0, 255);
        break;
      case EDIT_GREEN:
        currentG = constrain(currentG + adjustValue, 0, 255);
        break;
      case EDIT_BLUE:
        currentB = constrain(currentB + adjustValue, 0, 255);
        break;
    }
  }

  // 3. Áp dụng màu mới cho LED
  setRgbLedColor(currentR, currentG, currentB);

  // 4. Hiển thị OLED
  display.clearDisplay();
  display.setTextSize(1);
  display.setCursor(0, 0);
  display.println(F("3. DIEU KHUYEN MAU RGB"));
  display.drawFastHLine(0, 10, SCREEN_WIDTH, SSD1306_WHITE);

  // Hiển thị R, G, B
  display.setTextSize(2);
  int lineY = 15;
  const int colX1 = 0;
  const int colX2 = 40;
  const int colX3 = 90;

  // Hiển thị R
  display.setCursor(colX1, lineY);
  if (rgbEditComponent == EDIT_RED) display.setTextColor(SSD1306_BLACK, SSD1306_WHITE);
  display.print(F("R:"));
  display.setCursor(colX2, lineY);
  display.print(currentR);
  display.setTextColor(SSD1306_WHITE);
  lineY += 20;

  // Hiển thị G
  display.setCursor(colX1, lineY);
  if (rgbEditComponent == EDIT_GREEN) display.setTextColor(SSD1306_BLACK, SSD1306_WHITE);
  display.print(F("G:"));
  display.setCursor(colX2, lineY);
  display.print(currentG);
  display.setTextColor(SSD1306_WHITE);
  lineY += 20;

  // Hiển thị B
  display.setCursor(colX1, lineY);
  if (rgbEditComponent == EDIT_BLUE) display.setTextColor(SSD1306_BLACK, SSD1306_WHITE);
  display.print(F("B:"));
  display.setCursor(colX2, lineY);
  display.print(currentB);
  display.setTextColor(SSD1306_WHITE);
  lineY += 20;

  // Vị trí con trỏ (dưới cùng)
  display.setTextSize(1);
  display.setCursor(0, 56);
  display.print(F("OK/JOY SW: Chon | JOY X/UP/DOWN: Chinh"));

  display.display();
}

// =======================================================
// --- CÁC HÀM TIỆN ÍCH (Utility Functions) ---
// =======================================================

/**
 * @brief Kiểm tra nút bấm với Debounce.
 * @param buttonPin Chân (pin) của nút bấm.
 * @return true nếu nút được nhấn.
 */
bool isButtonPressed(int buttonPin) {
  // Lấy trạng thái hiện tại (Giả sử INPUT_PULLUP, LOW là nhấn)
  bool isPressed = (digitalRead(buttonPin) == LOW);

  if (isPressed) {
    // Kiểm tra chống dội
    if ((millis() - lastButtonPressTime) > debounceDelay) {
      lastButtonPressTime = millis(); // Cập nhật thời điểm nhấn cuối
      return true;
    }
  }
  return false;
}

/**
 * @brief Đọc khoảng cách từ cảm biến Ultrasonic HC-SR04.
 * @return Khoảng cách tính bằng cm.
 */
long readDistance() {
  // Gửi xung ngắn (10 micro giây)
  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);
  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);

  // Đo thời gian xung phản hồi
  // timeout: 40000 micro giây tương đương 6.8m (tối đa cho HC-SR04)
  long duration = pulseIn(ECHO_PIN, HIGH, 40000);

  // Chuyển đổi thời gian thành khoảng cách (cm)
  // Công thức: distance = duration * 0.034 / 2
  // Ở đây: distance = duration / 58 (tương đương)
  long distance = duration / 58;

  // Giới hạn giá trị đọc để tránh lỗi
  return constrain(distance, 0, 200); // Giả sử tối đa 200 cm
}

/**
 * @brief Thiết lập màu cho LED RGB.
 * @param r Giá trị Đỏ (0-255).
 * @param g Giá trị Xanh Lá (0-255).
 * @param b Giá trị Xanh Dương (0-255).
 */
void setRgbLedColor(int r, int g, int b) {
  // Sử dụng analogWrite để điều chỉnh độ sáng (PWM)
  analogWrite(LED_R_PIN, r);
  analogWrite(LED_G_PIN, g);
  analogWrite(LED_B_PIN, b);
}

// Hàm isButtonPressed cho Joystick Switch
// Hàm này được định nghĩa ở trên, nhưng cần đảm bảo nó hoạt động cho cả JOY_SW
// Bổ sung: Hàm isButtonPressed đã được thiết kế chung và có thể sử dụng cho JOY_SW
// khi truyền JOY_SW làm tham số (như đã gọi trong handleRgbControl).
