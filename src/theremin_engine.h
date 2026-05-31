#pragma once

#include <cstdint>

struct ThereminState {
    float roll_angle = 0;      // X轴左右倾斜 (度), -90 ~ +90
    float pitch_angle = 0;     // Y轴前后倾斜 (度), -90 ~ +90
    float roll_delta = 0;      // 每帧 roll 变化量 (度)
    float pitch_delta = 0;     // 每帧 pitch 变化量 (度)
    bool is_active = false;    // 是否有角度变化
};

class ThereminEngine {
public:
    void begin();
    ThereminState update();  // 每 5ms 调用一次

    void setDeadZone(float degrees);
    void setFilterAlpha(float a);
    void setActiveTimeout(uint32_t ms);

private:
    float filtered_roll = 0;
    float filtered_pitch = 0;
    float prev_roll = 0;
    float prev_pitch = 0;
    uint32_t last_active_ms = 0;

    float dead_zone = 2.0f;      // 提高死区，过滤敲击振动
    float alpha = 0.10f;         // 加强低通滤波
    uint32_t active_timeout_ms = 300;

    float lowPass(float prev, float current, float a);
};
