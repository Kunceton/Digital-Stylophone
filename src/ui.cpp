#include "ui.h"
#include "theremin_voice.h"
#include <M5Unified.h>
#include <cstdio>
#include <cstring>

// ============ 布局常量 (240×135, rotation=1) ============
static const int SB_H       = 25;
static const int KB_TOP     = SB_H + 1;  // header 下方 1px
static const int TOP_H      = 24;
static const int BOT_H      = 60;
static const int KB_BOTTOM  = KB_TOP + BOT_H;   // 86
static const int BOTTOM_H   = 23;   // 下移 2px
static const int BOTTOM_Y   = 135 - BOTTOM_H;
static const int NOTE_Y     = (KB_BOTTOM + BOTTOM_Y) / 2 - 7;  // 居中
static const int NOTE_H     = BOTTOM_Y - NOTE_Y;

static const int KEY_W      = 20;
static const int START_X    = 0;
static const int CHEVRON    = 4;

// ============ 颜色 ============
static const uint16_t CLR_PLATE     = 0xCE79;  // 银色金属面板
static const uint16_t CLR_DIVIDER   = 0x4228;  // 柔化深灰分割线
static const uint16_t CLR_ACTIVE    = TFT_YELLOW;
static const uint16_t CLR_HIGHLIGHT = 0x5AEB;
static const uint16_t CLR_RAISE_HI  = 0xFFFF;  // 按键凸起亮边
static const uint16_t CLR_RAISE_LO  = 0x9CD3;  // 按键凸起暗边
static const uint16_t CLR_FRAME_HI  = 0xEF7D;  // 面板外框亮边
static const uint16_t CLR_FRAME_LO  = 0x9CD3;  // 面板外框暗边
static const uint16_t CLR_BT_ON     = 0x7D7C;  // 蓝牙蓝
static const uint16_t CLR_BT_OFF    = 0x632C;  // 灰

// ============ 蓝牙图标（圆底+符文）============
// 参考像素画 25×28，蓝色椭圆底 + 白色符文，缩放适配 25px header
static void drawBT(int x, int y, uint16_t bg, uint16_t fg) {
    // 蓝色圆底，直径 20 (半径10)，圆心(x+10, y+12)
    M5.Lcd.fillCircle(x + 10, y + 12, 10, bg);
    int cx = x + 5;  // 符文左基准 X
    int cy = y + 6;  // 符文顶基准 Y
    // 符文 12 行，像素级绘制
    M5.Lcd.drawPixel(cx + 5, cy + 0, fg);                        // row 0
    M5.Lcd.drawPixel(cx + 5, cy + 1, fg); M5.Lcd.drawPixel(cx + 6, cy + 1, fg); // row 1
    M5.Lcd.drawPixel(cx + 5, cy + 2, fg); M5.Lcd.drawPixel(cx + 7, cy + 2, fg); // row 2
    M5.Lcd.drawPixel(cx + 3, cy + 3, fg); M5.Lcd.drawPixel(cx + 5, cy + 3, fg); M5.Lcd.drawPixel(cx + 8, cy + 3, fg); // row 3
    M5.Lcd.drawPixel(cx + 4, cy + 4, fg); M5.Lcd.drawPixel(cx + 5, cy + 4, fg); M5.Lcd.drawPixel(cx + 7, cy + 4, fg); // row 4
    M5.Lcd.drawPixel(cx + 5, cy + 5, fg); M5.Lcd.drawPixel(cx + 6, cy + 5, fg); // row 5
    M5.Lcd.drawPixel(cx + 5, cy + 6, fg); M5.Lcd.drawPixel(cx + 6, cy + 6, fg); // row 6
    M5.Lcd.drawPixel(cx + 4, cy + 7, fg); M5.Lcd.drawPixel(cx + 5, cy + 7, fg); M5.Lcd.drawPixel(cx + 7, cy + 7, fg); // row 7
    M5.Lcd.drawPixel(cx + 3, cy + 8, fg); M5.Lcd.drawPixel(cx + 5, cy + 8, fg); M5.Lcd.drawPixel(cx + 8, cy + 8, fg); // row 8
    M5.Lcd.drawPixel(cx + 5, cy + 9, fg); M5.Lcd.drawPixel(cx + 7, cy + 9, fg); // row 9
    M5.Lcd.drawPixel(cx + 5, cy +10, fg); M5.Lcd.drawPixel(cx + 6, cy +10, fg); // row 10
    M5.Lcd.drawPixel(cx + 5, cy +11, fg);                        // row 11
}

