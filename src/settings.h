#pragma once
#include <cstdint>

enum PopupType { POPUP_NONE, POPUP_BRIGHTNESS, POPUP_VOLUME };

class Settings {
public:
    void begin();
    bool isOpen() const { return _open; }
    void open();
    void close();

    void navigate(float pitch);   // IMU pitch → 光标
    void confirm();               // KEY2
    void key2LongPress();         // 长按 KEY2（隐藏档位）
    void sliderMove(float roll);  // IMU roll → 滑块

    int cursor() const { return _cursor; }
    int itemCount() const { return 3; }  // BLE MIDI, Brightness, Volume

    PopupType popup() const { return _popup; }
    int sliderVal() const { return _slider; }  // 0-10
    bool showHidden() const { return _hidden; }

    bool bleOn() const { return _bleOn; }
    void setBleOn(bool v) { _bleOn = v; }
    int brightness() const { return _brightness; }
    void setBrightness(int v) { _brightness = v; }
    int volume() const { return _volume; }
    void setVolume(int v) { _volume = v; }

    void closePopup();
    int sliderToBrightness() const;
    int sliderToVolume() const;
    int brightnessToSlider() const;
    int volumeToSlider() const;

private:
    bool _open = false;
    int _cursor = 0;
    bool _bleOn = true;
    float _pitchAcc = 0;
    bool _tiltAway = false;
    bool _tiltTowards = false;
    bool _rollRight = false;
    bool _rollLeft  = false;

    PopupType _popup = POPUP_NONE;
    int _slider = 5;           // 0-10
    bool _hidden = false;       // 255 隐藏值
    uint32_t _key2HoldStart = 0;

    int _brightness = 200;
    int _volume = 230;
};
