#include "button_handler.h"
#include <M5Unified.h>

void ButtonHandler::begin() {
    // M5Unified 的 Btn 已初始化，配置长按时间
    M5.BtnB.setHoldThresh(800);   // KEY1 (右键) 800ms 长按
    M5.BtnA.setHoldThresh(800);   // KEY2 (左键) 800ms 长按
}

ButtonEvent ButtonHandler::update() {
    // 使用 M5Unified 自带的边缘检测，避免抖动和多跳
    if (M5.BtnB.wasHold())      return BTN_KEY1_LONG;
    if (M5.BtnA.wasHold())      return BTN_KEY2_LONG;
    if (M5.BtnB.wasClicked())   return BTN_KEY1_SHORT;
    if (M5.BtnA.wasClicked())   return BTN_KEY2_SHORT;
    return BTN_NONE;
}

bool ButtonHandler::isKey2Pressed() {
    return M5.BtnA.isPressed();
}