void UI::begin() {
    M5.Lcd.fillScreen(TFT_BLACK);
    M5.Lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    drawStatusBar(false, false, 0);
    drawKeyboard(-1, 0, false);
    drawNoteName("", false);
    drawBottomInfo(OCTAVE_MID, 0);
}

void UI::showKey(int keyIndex, int row, const char* noteName, bool playing) {
    // 音符显示始终更新，不做跳过
    drawNoteName(noteName, playing);

    if (keyIndex != lastKey || row != lastRow || playing != lastPlaying) {
        lastKey = keyIndex;
        lastRow = row;
        lastPlaying = playing;
        drawKeyboard(keyIndex, row, playing);
    }
}

void UI::showOctave(OctaveLevel oct) {
    if (oct != lastOct) {
        lastOct = oct;
        drawBottomInfo(lastOct, lastChannel);
    }
}

void UI::updateStatus(bool bleOn, bool bleConnected, int batteryPct) {
    if (bleOn != lastBleOn || bleConnected != lastBleConn || batteryPct != lastBattery) {
        lastBleOn = bleOn;
        lastBleConn = bleConnected;
        lastBattery = batteryPct;
        drawStatusBar(bleOn, bleConnected, batteryPct);
    }
}

void UI::showChannel(uint8_t ch) {
    if (ch != lastChannel) {
        lastChannel = ch;
        drawBottomInfo(lastOct, lastChannel);
    }
}

void UI::update() {}

void UI::forceRefresh() {
    // 重置所有跟踪值，强制下次 show* 调用全部重绘
    lastBleOn = !lastBleOn;
    lastBleConn = !lastBleConn;
    lastBattery = -1;
    lastKey = -1;
    lastOct = (OctaveLevel)-1;
    lastChannel = 255;
}

// ============ 状态栏 ============

void UI::drawStatusBar(bool bleOn, bool bleConnected, int batteryPct) {
    M5.Lcd.fillRect(0, 0, 240, SB_H, TFT_NAVY);
    M5.Lcd.setFont(&fonts::Font2);
    M5.Lcd.setTextSize(1);

    // 蓝牙图标：开启=蓝底白符，关闭=灰底灰符
    if (bleOn)
        drawBT(5, 1, CLR_BT_ON, TFT_WHITE);
    else
        drawBT(5, 1, CLR_BT_OFF, 0x9CD3);

    // Stylophone 彩虹渐变色 logo
    M5.Lcd.setFont(&fonts::FreeSerifBoldItalic12pt7b);
    M5.Lcd.setTextSize(1);
    const char* title = "Stylophone";
    int tlen = strlen(title);
    int tw = M5.Lcd.textWidth(title);
    int cx = (240 - tw) / 2;
    static const uint16_t rainbow[] = {
        TFT_RED, 0xFD20, TFT_YELLOW, TFT_GREEN,
        TFT_CYAN, TFT_BLUE, 0x780F, 0xF81F
    };
    M5.Lcd.setCursor(cx, 2);
    for (int i = 0; i < tlen; i++) {
        M5.Lcd.setTextColor(rainbow[i % 8], TFT_NAVY);
        M5.Lcd.print(title[i]);
    }
    M5.Lcd.setFont(&fonts::Font2);  // 恢复字体

    int bat = batteryPct < 0 ? 0 : (batteryPct > 100 ? 100 : batteryPct);
    int bx = 226, by = 9;
    M5.Lcd.setTextColor(TFT_WHITE, TFT_NAVY);
    // %号固定在 bx-6，数字向左生长
    char batbuf[5];
    int len = snprintf(batbuf, sizeof(batbuf), "%d%%", bat);
    M5.Lcd.setCursor(bx - 8 - len * 6, 5);
    M5.Lcd.print(batbuf);
    M5.Lcd.drawRect(bx, by, 12, 8, TFT_WHITE);
    M5.Lcd.fillRect(bx + 2, by + 2, (bat * 8) / 100, 4, bat < 20 ? TFT_RED : TFT_GREEN);

    // 状态栏底部阴影
    M5.Lcd.drawFastHLine(0, SB_H - 1, 240, 0x39E7);
}

// ============ 键盘 ============

