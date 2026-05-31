#pragma once

#include <cstdint>

enum ButtonEvent {
    BTN_NONE = 0,
    BTN_KEY1_SHORT,    // KEY1(右键) 短按 → 切换八度
    BTN_KEY2_SHORT,    // KEY2(左键) 短按 → (未用)
    BTN_KEY1_LONG,     // KEY1(右键) 长按 → 开关 BLE
    BTN_KEY2_LONG,     // KEY2(左键) 长按 → 开关喇叭
};

class ButtonHandler {
public:
    void begin();
    ButtonEvent update();  // 在主循环中调用，返回去抖动后的事件
    bool isKey2Pressed();  // KEY2 当前是否按住（用于 Stylophone 持续发声）

private:
    static const uint32_t LONG_PRESS_MS = 1000;
    static const uint32_t DEBOUNCE_MS = 50;

    uint32_t key1_press_start = 0;
    uint32_t key2_press_start = 0;
    bool key1_was_pressed = false;
    bool key2_was_pressed = false;
};
