# 项目交接文档：Stylophone S1 数字触控乐器

## 1. 当前任务目标

在 M5Stack Stick S3 (ESP32-S3) 上开发 **Stylophone S1 数字触控乐器**。核心功能：
- IMU 倾斜选音符（X轴 Roll = 键盘左右，Y轴 Pitch = 全音/半音行切换）
- 按住 KEY2 发声，抬起静音，转动时滑音过渡
- BLE MIDI 无线连接 DAW（GarageBand 等），已验证可连接 iOS GarageBand
- 内置喇叭锯齿波音频反馈（BLE MIDI 连接时自动静音）
- Stylophone S1 风格金属面板 UI
- Settings 页面（BLE MIDI 开关、亮度、音量调节，IMU 导航）
- 设置持久化（NVS 闪存，重启记忆）
- 三级电源管理（30s 调暗 → 5min 待机 → 15min 深度睡眠）

## 2. 已完成的工作

### 核心模块
| 文件 | 说明 |
|------|------|
| `src/theremin_engine.cpp/h` | IMU 角度追踪（atan2 + 低通滤波 alpha=0.10，死区 2.0°，活跃超时 300ms） |
| `src/theremin_voice.cpp/h` | 音色控制（Roll -60°~+60° 非线性映射指数 1.5→12全音键/8半音键，静止吸附 0.8°，滑音 alpha=0.35，Pitch < -10°切半音行） |
| `src/audio_feedback.cpp/h` | 锯齿波音调（M5.Speaker.tone，64 样本波表，频率变化 > 1.0Hz 才调用） |
| `src/midi_manager.cpp/h` | BLE MIDI（NimBLE 栈，noteOn/Off，auto-noteOff 40ms，setEnabled 开关，已验证 iOS GarageBand） |
| `src/button_handler.cpp/h` | 按键处理（KEY1=BtnB 右键，KEY2=BtnA 左键，M5Unified 内部消抖） |
| `src/settings.cpp/h` | Settings 模块（BLE MIDI 开关/亮度/音量，IMU 导航，弹窗，slider 初始化从存储值，持久化） |
| `src/main.cpp` | 主循环（200Hz IMU，20Hz UI，1Hz 状态栏，三级电源管理，Settings 集成，BLE 连接时本地静音） |

### UI（`src/ui.cpp/h`）
- **银色金属面板**（0xCE79）+ 黑色蚀刻细线（0x4228），半音键 ∧ 形底部尖角（CHEVRON=4）
- 键盘铺满屏幕（KEY_W=20, 12键=240px）
- 按键凸起立体光影（左高光 + 右阴影）
- Header 25px（蓝牙像素图标 + Stylophone 彩虹字 + 电池条形图）
- 底部信息栏 23px（Octave 左 / CH 右），白色分割线
- noteName 显示（Font2，KB_BOTTOM~BOTTOM_Y 居中，每帧强制重绘）
- Settings 页面（独立 header，胶囊开关，弹窗滑条，弹窗仅重绘弹窗区域 drawPopup）
- 低功耗：30s→亮度20，5min→黑屏待机，15min→深度睡眠

### 交互逻辑
- KEY1 短按 → 切八度，KEY1 长按(800ms) → 进入/退出 Settings
- KEY2 按住 → 发声（BLE MIDI 未连接时本地出声，已连接时仅发 MIDI）
- Settings 内：IMU Pitch 外倾>20°回正→光标上移，内倾>20°回正→光标下移（回正±8°触发）
- Settings 弹窗：IMU Roll 左右倾>20°回正→滑块移档，KEY2 确认，KEY1 短按取消
- 蓝牙图标（蓝=开/灰=关）与 Settings 胶囊开关联动
- Settings 导航音 880Hz（50ms），弹窗音量 beep 80ms（200~2000Hz）

### 持久化（Preferences/NVS）
- BLE 开关、Octave、CH、亮度、音量 全部持久化，重启记忆
- 每次修改立即保存，启动时加载并应用

## 3. 未完成的工作

- [ ] MIDI 通道切换功能（CH 目前固定为 1，`midi.setChannel()` 接口已实现但无 UI 入口）
- [ ] UI 细节优化（半音键底角边界线衔接）

## 4. 关键决策和原因

