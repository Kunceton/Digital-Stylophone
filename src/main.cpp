// Stylophone S1 — 数字模拟 Stylophone
// M5Stack Stick S3 + BMI270 IMU + BLE MIDI + ES8311 Audio
// 倾斜选音符，按住 KEY2 发声，KEY1 切八度

#include <M5Unified.h>
#include "theremin_engine.h"
#include "theremin_voice.h"
#include "midi_manager.h"
#include "audio_feedback.h"
#include "ui.h"
#include "button_handler.h"
#include "settings.h"
#include "esp_sleep.h"
#include <Preferences.h>

static Preferences prefs;
static void saveSettings();

ThereminEngine engine;
ThereminVoice voice;
MidiManager midi;
AudioFeedback audio;
UI display;
ButtonHandler buttons;
Settings settings;

uint8_t midiChannel = 0;
bool bleEnabled = true;
bool audioEnabled = true;
unsigned long lastActivityMs = 0;

void switchOctave() {
    voice.nextOctave();
    display.showOctave(voice.octave());
    saveSettings();
    lastActivityMs = millis();
}

void saveSettings() {
    prefs.begin("stylophone", false);
    prefs.putBool("bleOn", bleEnabled);
    prefs.putUChar("midiCh", midiChannel);
    prefs.putUChar("octave", (uint8_t)voice.octave());
    prefs.putUChar("bright", settings.brightness());
    prefs.putUChar("volume", settings.volume());
    prefs.end();
}

void toggleBLE() {
    bleEnabled = !bleEnabled;
    midi.setEnabled(bleEnabled);
    saveSettings();
    lastActivityMs = millis();
}

void toggleAudio() {
    audioEnabled = !audioEnabled;
    audio.setEnabled(audioEnabled);
    lastActivityMs = millis();
}

void setup() {
    auto cfg = M5.config();
    cfg.clear_display = true;
    M5.begin(cfg);

    Serial.begin(115200);

    // 降功耗减发热
    M5.Power.setChargeCurrent(200);   // 充电电流 200mA
    setCpuFrequencyMhz(160);          // CPU 160MHz

    M5.Lcd.setRotation(1);
    M5.Lcd.fillScreen(TFT_BLACK);

    engine.begin();
    audio.begin();
    audio.setEnabled(audioEnabled);
    buttons.begin();
    midi.begin("Stylophone-S1");

    // 从 NVS 加载持久化设置
    prefs.begin("stylophone", false);
    bleEnabled = prefs.getBool("bleOn", true);
    midiChannel = prefs.getUChar("midiCh", 0);
    OctaveLevel savedOct = (OctaveLevel)prefs.getUChar("octave", OCTAVE_MID);
    int savedBright = prefs.getUChar("bright", 200);
    int savedVolume = prefs.getUChar("volume", 230);
    prefs.end();

    Serial.printf("[MAIN] bleEnabled=%d, applying to MIDI\n", bleEnabled);
    midi.setEnabled(bleEnabled);  // 应用保存的 BLE 状态
    while (voice.octave() != savedOct) voice.nextOctave();
    settings.setBrightness(savedBright);
    settings.setVolume(savedVolume);
    voice.setVolume(savedVolume);
    M5.Lcd.setBrightness(savedBright);

    display.begin();
    voice.begin();
    settings.begin();
    display.showOctave(voice.octave());
    display.showChannel(midiChannel);

    lastActivityMs = millis();
}