void UI::drawKeyboard(int activeKey, int row, bool playing) {
    const int PLATE_W = 240;
    const int PLATE_X = 0;

    // ─── 1. 金属面板背景 ───
    M5.Lcd.fillRect(PLATE_X, KB_TOP, PLATE_W, BOT_H, CLR_PLATE);

    // ─── 2. 全音键高亮（底层）───
    if (row == 0 && activeKey >= 0) {
        int x = START_X + activeKey * KEY_W;
        uint16_t hl = playing ? CLR_ACTIVE : CLR_HIGHLIGHT;
        M5.Lcd.fillRect(x, KB_TOP, KEY_W, BOT_H, hl);
    }

    // ─── 3. 全音键竖线（贯穿全高，只画一次）───
    for (int i = 0; i <= 12; i++) {
        int x = START_X + i * KEY_W;
        M5.Lcd.drawFastVLine(x, KB_TOP, BOT_H, CLR_DIVIDER);
    }

    // ─── 3b. 全音键凸起光影（左高光、右阴影）───
    for (int i = 0; i < 12; i++) {
        int x = START_X + i * KEY_W;
        M5.Lcd.drawFastVLine(x + 1, KB_TOP + 1, BOT_H - 2, CLR_RAISE_HI);
        M5.Lcd.drawFastVLine(x + KEY_W - 2, KB_TOP + 2, BOT_H - 4, CLR_RAISE_LO);
        M5.Lcd.drawFastHLine(x + 1, KB_TOP + 1, KEY_W - 2, CLR_RAISE_HI);
    }

    // ─── 4. 半音键填充（覆盖竖线）───
    for (int i = 0; i < TOP_KEYS; i++) {
        int leftIdx = TOP_LEFT[i];
        int cx = START_X + leftIdx * KEY_W + KEY_W;
        int bx = cx - KEY_W / 2;
        int mid = bx + KEY_W / 2;
        int bh = TOP_H;

        bool isActive = (row == 1 && i == activeKey);
        uint16_t fill = CLR_PLATE;
        if (isActive) {
            fill = playing ? CLR_ACTIVE : CLR_HIGHLIGHT;
        }

        M5.Lcd.fillRect(bx, KB_TOP, KEY_W, bh - CHEVRON, fill);
        M5.Lcd.fillTriangle(bx, KB_TOP + bh - CHEVRON,
                            bx + KEY_W - 1, KB_TOP + bh - CHEVRON,
                            mid, KB_TOP + bh + CHEVRON,
                            fill);

        // 半音键凸起光影
        M5.Lcd.drawFastVLine(bx + 1, KB_TOP + 1, bh - CHEVRON - 1, CLR_RAISE_HI);
        M5.Lcd.drawFastVLine(bx + KEY_W - 2, KB_TOP + 2, bh - CHEVRON - 2, CLR_RAISE_LO);
        M5.Lcd.drawFastHLine(bx + 1, KB_TOP + 1, KEY_W - 2, CLR_RAISE_HI);
        M5.Lcd.drawLine(bx + 1, KB_TOP + bh - CHEVRON, mid, KB_TOP + bh + CHEVRON, CLR_RAISE_HI);
        M5.Lcd.drawLine(bx + KEY_W - 2, KB_TOP + bh - CHEVRON, mid, KB_TOP + bh + CHEVRON, CLR_RAISE_LO);
    }

    // ─── 5. 半音键边框（相邻键之间只画一条分割线）───
    for (int i = 0; i < TOP_KEYS; i++) {
        int leftIdx = TOP_LEFT[i];
        int cx = START_X + leftIdx * KEY_W + KEY_W;
        int bx = cx - KEY_W / 2;
        int mid = bx + KEY_W / 2;
        int top = KB_TOP;
        int bh = TOP_H;

        bool hasRight = (i < TOP_KEYS - 1 && TOP_LEFT[i] + 1 == TOP_LEFT[i + 1]);
        bool hasLeft  = (i > 0 && TOP_LEFT[i - 1] + 1 == TOP_LEFT[i]);

        // 左竖线（不与左邻键共用时绘制）
        if (!hasLeft) {
            M5.Lcd.drawFastVLine(bx, top, bh - CHEVRON, CLR_DIVIDER);
        }

        // 右竖线
        if (!hasRight) {
            M5.Lcd.drawFastVLine(bx + KEY_W - 1, top, bh - CHEVRON, CLR_DIVIDER);
        } else {
            // 与右邻键共用的分割线
            int sharedX = bx + KEY_W - 1;
            M5.Lcd.drawFastVLine(sharedX, top, bh - CHEVRON, CLR_DIVIDER);
        }

        // 顶边横线
        M5.Lcd.drawFastHLine(bx, top, KEY_W, CLR_DIVIDER);

        // ∧ 形底边（延伸 1px 与全音键竖线衔接）
        M5.Lcd.drawLine(bx, top + bh - CHEVRON, mid, top + bh + CHEVRON, CLR_DIVIDER);
        M5.Lcd.drawLine(bx + KEY_W - 1, top + bh - CHEVRON, mid, top + bh + CHEVRON, CLR_DIVIDER);
    }

    // ─── 6. 面板外框（立体光影：左上高光，右下阴影）───
    M5.Lcd.drawFastHLine(PLATE_X, KB_TOP, PLATE_W, CLR_FRAME_HI);
    M5.Lcd.drawFastHLine(PLATE_X, KB_TOP + BOT_H - 1, PLATE_W, CLR_FRAME_LO);
    M5.Lcd.drawFastVLine(PLATE_X, KB_TOP, BOT_H, CLR_FRAME_HI);
    M5.Lcd.drawFastVLine(PLATE_X + PLATE_W - 1, KB_TOP, BOT_H, CLR_FRAME_LO);

    // ─── 7. 标签 ───
    for (int i = 0; i < 12; i++) {
        int x = START_X + i * KEY_W;
        M5.Lcd.setFont(&fonts::Font2);
        M5.Lcd.setTextSize(1);
        const char* label = BOTTOM_LABELS[i];
        int lw = strlen(label) * 6;
        uint16_t labelBg = (row == 0 && i == activeKey)
            ? (playing ? CLR_ACTIVE : CLR_HIGHLIGHT) : CLR_PLATE;
        M5.Lcd.setTextColor(TFT_BLACK, labelBg);
        M5.Lcd.setCursor(x + (KEY_W - lw) / 2, KB_TOP + BOT_H - 20);
        M5.Lcd.print(label);
    }
}