| 决策 | 原因 |
|------|------|
| 用 NimBLE 替代 Bluedroid | 更省内存（固件从 ~1.1MB 降至 ~715KB），iOS BLE MIDI 兼容性更好 |
| 用 `M5.Speaker.tone()` | 相比 playRaw，tone 无限循环稳定不中断 |
| setTone 只在频率变化 > 1.0Hz 时调用 | 避免 200Hz 重复调用打断扬声器 |
| BLE MIDI 连接时本地静音 | 行业惯例：声音由接收端设备输出，避免噼啪声 |
| 音频开关移出 KEY2 长按 | 之前 KEY2 长按 800ms 触发 toggleAudio 误关声音 |
| 按键命名 KEY1=右键(BtnB), KEY2=左键(BtnA) | 用户习惯左手按住演奏 |
| Roll 取反 | 体感方向修正（左倾→键盘左侧/低音） |
| Pitch < -10°→半音行 | 外倾切半音，符合人体工学 |
| 非线性映射（指数 1.5，范围 ±60°） | 中心键区放宽，边缘收窄，跟手 |
| 死区 2.0° + 滞回 3° | 防敲桌跳键和振动光标跳动 |
| CPU 160MHz | 降频减发热 |
| 充电 200mA | 提高充电速度 |
| noteName 每帧强制重绘 | 修复转动时显示不干净问题 |
| Settings slider 初始化从当前存储值 | 之前固定为 5，导致退出后不记忆 |
| 弹窗仅重绘弹窗区域（drawPopup） | 避免全屏刷新导致亮度调节闪烁 |
| 百分比文字与 bar 垂直居对齐 | 之前文字出界、压 bar |
| Settings 导航音仅在光标实际移动时触发 | 之前进入 Settings 就 beep（光标默认值变化误触发） |
| BLE 开关状态持久化 + 立即保存 | 之前只在弹窗确认时保存，主菜单切换不保存 |
| BLE 广播始终开启 | 避免 stopAdvertising/startAdvertising 导致 iOS 发现异常 |

## 5. 遇到的问题和解决方案

| 问题 | 方案 |
|------|------|
| 第一下按键发声 1s 就停 | KEY2_LONG(800ms) 触发 toggleAudio 误关，改用 KEY1 长按控制 |
| 扬声器 playRaw 不稳定 | 换用 `tone()` API |
| noteName 转动后显示乱码 | 1) 改实例级 buffer 2) 每帧强制重绘（不用 strcmp 跳过）|
| IMU 过于灵敏、敲桌跳键 | 1) 死区 0.5°→2.0° 2) 低通 α 0.15→0.10 3) 滞回 3° |
| Settings 退出后无法再进 | `drawSettings` 用 `lastPage/lastCursor` 做脏检查，退出值不变导致跳绘制，加 `justEntered` 强制首帧绘制 |
| Settings 弹窗 KEY1 短按无效 | 1) case 被误删 2) `closePopup` 后没调 `drawSettings` 3) `wasReleased` 与 `buttons.update` 冲突 |
| 震动导致弹窗误退出 | `wasReleased()` 受 GPIO 噪声触发，改用 `BTN_KEY1_SHORT`（M5Unified 内部消抖）|
| 音量调节无效 | voice 的 `setTone` 参数写死 230，改用 `settings.volume()` |
| 电池显示 0% | 按钮 GPIO 与 ADC 共用，长按时干扰，加 `if (bat > 0)` 过滤 |
| A2DP 库不支持 S3 | ESP32-S3 Arduino SDK 缺少 Classic BT，需自定义 sdkconfig 或换硬件方案 |
| BLE MIDI 手机搜不到 | 1) Bluedroid 栈 iOS 兼容性差，改用 NimBLE 2) 广播数据需包含设备名和服务 UUID 3) `setFlags(0x06)` 设置 BLE-only 可发现模式 |
| BLE 开关关闭后重启不记忆 | `saveSettings()` 只写在弹窗确认分支，BLE 切换走主菜单分支未保存。修复：`saveSettings()` 移到 if/else 外 |
| 进入 Settings 就 beep | `lastCursor` 是 static，退出时保留旧值，重新进入时光标重置为 0，旧值≠0 误触发 beep。修复：加 `!justEntered` 条件 |
| Settings slider 总是从 5 开始 | popup 打开时 `_slider` 固定重置为 5。修复：新增 `brightnessToSlider()`/`volumeToSlider()` 反向映射 |
| 亮度 popup 调节时屏幕闪烁 | `display.drawSettings()` 全屏 `fillScreen` + 重绘。修复：新增 `drawPopup()` 仅重绘弹窗区域 |
| 亮度 popup 每档无亮度变化 | 与闪烁同源，全屏重绘掩盖了亮度变化 |
| 百分比 100% 出界压 bar | bar 缩到 160px，圆钮半径 7→6，文字用 `fontHeight()` 与 bar 垂直居中 |
| BLE MIDI 连接后本地噼啪声 | `audio.setTone()` 先启动喇叭再 `silence()` 停止，快速交替产生点击声。修复：MIDI 连接时从源头不调用 `audio.setTone()` |
| BLE MIDI 广播数据缺少设备名 | iOS 无法发现。修复：使用 `BLEAdvertisementData` + `setName()` + `setCompleteServices()` + `setFlags(0x06)` |

## 6. 相关文件路径列表

```
ESP开发/M5Stack-Stick-S3/Digital-Stylophone/
├── platformio.ini
├── docs/
│   ├── requirements.md
│   ├── design.md
│   └── tasks.md
└── src/
    ├── main.cpp
    ├── theremin_engine.h / .cpp
    ├── theremin_voice.h / .cpp
    ├── audio_feedback.h / .cpp
    ├── midi_manager.h / .cpp
    ├── button_handler.h / .cpp
    ├── ui.h / .cpp
    ├── settings.h / .cpp
    └── ui.cpp.backup   (UI备份)
```

---
*最后更新：2026-05-29*
