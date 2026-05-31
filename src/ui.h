#pragma once

#include "theremin_voice.h"
#include "settings.h"
#include <cstdint>

class UI {
public:
    void begin();
    void showKey(int keyIndex, int row, const char* noteName, bool playing);
    void showOctave(OctaveLevel oct);
    void updateStatus(bool bleOn, bool bleConnected, int batteryPct);
    void showChannel(uint8_t ch);
    void update();

    // Settings 页面
    void drawSettings(Settings& s);
    void drawPopup(Settings& s);  // 仅重绘弹窗区域（避免全屏闪烁）
    void forceRefresh();  // 退出设置后强制全量重绘

private:
    void drawStatusBar(bool bleOn, bool bleConnected, int bat);
    void drawKeyboard(int activeKey, int row, bool playing);
    void drawNoteName(const char* name, bool playing);
    void drawBottomInfo(OctaveLevel oct, uint8_t channel);

    bool lastBleOn = false;
    bool lastBleConn = false;
    int lastBattery = -1;
    int lastKey = -1;
    int lastRow = 0;
    bool lastPlaying = false;
    OctaveLevel lastOct = (OctaveLevel)-1;
    uint8_t lastChannel = 255;
    char lastBuf[8] = "";
    const char* lastName = lastBuf;
};
