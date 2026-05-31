# 设计文档：Stylophone S1 数字触控乐器

## 概述

在 M5Stack Stick S3 (ESP32-S3) 上实现 Stylophone S1。核心思路：IMU Roll 角度（X轴倾斜）选音符，Pitch 角度（Y轴倾斜）切换全音/半音行，按住 KEY2 发声，松开静音。滑音通过低通滤波平滑频率过渡。BLE MIDI 输出到 DAW + 内置喇叭本地反馈（BLE MIDI 连接时本地静音）。

### 设计目标

1. **Stylophone 触感**：倾斜选音，按住发声，滑音过渡
2. **真实键盘布局**：底部 12 全音 + 顶部 8 半音，参考 Stylophone S1 金属面板
3. **低延迟音频**：M5.Speaker.tone() 持续音调，频率变化即时响应
4. **视觉还原**：银色金属面板 + 黑色蚀刻线 + ∧ 形半音键底角
5. **BLE MIDI 兼容**：使用 NimBLE 栈，兼容 iOS GarageBand 等主流 DAW

### 关键技术决策

| 决策 | 选择 | 理由 |
|------|------|------|
| 角度计算 | atan2(ax, az) / atan2(ay, az) | 标准欧拉角提取 |
| 低通滤波 alpha | 0.10 | 平滑噪声，同时保持响应性 |
| 死区 | 2.0° | 过滤敲击振动 |
| 音符映射 | Roll -60°~+60° 非线性(指数1.5) → 12 键 | 中心键区放宽，边缘收窄，跟手 |
| 行切换 | Pitch < -10° → 半音行 | 外倾切半音，符合人体工学 |
| 静止吸附 | delta < 0.8° → 精确音高 | 消除微小抖动 |
| 滑音算法 | 一阶低通滤波 (alpha=0.35) | 平滑频率过渡，约 50ms 响应 |
| 音频发声 | M5.Speaker.tone() | 无限循环播放，同 channel 频率替换 |
| 波表 | 64 样本锯齿波 + 二次谐波 | Stylophone 经典音色 |
| BLE 栈 | NimBLE-Arduino | 比 Bluedroid 更省内存，iOS 兼容性更好 |
| 屏幕布局 | 240×135 横屏 (rotation=1) | 充分利用宽度 |
| BLE 连接时本地音频 | 静音 | 行业惯例：声音由接收端设备输出 |

## 架构

### 整体架构图

```
+----------------------------------------------------+
|                      main.cpp                        |
|           setup() 初始化 / loop() 主循环              |
+----------------------------------------------------+
|  应用层                                              |
|  +-------------+ +-----------+ +------------+ +-----+-----+
|  | ThereminVoice| | Midi      | | Audio      | | Settings  |
|  | Stylophone   | | Manager   | | Feedback   | | 设置菜单  |
|  | 音符映射+滑音 | | NimBLE    | | 锯齿波音调 | | IMU导航   |
|  +------+------+ +-----+-----+ +------+-----+ +-----+-----+
|         |              |               |              |
|  +------+--------------+---------------+--------------+------+
|  |                    ThereminEngine                         |
|  |        角度计算 + 低通滤波(α=0.10) + 死区(2°) + 变化率检测 |
|  +---------------------------+------------------------------+
|                              |
+------------------------------+------------------------------+
|  硬件抽象层 (M5Unified)       |
|  +------+ +------+ +-------+ +------+ +------+ +---------+ |
|  |M5.Imu| |M5.Lcd| |M5.Spe-| |M5.Btn| |M5.Pw-| |NimBLE   | |
|  |BMI270| |ST7789| |aker   | |A/B   | |er    | |BLE MIDI | |
|  +------+ +------+ +-------+ +------+ +------+ +---------+ |
+------------------------------------------------------------+
```

### 数据流

```
BMI270 → M5.Imu.getAccel() → ThereminEngine.update()
                                       |
                                  ThereminState
                                       |
                   +-------------------+-------------------+
                   v                   v                   v
           ThereminVoice           UI                Settings
           .onAngleChange()    .showKey()           .navigate()
                   |            .showOctave()       .sliderMove()
         +---------+---------+
         v                   v
   MidiManager          AudioFeedback
   .noteOn/Off()        .setTone()  ← BLE MIDI 未连接时
         |              .silence()  ← BLE MIDI 已连接时
         v
   NimBLE → BLE → DAW/手机
```

## 组件与接口

### 1. ThereminEngine（角度追踪引擎）