void loop() {
    M5.update();

    // 1. 按键处理
    ButtonEvent btn = buttons.update();

    static bool refreshMain = false;
    static bool wasInSettings = false;

    if (settings.isOpen()) {
        // ── Settings 模式 ──
        bool justEntered = !wasInSettings;
        wasInSettings = true;
        if (justEntered) refreshMain = true;

        static PopupType lastPopup = POPUP_NONE;
        if (settings.popup() != lastPopup) {
            Serial.printf("POPUP CHANGE: %d -> %d (slider=%d)\n", lastPopup, settings.popup(), settings.sliderVal());
            lastPopup = settings.popup();
        }
        // KEY1 短按：取消弹窗（直接用 btn 事件）
        if (btn == BTN_KEY1_SHORT && settings.popup() != POPUP_NONE) {
            settings.closePopup();
            display.drawSettings(settings);
        }
        switch (btn) {
        case BTN_KEY1_LONG:
            if (settings.popup() != POPUP_NONE) {
                settings.closePopup();
                display.drawSettings(settings);
            } else {
                settings.close();
            }
            break;
        case BTN_KEY2_SHORT:
            if (settings.popup() == POPUP_NONE)
                settings.confirm();          // 主菜单确认
            else {
                settings.confirm();          // 弹窗确认
                voice.setVolume(settings.volume());
                M5.Lcd.setBrightness(settings.brightness());
            }
            bleEnabled = settings.bleOn();
            midi.setEnabled(bleEnabled);
            saveSettings();
            display.drawSettings(settings);
            break;
        case BTN_KEY2_LONG:
            settings.key2LongPress();        // 隐藏档位
            display.drawSettings(settings);
            break;
        default: break;
        }
        // 弹窗实时预览
        if (settings.popup() != POPUP_NONE) {
            static int lastSlider = -1;
            static bool lastHidden = false;
            static unsigned long beepEnd = 0;
            bool stepChanged = (lastSlider != settings.sliderVal() || lastHidden != settings.showHidden());
            if (stepChanged) {
                int val;
                if (settings.popup() == POPUP_BRIGHTNESS) {
                    val = settings.sliderToBrightness();
                    M5.Lcd.setBrightness(val);
                } else {
                    val = settings.sliderToVolume();
                    if (val > 0 && !voice.isPlaying()) {
                        int freq = 200 + settings.sliderVal() * 180;  // 200~2000Hz
                        audio.setTone(freq, val);
                        beepEnd = millis() + 80;  // 80ms 短促 beep
                    }
                }
                display.drawPopup(settings);
                lastSlider = settings.sliderVal();
                lastHidden = settings.showHidden();
            }
            // 音量 beep 到时自动关
            if (beepEnd && millis() > beepEnd) {
                if (!voice.isPlaying()) audio.silence();
                beepEnd = 0;
            }
        } else {
            static int lastCursor = -1;
            static unsigned long navBeep = 0;
            if (justEntered || lastCursor != settings.cursor()) {
                bool cursorMoved = !justEntered && lastCursor != -1 && settings.cursor() != lastCursor;
                if (cursorMoved) {
                    audio.setTone(880, 60);  // 导航 do 音
                    navBeep = millis() + 50;
                }
                display.drawSettings(settings);
                lastCursor = settings.cursor();
            }
            // 导航音 50ms 后静音
            if (navBeep && millis() > navBeep) { audio.silence(); navBeep = 0; }
        }
    } else {
        // ── 乐器模式 ──
        wasInSettings = false;
        if (refreshMain) {
            display.forceRefresh();  // 强制下一帧全量重绘
            display.showOctave(voice.octave());
            display.showChannel(midiChannel);
            lastActivityMs = millis();
            refreshMain = false;
        }
        switch (btn) {
        case BTN_KEY1_SHORT: switchOctave(); break;
        case BTN_KEY1_LONG:
            settings.open();
            settings.setBleOn(bleEnabled);  // 同步当前 BLE 状态
            lastActivityMs = millis();
            break;
        default: break;
        }
    }

    // KEY2 按住状态
    bool playHeld = buttons.isKey2Pressed();

    // 调试：每秒打印一次状态
    static unsigned long lastDbgMs = 0;
    if (millis() - lastDbgMs > 1000) {
        lastDbgMs = millis();
        Serial.printf("playHeld=%d playing=%d freq=%.1f\n", playHeld, voice.isPlaying(), voice.currentFrequency());
    }

    // 2. IMU 读取 + 角度计算 (200Hz)
    static unsigned long lastImuUs = 0;
    static unsigned long lastUiMs = 0;
    unsigned long nowUs = micros();
    if (nowUs - lastImuUs >= 5000) {
        lastImuUs = nowUs;

        ThereminState state = engine.update();
        if (settings.isOpen()) {
            if (settings.popup() != POPUP_NONE)
                settings.sliderMove(state.roll_angle);
            else
                settings.navigate(state.pitch_angle);
        } else {
            // MIDI 连接瞬间，立即静音本地喇叭
            static bool wasMidiConnected = false;
            if (midi.isConnected() && !wasMidiConnected) audio.silence();
            wasMidiConnected = midi.isConnected();

            voice.onAngleChange(state, playHeld, midi, audio);
        }

        // UI 限流 20Hz (settings 模式下跳过)
        if (millis() - lastUiMs >= 50) {
            lastUiMs = millis();
            if (!settings.isOpen())
                display.showKey(voice.currentKeyIndex(), voice.currentRow(), voice.noteName(), voice.isPlaying());
        }

        if (playHeld || state.is_active) {
            lastActivityMs = millis();
        }
    }

    // 3. MIDI 自动 noteOff
    midi.update();

    // 4. UI 刷新
    display.update();

    static unsigned long lastStatusMs = 0;
    if (millis() - lastStatusMs > 1000 && !settings.isOpen()) {
        lastStatusMs = millis();
        bool bleOk = midi.isConnected();
        int bat = M5.Power.getBatteryLevel();
        if (bat > 0)
            display.updateStatus(bleEnabled, bleOk, bat);
    }

    // 5. 电源管理
    static enum { AWAKE, DIMMED, STANDBY } state = AWAKE;
    unsigned long idleMs = millis() - lastActivityMs;

    switch (state) {
    case AWAKE:
        if (idleMs > 900000) {  // 15 分钟 → 深度睡眠
            M5.Speaker.stop();
            M5.Lcd.fillScreen(TFT_BLACK);
            M5.Lcd.setBrightness(0);
            esp_sleep_enable_ext1_wakeup(1ULL << 0, ESP_EXT1_WAKEUP_ANY_HIGH);
            delay(100);
            esp_deep_sleep_start();
        } else if (idleMs > 300000) {  // 5 分钟 → 待机（黑屏静音，保持 BLE）
            M5.Speaker.stop();
            M5.Lcd.setBrightness(0);
            state = STANDBY;
        } else if (idleMs > 30000) {
            M5.Lcd.setBrightness(20);
            state = DIMMED;
        }
        break;
    case DIMMED:
        if (idleMs > 900000) {
            M5.Speaker.stop();
            M5.Lcd.fillScreen(TFT_BLACK);
            M5.Lcd.setBrightness(0);
            esp_sleep_enable_ext1_wakeup(1ULL << 0, ESP_EXT1_WAKEUP_ANY_HIGH);
            delay(100);
            esp_deep_sleep_start();
        } else if (idleMs > 300000) {
            M5.Speaker.stop();
            M5.Lcd.setBrightness(0);
            state = STANDBY;
        } else if (idleMs <= 30000) {
            M5.Lcd.setBrightness(200);
            state = AWAKE;
        }
        break;
    case STANDBY:
        if (idleMs > 900000) {
            esp_sleep_enable_ext1_wakeup(1ULL << 0, ESP_EXT1_WAKEUP_ANY_HIGH);
            delay(100);
            esp_deep_sleep_start();
        } else if (idleMs <= 300000) {  // 有活动 → 恢复
            M5.Lcd.setBrightness(200);
            state = AWAKE;
        }
        break;
    }
}