// ============ 音符名称 ============

void UI::drawNoteName(const char* name, bool) {
    // 清除键盘下缘到分割线之间的全部区域
    M5.Lcd.fillRect(0, KB_BOTTOM, 240, BOTTOM_Y - KB_BOTTOM, TFT_BLACK);
    if (name[0] == '\0') return;

    M5.Lcd.setFont(&fonts::Font2);
    M5.Lcd.setTextSize(1);
    M5.Lcd.setTextColor(TFT_WHITE, TFT_BLACK);

    int nw = strlen(name) * 6;
    int cx = (240 - nw) / 2;
    if (cx < 2) cx = 2;
    // 在 KB_BOTTOM(86) 和 BOTTOM_Y(112) 之间垂直居中，Font2=8px高
    int midY = (KB_BOTTOM + BOTTOM_Y) / 2;  // 99
    M5.Lcd.setCursor(cx, midY - 6);
    M5.Lcd.print(name);
}

// ============ 底部信息 ============

void UI::drawBottomInfo(OctaveLevel oct, uint8_t channel) {
    M5.Lcd.fillRect(0, BOTTOM_Y, 240, BOTTOM_H, TFT_BLACK);
    M5.Lcd.drawFastHLine(0, BOTTOM_Y, 240, TFT_WHITE);
    M5.Lcd.setTextColor(TFT_DARKGREY, TFT_BLACK);
    M5.Lcd.setFont(&fonts::Font2);
    M5.Lcd.setTextSize(1);

    const char* octStr = (oct == OCTAVE_LOW) ? "Low" : (oct == OCTAVE_MID) ? "Mid" : "High";

    // Octave 贴左下角，2px 边距
    M5.Lcd.setCursor(2, BOTTOM_Y + 7);
    M5.Lcd.printf("Octave: %s", octStr);

    // CH 右对齐，距右边缘 2px
    M5.Lcd.setCursor(195, BOTTOM_Y + 7);
    M5.Lcd.printf("CH: %d", channel + 1);
}

// ============ 设置页面 ============

static void drawCapsuleSwitch(int x, int y, bool on) {
    // 胶囊背景
    uint16_t bg = on ? 0x07E0 : 0x632C;
    M5.Lcd.fillRoundRect(x, y, 36, 18, 9, bg);
    // 圆形滑块
    int kx = on ? x + 20 : x + 2;
    M5.Lcd.fillCircle(kx + 7, y + 9, 7, TFT_WHITE);
}