**文件：** `src/theremin_engine.h`, `src/theremin_engine.cpp`

```cpp
struct ThereminState {
    float roll_angle;      // X轴左右倾斜角度, -90 ~ +90
    float pitch_angle;     // Y轴前后倾斜角度, -90 ~ +90
    float roll_delta;      // 每帧 roll 变化量
    float pitch_delta;     // 每帧 pitch 变化量
    bool is_active;        // 是否有角度变化（300ms 超时）
};

class ThereminEngine {
public:
    void begin();
    ThereminState update();  // 每 5ms 调用一次 (200Hz)
private:
    float filtered_roll = 0, filtered_pitch = 0;
    float prev_roll = 0, prev_pitch = 0;
    float alpha = 0.10f;         // 低通滤波系数
    float dead_zone = 2.0f;      // 死区（度）
    uint32_t active_timeout_ms = 300;  // 活跃超时
    // atan2 角度计算 + 低通滤波 + 变化率检测
};
```

### 2. ThereminVoice（Stylophone 音色控制）

**文件：** `src/theremin_voice.h`, `src/theremin_voice.cpp`

**键盘布局：**

```
全音键（底部行 12 键）：A  B  C  D  E  F  G  A  B  C  D  E
半音键（顶部行 8 键）：  A#   C# D#   F# G# A#   C# D#
位置索引：          0   2  3   5  6  7   9  10
```

```cpp
enum OctaveLevel { OCTAVE_LOW = 0, OCTAVE_MID = 1, OCTAVE_HIGH = 2 };

class ThereminVoice {
public:
    void begin();
    void onAngleChange(const ThereminState& state, bool playHeld,
                       MidiManager& midi, AudioFeedback& audio);
    void nextOctave();
    void setVolume(uint8_t vol);  // 设置本地音频音量
    OctaveLevel octave() const;
    const char* noteName() const;       // 实例级 buffer
    uint8_t currentNote() const;
    float currentFrequency() const;
    bool isPlaying() const;
    int currentKeyIndex() const;
    int currentRow() const;

private:
    OctaveLevel oct = OCTAVE_MID;
    uint8_t current_note = 60;
    int current_key = -1;
    int current_row = 0;
    bool note_playing = false;
    float smoothed_freq = 0.0f;
    uint8_t settingsVolume = 230;       // 从 Settings 同步的音量
    static constexpr float PORTAMENTO_ALPHA = 0.35f;

    mutable char name_buf[8] = "";  // 实例级，避免 static 竞态

    int angleToBottomKey(float roll_angle);
    float angleToContinuousFreq(float roll_angle);
    int findNearestTopKey(int bottomKey);
    uint8_t rowKeyToNote(int key, int row, OctaveLevel oct);
    static float noteToFrequency(uint8_t note);
};
```

**映射策略：**

```
Roll → 全音键:
  roll -60°~+60° → 非线性映射(指数1.5) → 归一化 0.0~1.0 → key = floor(t * 12)
  静止 (delta<0.8°) → 精确音高吸附
  转动 → 连续频率 + 低通滤波滑音

Pitch → 行选择:
  pitch < -10° → row=1 (半音行，外倾)
  否则 → row=0 (全音行)

BLE MIDI 连接时:
  audio.setTone() 不调用（本地静音）
  midi.noteOn/Off() 正常发送

Octave:
  baseNote = (2 + octave + 1) * 12
  例: OCTAVE_MID(1) → baseNote = 48 (C3)
  全音键: note = baseNote + BOTTOM_SEMI[key]
  半音键: note = baseNote + BOTTOM_SEMI[TOP_LEFT[key]] + TOP_OFFSET[key]
```

### 3. AudioFeedback（锯齿波音调）

**文件：** `src/audio_feedback.h`, `src/audio_feedback.cpp`

```cpp
class AudioFeedback {
public:
    void begin();
    void setEnabled(bool en);
    void setVolume(uint8_t vol);
    void setTone(float frequency, uint8_t volume);
    void silence();

private:
    bool enabled = true;
    uint8_t volume = 180;
    float current_freq = 0;
    bool playing = false;
    static const int WAVE_LEN = 64;
    uint8_t sawtooth_wav[WAVE_LEN];
    void generateSawtoothWav();  // 64 样本锯齿波
};
```

**发声机制：**

```
setTone(freq, vol):
  if 频率变化 > 1.0Hz → M5.Speaker.tone(freq, UINT32_MAX, ch=0, stop=true, sawtooth_wav, 64)
  else → 不操作（避免重复调用打断扬声器）

silence():
  M5.Speaker.stop()
```

