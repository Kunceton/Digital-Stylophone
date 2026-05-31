// 极简 BLE 测试 — 仅测试 BLE 广播是否工作
// 使用方法：替换 src/main.cpp 后编译烧录

#include <M5Unified.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>

void setup() {
    // 先用最小配置初始化屏幕（确认板子能跑）
    auto cfg = M5.config();
    cfg.clear_display = true;
    M5.begin(cfg);

    M5.Lcd.setRotation(1);
    M5.Lcd.fillScreen(TFT_BLACK);
    M5.Lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    M5.Lcd.setFont(&fonts::Font2);
    M5.Lcd.setCursor(5, 5);
    M5.Lcd.println("BLE Test");

    // Step 1: 初始化 BLE
    M5.Lcd.setCursor(5, 30);
    M5.Lcd.println("Init BLE...");
    BLEDevice::init("Test-Shaker");
    M5.Lcd.setCursor(5, 45);
    M5.Lcd.println("BLE init OK");

    // Step 2: 创建 Server
    M5.Lcd.setCursor(5, 60);
    M5.Lcd.println("Create Server...");
    BLEServer* pServer = BLEDevice::createServer();
    M5.Lcd.setCursor(5, 75);
    M5.Lcd.println("Server OK");

    // Step 3: 创建 Service + Characteristic
    M5.Lcd.setCursor(5, 90);
    M5.Lcd.println("Create Service...");
    BLEService* pService = pServer->createService("03B80E5A-EDE8-4B33-A751-6CE34EC4C700");
    BLECharacteristic* pChar = pService->createCharacteristic(
        "7772E5DB-3868-4112-A1A9-F2669D106BF3",
        BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY
    );
    pService->start();
    M5.Lcd.setCursor(5, 105);
    M5.Lcd.println("Service OK");

    // Step 4: 开始广播
    M5.Lcd.setCursor(5, 120);
    M5.Lcd.println("Advertising...");
    BLEAdvertising* pAdv = BLEDevice::getAdvertising();
    pAdv->addServiceUUID("03B80E5A-EDE8-4B33-A751-6CE34EC4C700");
    BLEDevice::startAdvertising();
    M5.Lcd.setCursor(5, 135);
    M5.Lcd.println("Advertising STARTED");

    // 显示完成状态
    M5.Lcd.setCursor(5, 165);
    M5.Lcd.setTextColor(TFT_GREEN, TFT_BLACK);
    M5.Lcd.println("BLE is running!");
    M5.Lcd.setTextColor(TFT_YELLOW, TFT_BLACK);
    M5.Lcd.setCursor(5, 180);
    M5.Lcd.println("Check BLE scanner");
}

void loop() {
    M5.update();
    delay(500);
}
