# 实现计划：Stylophone S1 数字触控乐器

## 概述

在 M5Stack Stick S3 (ESP32-S3) 上实现 Stylophone S1。核心功能已全部完成，BLE MIDI 已验证可连接 GarageBand。

## 当前状态

### 已完成 ✓

- [x] 1. ThereminEngine（IMU 角度追踪）
  - atan2 角度计算 + 低通滤波 (alpha=0.10)
  - 死区 2.0°（过滤敲击振动）
  - 活跃超时 300ms
  - Roll/Pitch 角度输出 + 变化率检测
  - 文件: `src/theremin_engine.h/.cpp`

- [x] 2. ThereminVoice（Stylophone 音色控制）
  - Roll 角度（-60°~+60°）→ 非线性映射（指数 1.5）→ 12 全音键底部行
  - Pitch < -10° → 8 半音键顶部行（外倾切半音）
  - 静止吸附（delta < 0.8°）+ 转动滑音（低通 alpha=0.35）
  - Octave 循环切换（Low/Mid/High）
  - 键盘布局：A B C D E F G A B C D E / A# C# D# F# G# A# C# D#
  - 实例级 name_buf[8]（避免 static 竞态）
  - BLE MIDI 连接时本地音频静音（声音由接收端输出）
  - 文件: `src/theremin_voice.h/.cpp`

- [x] 3. AudioFeedback（锯齿波音调）
  - M5.Speaker.tone() 持续发声（UINT32_MAX 无限循环）
  - 64 样本锯齿波波表
  - 同 channel 频率替换（频率变化 > 1.0Hz 才调用，避免打断扬声器）
  - 文件: `src/audio_feedback.h/.cpp`

- [x] 4. UI（Stylophone S1 金属面板风格）
  - 银色金属面板（0xCE79）+ 黑色蚀刻细线（0x4228）
  - 半音键 ∧ 形底部尖角（CHEVRON=4）
  - 相邻半音键共享分割线
  - 键盘铺满屏幕宽度（KEY_W=20, 12键=240px）
  - 按键凸起立体光影（左高光 + 右阴影）
  - Status Bar 25px（蓝牙像素图标 + Stylophone 彩虹字 + 电池条形图）
  - Bottom Info 23px（Octave 左 / CH 右），白色分割线
  - noteName 每帧强制重绘（Font2 白色，KB_BOTTOM~BOTTOM_Y 居中）
  - Settings 页面（独立 header，胶囊开关，弹窗滑条）
  - 弹窗仅重绘弹窗区域（drawPopup），不全屏刷新
  - 文件: `src/ui.h/.cpp`

- [x] 5. ButtonHandler（按键映射）
  - KEY1(BtnB 右键): 短按切八度 / 长按(800ms)进入/退出 Settings
  - KEY2(BtnA 左键): 按住发声 / 短按(Settings 中确认) / 长按(弹窗中隐藏档位)
  - M5Unified 内部消抖（wasHold/wasClicked 边缘检测）
  - 文件: `src/button_handler.h/.cpp`

- [x] 6. MidiManager（BLE MIDI）
  - NimBLE BLE 栈（替代 Bluedroid，更省内存，iOS 兼容性更好）
  - BLE MIDI 服务 UUID: 03B80E5A-EDE8-4B33-A751-6CE34EC4C700
  - noteOn/noteOff + 自动 noteOff 超时 (40ms)
  - 设备名 "Stylophone-S1"
  - BLE MIDI 开关（setEnabled 控制 MIDI 消息发送）
  - BLE 广播始终保持（设备始终可被发现）
  - 已验证可连接 iOS GarageBand
  - 文件: `src/midi_manager.h/.cpp`

- [x] 7. Settings（设置菜单）
  - 3 个选项：BLE MIDI 胶囊开关、亮度弹窗、音量弹窗
  - IMU Pitch 导航光标（外倾>20°→上移，内倾>20°→下移，回正±8°触发）
  - IMU Roll 调节弹窗滑块（相同倾斜-回正机制）
  - 亮度弹窗：实时预览屏幕亮度
  - 音量弹窗：80ms 短促 beep 预览（200~2000Hz 递增）
  - 隐藏档位 255（滑块最大值时长按 KEY2 激活）
  - 导航音 880Hz（光标切换时 50ms）
  - KEY2 确认 / KEY1 短按取消弹窗 / KEY1 长按退出 Settings
  - slider 初始化从当前存储值（非固定 5）
  - 文件: `src/settings.h/.cpp`

- [x] 8. 设置持久化（NVS/Preferences）
  - BLE 开关、Octave、CH、亮度、音量 全部持久化
  - 启动时从 NVS 加载并应用所有设置
  - 每次修改立即保存
  - 文件: `src/main.cpp`

- [x] 9. 电源管理（三级）
  - 30s 无活动 → 亮度降至 20
  - 5min 无活动 → 屏幕关闭（亮度 0），保持 BLE
  - 15min 无活动 → 深度睡眠（esp_deep_sleep），GPIO0 唤醒
  - 文件: `src/main.cpp`

- [x] 10. main.cpp 集成
  - 200Hz IMU 循环 → voice.onAngleChange() / settings.navigate()
  - 20Hz UI 刷新 → display.showKey()
  - 1Hz 状态栏刷新 → display.updateStatus()
  - Settings 模式与乐器模式切换
  - BLE MIDI 连接瞬间静音本地喇叭
  - 文件: `src/main.cpp`

- [x] 11. 编译烧录验证
  - `pio run -t upload` 编译烧录成功
  - NimBLE-Arduino 库集成
  - 固件大小 ~715KB（NimBLE 比 Bluedroid 省 ~400KB）

### 待完成

- [ ] 12. MIDI 通道切换功能
  - 目前 CH 固定为 1（midiChannel 变量已持久化但无 UI 切换入口）
  - 需要在 Settings 或按键中添加通道切换
  - `midi.setChannel()` 接口已实现
  - _依赖：无_

- [ ] 13. UI 细节优化
  - 半音键底角边界线衔接（45° 斜线连通全音键竖线）
  - _依赖：无_
