#include "theremin_engine.h"
#include <M5Unified.h>
#include <cmath>

void ThereminEngine::begin() {
    M5.Imu.begin();
    filtered_roll = 0;
    filtered_pitch = 0;
    prev_roll = 0;
    prev_pitch = 0;
    last_active_ms = millis();
}

ThereminState ThereminEngine::update() {
    ThereminState state;

    M5.Imu.update();

    float ax, ay, az;
    M5.Imu.getAccel(&ax, &ay, &az);

    // atan2 计算原始角度（度）
    float raw_roll = atan2f(ax, az) * 180.0f / M_PI;
    float raw_pitch = atan2f(ay, az) * 180.0f / M_PI;

    // 低通滤波
    filtered_roll = lowPass(filtered_roll, raw_roll, alpha);
    filtered_pitch = lowPass(filtered_pitch, raw_pitch, alpha);

    // 计算变化率
    float roll_delta = fabsf(filtered_roll - prev_roll);
    float pitch_delta = fabsf(filtered_pitch - prev_pitch);

    // 取反：左倾→低音/左侧
    state.roll_angle = -filtered_roll;
    state.pitch_angle = filtered_pitch;
    state.roll_delta = roll_delta;
    state.pitch_delta = pitch_delta;

    // 变化率超过死区 → 活跃
    bool rate_active = (roll_delta > dead_zone) || (pitch_delta > dead_zone);
    if (rate_active) {
        last_active_ms = millis();
        state.is_active = true;
    } else {
        // 在超时窗口内仍视为活跃
        state.is_active = (millis() - last_active_ms < active_timeout_ms);
    }

    prev_roll = filtered_roll;
    prev_pitch = filtered_pitch;

    return state;
}

float ThereminEngine::lowPass(float prev, float current, float a) {
    return a * current + (1.0f - a) * prev;
}

void ThereminEngine::setDeadZone(float degrees) { dead_zone = degrees; }
void ThereminEngine::setFilterAlpha(float a) { alpha = a; }
void ThereminEngine::setActiveTimeout(uint32_t ms) { active_timeout_ms = ms; }
