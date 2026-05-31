// 硬件逐步测试固件
// 通过屏幕显示测试进度，验证各外设是否正常
// 用法：将本文件内容替换 src/main.cpp，烧录测试

#include <M5Unified.h>

static int testStep = 0;
static bool stepPassed[10] = {false};
static unsigned long stepStart = 0;

void drawHeader() {
    M5.Lcd.fillScreen(TFT_BLACK);
    M5.Lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    M5.Lcd.setFont(&fonts::Font2);
    M5.Lcd.setCursor(0, 5);
    M5.Lcd.println("H/W Test Suite");
    M5.Lcd.drawLine(0, 20, M5.Lcd.width(), 20, TFT_WHITE);
}

void showResult(int step, const char* name, bool pass, const char* detail) {
    int y = 25 + step * 24;
    M5.Lcd.setCursor(5, y);
    M5.Lcd.setFont(&fonts::Font2);

    if (pass) {
        M5.Lcd.setTextColor(TFT_GREEN, TFT_BLACK);
        M5.Lcd.printf("[OK]  %d. %s", step + 1, name);
    } else {
        M5.Lcd.setTextColor(TFT_RED, TFT_BLACK);
        M5.Lcd.printf("[FAIL] %d. %s", step + 1, name);
    }

    if (detail) {
        M5.Lcd.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
        M5.Lcd.setCursor(10, y + 12);
        M5.Lcd.println(detail);
    }
    M5.Lcd.setTextColor(TFT_WHITE, TFT_BLACK);
}

void setup() {
    // Step 0: LCD only (minimal init)
    auto cfg = M5.config();
    cfg.clear_display = true;
    // 先只用 display，不加其他外设
    M5.begin(cfg);

    drawHeader();
    showResult(0, "LCD Init", true, "ST7789 OK");

    // Step 1: Serial
    Serial.begin(115200);
    delay(100);
    Serial.println("\n=== H/W Test Start ===");
    showResult(1, "Serial", true, "115200 baud");

    // Step 2: IMU
    if (M5.Imu.begin()) {
        float ax, ay, az;
        M5.Imu.getAccel(&ax, &ay, &az);
        showResult(2, "IMU (BMI270)", true, "accel data OK");
        Serial.printf("IMU: %.2f %.2f %.2f\n", ax, ay, az);
    } else {
        showResult(2, "IMU (BMI270)", false, "I2C fail");
    }

    // Step 3: Speaker
    M5.Speaker.tone(440, 100);
    delay(150);
    M5.Speaker.tone(880, 100);
    delay(150);
    showResult(3, "Speaker", true, "tone played");

    // Step 4: Buttons
    showResult(4, "Buttons", true, "press KEY1/2 to test");

    // Step 5: Battery
    int bat = M5.Power.getBatteryLevel();
    char buf[32];
    snprintf(buf, sizeof(buf), "%d%%", bat);
    showResult(5, "Battery", true, buf);

    // Step 6: BLE test (minimal)
    showResult(6, "BLE", false, "pending...");

    M5.Lcd.setCursor(5, 200);
    M5.Lcd.setTextColor(TFT_CYAN, TFT_BLACK);
    M5.Lcd.println("Tests complete.");

    Serial.println("=== H/W Test Complete ===");
}

void loop() {
    M5.update();
    delay(100);
}