static void drawPopupBar(int x, int y, int w, int slider, bool hidden, int pct) {
    int barY = y + 10;
    int barH = 8;
    M5.Lcd.fillRoundRect(x, barY, w, barH, 4, 0x39E7);
    int fw = (slider * w) / 10;
    M5.Lcd.fillRoundRect(x, barY, fw, barH, 4, 0x07E0);
    int kx = x + fw;
    M5.Lcd.fillCircle(kx, barY + barH / 2, 6, TFT_WHITE);
    M5.Lcd.drawCircle(kx, barY + barH / 2, 6, TFT_DARKGREY);
    M5.Lcd.setFont(&fonts::Font2);
    M5.Lcd.setTextColor(hidden ? TFT_RED : TFT_WHITE, TFT_BLACK);
    // 百分比文字与 bar 垂直居中，间距 8px
    int textX = x + w + 8;
    int textY = barY + (barH - M5.Lcd.fontHeight()) / 2;
    M5.Lcd.setCursor(textX, textY);
    M5.Lcd.printf("%d%%", hidden ? 100 : pct);
}

void UI::drawSettings(Settings& s) {
    M5.Lcd.fillScreen(TFT_BLACK);
    M5.Lcd.setFont(&fonts::Font2);
    M5.Lcd.setTextSize(1);

    // 顶部标题栏
    M5.Lcd.fillRect(0, 0, 240, SB_H, TFT_NAVY);
    M5.Lcd.setTextColor(TFT_WHITE, TFT_NAVY);
    const char* hdr = "SETTINGS";
    int tw = strlen(hdr) * 6;
    M5.Lcd.setCursor((240 - tw) / 2, 7);
    M5.Lcd.print(hdr);

    // 电池
    int bat = M5.Power.getBatteryLevel();
    if (bat < 0) bat = 0; if (bat > 100) bat = 100;
    int bx = 226, by = 9;
    char batbuf[5];
    int len = snprintf(batbuf, sizeof(batbuf), "%d%%", bat);
    M5.Lcd.setCursor(bx - 8 - len * 6, 5);
    M5.Lcd.print(batbuf);
    M5.Lcd.drawRect(bx, by, 12, 8, TFT_WHITE);
    M5.Lcd.fillRect(bx + 2, by + 2, (bat * 8) / 100, 4, bat < 20 ? TFT_RED : TFT_GREEN);

    // 菜单列表（统一加粗字体）
    static const char* items[] = {"BLE MIDI", "Brightness", "Volume"};
    for (int i = 0; i < 3; i++) {
        int y = 34 + i * 28;
        if (s.cursor() == i) {
            M5.Lcd.fillRect(0, y, 240, 26, 0x39E7);
            M5.Lcd.setTextColor(TFT_WHITE, 0x39E7);
        } else {
            M5.Lcd.setTextColor(TFT_WHITE, TFT_BLACK);
        }
        M5.Lcd.setFont(&fonts::FreeSansBold9pt7b);
        M5.Lcd.setCursor(12, y + 6);
        M5.Lcd.print(items[i]);
        M5.Lcd.setFont(&fonts::Font2);
        if (i == 0) drawCapsuleSwitch(185, y + 4, s.bleOn());
        M5.Lcd.drawFastHLine(0, y + 26, 240, 0x39E7);
    }

    // 弹窗
    if (s.popup() != POPUP_NONE) {
        int py = 60;
        M5.Lcd.fillRect(0, py - 2, 240, 52, TFT_BLACK);
        M5.Lcd.drawRect(4, py - 2, 232, 52, 0x632C);
        const char* label = (s.popup() == POPUP_BRIGHTNESS) ? "Brightness" : "Volume";
        M5.Lcd.setTextColor(TFT_WHITE, TFT_BLACK);
        M5.Lcd.setCursor(14, py + 2);
        M5.Lcd.print(label);
        int pct = s.sliderVal() * 10;
        if (s.showHidden()) pct = 100;
        drawPopupBar(14, py + 10, 160, s.sliderVal(), s.showHidden(), pct);
    }
}

void UI::drawPopup(Settings& s) {
    if (s.popup() == POPUP_NONE) return;
    int py = 60;
    M5.Lcd.fillRect(0, py - 2, 240, 52, TFT_BLACK);
    M5.Lcd.drawRect(4, py - 2, 232, 52, 0x632C);
    const char* label = (s.popup() == POPUP_BRIGHTNESS) ? "Brightness" : "Volume";
    M5.Lcd.setTextColor(TFT_WHITE, TFT_BLACK);
    M5.Lcd.setCursor(14, py + 2);
    M5.Lcd.print(label);
    int pct = s.sliderVal() * 10;
    if (s.showHidden()) pct = 100;
    drawPopupBar(14, py + 10, 160, s.sliderVal(), s.showHidden(), pct);
}