### 4. UI（Stylophone S1 风格屏幕）

**文件：** `src/ui.h`, `src/ui.cpp`

**布局（240×135，rotation=1 横屏）：**

```
  0 ┌──────────────────────────┐
    │ BLE: ON   Stylophone  85%│  Status Bar h=25
 25 └──────────────────────────┘
 26 ┌──────────────────────────┐
    │╔════════════════════════╗│  Metal Plate (silver 0xCE79)
    │║ 半音键 TOP_H=24        ║│  y=26..49 (∧ chevron +4)
    │║ ∧  ∧   ∧ ∧  ∧ ∧ ∧    ║│  KEY_W=20, START_X=0
    │║ 全音键 BOT_H=60       ║│  y=26..85 (full height)
    │║ A  B C D E F G A B    ║│  Labels y=66
    │╚════════════════════════╝│
 86 └──────────────────────────┘
    │                          │
    │         C4               │  Note Name (Font2, 居中)
    │                          │
112 ────────────────────────────  White divider line
112 │Octave: Mid      CH: 1    │  Bottom Info h=23
135 └──────────────────────────┘
```

**Settings 页面布局：**

```
  0 ┌──────────────────────────┐
    │      SETTINGS        85%│  Settings Header h=25
 25 └──────────────────────────┘
    │ > BLE MIDI          [ON] │  胶囊开关
    │   Brightness        ---  │  弹窗滑条
    │   Volume            ---  │  弹窗滑条
    └──────────────────────────┘
```

**绘制顺序（乐器模式）：**
1. 金属面板背景
2. 全音键高亮（底层）
3. 全音键竖线（贯穿全高，只画一次）+ 凸起光影（左高光、右阴影）
4. 半音键填充（覆盖竖线上段）+ 凸起光影
5. 半音键边框（相邻键共享分割线 + ∧ 底边）
6. 面板四边边框（立体光影）
7. 按键标签（Font2，黑色）

**noteName 显示：**
- 每帧强制重绘（不根据 strcmp 跳过）
- 白色 Font2 字体，在 KB_BOTTOM(86) 和 BOTTOM_Y(112) 之间垂直居中
- fillRect 清除整个间隙区域

### 5. MidiManager（BLE MIDI）

**文件：** `src/midi_manager.h`, `src/midi_manager.cpp`

**BLE 栈：NimBLE-Arduino**（替代 Bluedroid，更省内存，iOS 兼容性更好）

```cpp
class MidiManager {
public:
    void begin(const char* deviceName);
    void onConnected();
    void onDisconnected();
    bool isConnected() const;
    bool isEnabled() const;
    void setEnabled(bool en);     // 控制 MIDI 消息发送开关
    void setChannel(uint8_t ch);
    void noteOn(uint8_t note, uint8_t velocity);
    void noteOff(uint8_t note);
    void controlChange(uint8_t cc, uint8_t value);
    void pitchBend(int16_t value);
    void programChange(uint8_t prog);
    void update();  // 自动 noteOff (40ms 超时)
};
```

**BLE MIDI 服务：**
- Service UUID: `03B80E5A-EDE8-4B33-A751-6CE34EC4C700`
- Characteristic UUID: `7772E5DB-3868-4112-A1A9-F2669D106BF3`
- Properties: Read, Write, WriteNoResponse, Notify, Indicate
- BLE MIDI 包格式：`[0x80, 0x80, ...midi_data...]`

### 6. Settings（设置菜单）

**文件：** `src/settings.h`, `src/settings.cpp`

```cpp
enum PopupType { POPUP_NONE, POPUP_BRIGHTNESS, POPUP_VOLUME };

class Settings {
public:
    void begin();
    bool isOpen() const;
    void open();
    void close();
    void navigate(float pitch);   // IMU pitch → 光标
    void confirm();               // KEY2
    void key2LongPress();         // 隐藏档位
    void sliderMove(float roll);  // IMU roll → 滑块
    int cursor() const;
    int itemCount() const;        // 3: BLE MIDI, Brightness, Volume
    PopupType popup() const;
    int sliderVal() const;        // 0-10
    bool showHidden() const;      // 255 隐藏档
    bool bleOn() const;
    int brightness() const;
    int volume() const;
    void closePopup();
    int sliderToBrightness() const;   // slider 0-10 → 20-200
    int sliderToVolume() const;       // slider 0-10 → 0-230
    int brightnessToSlider() const;   // 反向映射
    int volumeToSlider() const;       // 反向映射
};
```

