#include "settings.h"

void Settings::begin() { _open = false; _bleOn = true; }
void Settings::open()  { _open = true; _cursor = 0; _pitchAcc = 0; _popup = POPUP_NONE; _tiltAway = false; _tiltTowards = false; _rollRight = false; _rollLeft = false; }
void Settings::close() { _open = false; _popup = POPUP_NONE; }

int Settings::sliderToBrightness() const {
    if (_hidden) return 255;
    if (_slider <= 0) return 20;
    if (_slider >= 10) return 200;
    return 20 + _slider * 18;  // 20~200, 每档18
}

int Settings::brightnessToSlider() const {
    if (_brightness <= 20) return 0;
    if (_brightness >= 200) return 10;
    return (_brightness - 20 + 9) / 18;  // 四舍五入
}

int Settings::sliderToVolume() const {
    if (_hidden) return 255;
    if (_slider <= 0) return 0;
    if (_slider >= 10) return 230;
    return _slider * 23;  // 0~230, 每档23
}

int Settings::volumeToSlider() const {
    if (_volume <= 0) return 0;
    if (_volume >= 230) return 10;
    return (_volume + 12) / 23;  // 四舍五入
}

void Settings::navigate(float pitch) {
    // 倾一次回正 = 移一步
    int n = itemCount();
    if (pitch < -20.0f) _tiltAway = true;
    if (pitch > 20.0f)  _tiltTowards = true;
    if (pitch > -8.0f && pitch < 8.0f) {  // 回正
        if (_tiltAway)    { _cursor--; _tiltAway = false; }
        if (_tiltTowards) { _cursor++; _tiltTowards = false; }
    }
    if (_cursor < 0) _cursor = 0;
    if (_cursor >= n) _cursor = n - 1;
}

void Settings::confirm() {
    if (_popup != POPUP_NONE) {
        if (_popup == POPUP_BRIGHTNESS) _brightness = sliderToBrightness();
        if (_popup == POPUP_VOLUME)     _volume     = sliderToVolume();
        _popup = POPUP_NONE;
        _hidden = false;
        return;
    }
    // 主菜单
    switch (_cursor) {
    case 0: _bleOn = !_bleOn; break;
    case 1: _popup = POPUP_BRIGHTNESS; _slider = brightnessToSlider(); _hidden = false; break;
    case 2: _popup = POPUP_VOLUME;     _slider = volumeToSlider(); _hidden = false; break;
    }
}

void Settings::key2LongPress() {
    if (_popup == POPUP_NONE) return;
    if (_slider >= 10) { _hidden = true; _key2HoldStart = 0; }
}

void Settings::sliderMove(float roll) {
    if (_popup == POPUP_NONE) return;
    // 倾一次回正 = 移一档
    if (roll > 20.0f)  _rollRight = true;
    if (roll < -20.0f) _rollLeft  = true;
    if (roll > -8.0f && roll < 8.0f) {  // 回正
        if (_rollRight)   { _slider++; _rollRight = false; _hidden = false; }
        if (_rollLeft)    { _slider--; _rollLeft  = false; _hidden = false; }
    }
    if (_slider < 0)  _slider = 0;
    if (_slider > 10) _slider = 10;
}

void Settings::closePopup() {
    _popup = POPUP_NONE;
    _hidden = false;
}