**导航机制：**
- 倾斜 > 20° 设置标志，回正到 ±8° 时触发移动（防连续移动）
- 弹窗滑块使用相同机制

### 7. ButtonHandler（按键处理）

**文件：** `src/button_handler.h`, `src/button_handler.cpp`

按键映射：
- **KEY1 = BtnB（右键）**：短按 → 切换八度，长按(800ms) → 进入/退出 Settings
- **KEY2 = BtnA（左键）**：按住 → 发声，短按(在 Settings 中) → 确认，长按(在弹窗中) → 隐藏档位

```cpp
enum ButtonEvent {
    BTN_NONE,
    BTN_KEY1_SHORT,    // 右键短按 → 切八度
    BTN_KEY2_SHORT,    // 左键短按 → Settings 确认
    BTN_KEY1_LONG,     // 右键长按 → 进入/退出 Settings
    BTN_KEY2_LONG,     // 左键长按 → 隐藏档位(弹窗中)
};
```

## 主循环调度

```cpp
void loop() {
    M5.update();

    // 1. 按键处理
    ButtonEvent btn = buttons.update();
    if (settings.isOpen()) {
        // Settings 模式：KEY1 短按取消弹窗，KEY2 确认，KEY1 长按退出
        // IMU pitch → 光标导航，IMU roll → 弹窗滑块
    } else {
        // 乐器模式：KEY1 短按切八度，KEY1 长按进 Settings
    }

    bool playHeld = buttons.isKey2Pressed();

    // 2. IMU 读取 + 角度计算 (200Hz)
    if (micros() - lastImuUs >= 5000) {
        ThereminState state = engine.update();
        if (settings.isOpen()) {
            settings.navigate(state.pitch_angle);
            settings.sliderMove(state.roll_angle);
        } else {
            // MIDI 连接瞬间静音本地喇叭
            static bool wasMidiConnected = false;
            if (midi.isConnected() && !wasMidiConnected) audio.silence();
            wasMidiConnected = midi.isConnected();
            voice.onAngleChange(state, playHeld, midi, audio);
        }

        // UI 限流 20Hz
        if (millis() - lastUiMs >= 50) {
            display.showKey(...);
        }
    }

    // 3. MIDI 自动 noteOff
    midi.update();

    // 4. 状态栏刷新 (1Hz)
    if (millis() - lastStatusMs > 1000) {
        display.updateStatus(bleEnabled, midi.isConnected(), battery);
    }

    // 5. 电源管理：30s 调暗 → 5min 待机 → 15min 深度睡眠
}
```

## 电源管理

```
AWAKE ──30s──→ DIMMED (亮度20) ──5min──→ STANDBY (屏幕关) ──15min──→ DEEP_SLEEP
  ↑                ↑                        ↑
  └──── 按键/IMU ──┴──── 按键/IMU ──────────┘
```

- DIMMED：亮度降至 20，保持 BLE 连接
- STANDBY：亮度 0，保持 BLE 连接
- DEEP_SLEEP：`esp_deep_sleep_start()`，GPIO0 唤醒

## 正确性属性

### Property 1: 角度输出范围
*对于任意*加速度输入，ThereminEngine 的 roll_angle 输出范围为 [-90, 90] 度。

### Property 2: 音符范围
*对于任意* roll_angle，ThereminVoice 输出的 MIDI 音符 ∈ [0, 127]。

### Property 3: 静止吸附
*当* roll_delta < 0.8° 时，targetFreq = 精确音高频率（无滑音偏差）。

### Property 4: 音频只在按住时发声
*当* KEY2 未按下时，AudioFeedback 必须 silence，MidiManager 必须发送 noteOff。

### Property 5: BLE MIDI 连接时本地静音
*当* BLE MIDI 已连接时，ThereminVoice 不调用 `audio.setTone()`，声音由接收端设备输出。

### Property 6: 分割线不重复
*对于*任意相邻半音键，它们之间仅绘制一条分割线。

## 错误处理

| 组件 | 失败场景 | 处理策略 |
|------|---------|---------|
| IMU/BMI270 | I2C 通信失败 | 返回零加速度，角度为 0 |
| 显示屏 | SPI 通信异常 | M5Unified 内部处理 |
| Speaker | I2S 初始化失败 | 禁用音频反馈，BLE MIDI 正常工作 |
| BLE (NimBLE) | 连接断开 | 自动恢复广播 |
| BLE | 广播失败 | `onDisconnect` 回调中自动 `startAdvertising()` |
