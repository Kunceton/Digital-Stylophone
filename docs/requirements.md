# 需求文档：Stylophone S1 数字触控乐器

## 简介

在 M5Stack Stick S3 (ESP32-S3) 上实现 Stylophone S1 数字触控乐器。参考真实 Stylophone S1 的金属触控键盘设计，通过 IMU 倾斜角度选择音符，按住 KEY2 发声，BLE MIDI 输出 + 内置喇叭音频反馈。支持滑音（Portamento）效果。

## 术语表

- **ThereminEngine**: IMU 角度追踪引擎，从 BMI270 加速度数据计算 Roll/Pitch 角度，输出 ThereminState（文件名保留 Theremin 前缀，源自项目早期概念）
- **ThereminVoice**: Stylophone 音色控制，X轴倾斜选音符，支持滑音过渡，映射为 MIDI noteOn/noteOff 和本地音频（文件名保留 Theremin 前缀）
- **MidiManager**: BLE MIDI 管理模块，基于 NimBLE 栈，负责广播、连接、MIDI 消息发送
- **AudioFeedback**: 内置喇叭音频反馈模块，通过 M5Unified Speaker API 播放锯齿波音调
- **Settings**: 设置菜单模块，IMU 导航，支持 BLE MIDI 开关、亮度、音量调节，弹窗滑条
- **UI**: 屏幕显示模块，Stylophone S1 金属面板键盘风格
- **ButtonHandler**: 按键处理模块，KEY1(右键)短按切八度/长按进 Settings，KEY2(左键)按住发声

## 需求

### 需求 1：IMU 角度追踪

**用户故事：** 作为用户，我希望倾斜设备时能被准确检测到，以便选择不同音符。

#### 验收标准

1. WHEN 用户倾斜设备时, THE ThereminEngine SHALL 以 200Hz 频率读取 BMI270 加速度数据
2. THE ThereminEngine SHALL 通过 atan2(ax, az) 计算 Roll 角度（X轴左右倾斜），范围 ±90°
3. THE ThereminEngine SHALL 通过 atan2(ay, az) 计算 Pitch 角度（Y轴前后倾斜），范围 ±90°
4. THE ThereminEngine SHALL 对原始角度值进行低通滤波（alpha=0.10），消除高频噪声
5. THE ThereminEngine SHALL 计算每帧角度变化率（delta），用于检测设备是否在转动
6. THE ThereminState SHALL 包含：roll_angle、pitch_angle、roll_delta、pitch_delta、is_active
7. THE ThereminEngine SHALL 设有 2.0° 死区，过滤敲击振动等微小干扰
8. THE ThereminEngine SHALL 在 300ms 无角度变化后将 is_active 置为 false

### 需求 2：Stylophone 音色控制

**用户故事：** 作为用户，我希望像演奏真实 Stylophone 一样，按住发声键后倾斜设备选择音符，转动时有滑音效果。

#### 验收标准

1. THE ThereminVoice SHALL 将 Roll 角度（-60°~+60°）通过非线性映射（指数 1.5）映射为 12 个全音键位置（底部行）
2. THE ThereminVoice SHALL 在 Pitch 角度 < -10° 时切换到半音键行（顶部行 8 键）
3. WHEN 按住 KEY2 发声时, THE ThereminVoice SHALL 发送 noteOn + 播放本地音调
4. WHEN 设备静止时（roll_delta < 0.8°）, THE ThereminVoice SHALL 吸附到精确音高
5. WHEN 设备转动时, THE ThereminVoice SHALL 使用连续频率实现滑音过渡（低通滤波 alpha=0.35）
6. WHEN 松开 KEY2 时, THE ThereminVoice SHALL 发送 noteOff + 停止本地音调
7. THE 键盘布局 SHALL 与真实 Stylophone 一致：底部行 12 全音（A B C D E F G A B C D E），顶部行 8 半音（A# C# D# F# G# A# C# D#）
8. THE 键盘 SHALL 第一个 C 出现在底部行第 3 键位置
9. THE ThereminVoice SHALL 支持 KEY1 短按循环切换八度（Low/Mid/High）
10. WHEN BLE MIDI 已连接时, THE ThereminVoice SHALL 不调用本地音频（声音由接收端设备输出）

### 需求 3：BLE MIDI 输出

**用户故事：** 作为用户，我希望设备能通过蓝牙 MIDI 连接到 DAW 或手机音乐应用（如 GarageBand）。

#### 验收标准

1. WHEN 设备启动时, THE MidiManager SHALL 以 "Stylophone-S1" 为设备名开始 BLE 广播
2. THE MidiManager SHALL 使用 NimBLE BLE 栈实现 BLE MIDI 服务（UUID: 03B80E5A-EDE8-4B33-A751-6CE34EC4C700）
3. THE MidiManager SHALL 支持发送 noteOn、noteOff
4. WHEN BLE 连接断开时, THE MidiManager SHALL 自动恢复广播
5. THE MidiManager SHALL 在 UI 上显示连接状态（蓝色=开/已连，灰色=关）
6. WHEN 未连接时, THE MidiManager SHALL 不阻塞主循环
7. THE MidiManager SHALL 支持 BLE MIDI 开关（Settings 中控制），关闭时停止 MIDI 消息发送
8. THE BLE 开关状态 SHALL 持久化到 NVS，重启后保持

### 需求 4：内置喇叭音频反馈

**用户故事：** 作为用户，我希望按住发声键时内置喇叭发出即时音调反馈（仅在未连接 BLE MIDI 时）。

#### 验收标准

1. WHEN KEY2 按下且 BLE MIDI 未连接时, THE AudioFeedback SHALL 播放锯齿波音调（含二次谐波）
2. THE AudioFeedback SHALL 使用 `M5.Speaker.tone()` 产生持续音调
3. WHEN 频率变化时, THE AudioFeedback SHALL 更新音调（同 channel 替换）
4. WHEN 松开 KEY2 时, THE AudioFeedback SHALL 停止播放
5. THE AudioFeedback SHALL 支持 setVolume(0-255) 调节反馈音量
6. WHEN BLE MIDI 已连接时, THE AudioFeedback SHALL 静音（声音由接收端设备输出）

### 需求 5：屏幕显示 UI（Stylophone S1 风格）

**用户故事：** 作为用户，我希望在屏幕上看到 Stylophone S1 风格的金属面板键盘，包括当前音符、八度和连接状态。

#### 验收标准

1. THE UI SHALL 显示 **银色金属面板** + **黑色蚀刻细线**分隔的键盘（参考真实 Stylophone S1）
2. THE 半音键 SHALL 为 ∧ 形底部尖角设计，嵌入全音键之间
3. THE 相邻半音键之间 SHALL 仅绘制一条分割线
4. THE 状态栏（25px 高）SHALL 显示 BLE 状态、Stylophone 标题（彩虹渐变色）、电池电量
5. THE 键盘区 SHALL 铺满屏幕宽度（20px × 12 键 = 240px）
6. THE 音符名 SHALL 显示在键盘下缘与底部信息栏分隔线之间、垂直居中
7. THE 全音键标签 SHALL 位于按键内部偏下位置
8. THE 底部信息栏（23px 高）SHALL 左侧显示 Octave、右侧显示 CH，通过白色横线与上方分隔
9. THE 音符名 SHALL 始终白色、每帧强制刷新

### 需求 6：按键交互

**用户故事：** 作为用户，我希望通过按键调整八度和进入设置菜单。

#### 验收标准

1. WHEN 用户短按 KEY1（右键）时, THE 设备 SHALL 循环切换八度（Low → Mid → High → Low）
2. WHEN 用户长按 KEY1（右键）超过 800ms 时, THE 设备 SHALL 进入 Settings 页面
3. WHEN 用户按住 KEY2（左键）时, THE 设备 SHALL 持续发声（BLE MIDI 未连接时本地出声，已连接时仅发送 MIDI）
4. WHEN 用户在 Settings 中短按 KEY2 时, THE 设备 SHALL 确认当前选项
5. WHEN 用户在 Settings 弹窗中短按 KEY1 时, THE 设备 SHALL 取消弹窗

### 需求 7：Settings 设置菜单

**用户故事：** 作为用户，我希望通过 IMU 倾斜导航设置菜单，调节 BLE MIDI 开关、亮度和音量。

#### 验收标准

1. WHEN 用户长按 KEY1 进入 Settings 时, THE 设备 SHALL 显示设置页面（独立 header，3 个选项）
2. THE Settings SHALL 支持 IMU Pitch 倾斜导航光标（外倾>20°→上移，内倾>20°→下移，回正到±8°时触发）
3. THE Settings SHALL 第一项为 BLE MIDI 胶囊开关（KEY2 切换）
4. THE Settings SHALL 第二项为亮度弹窗滑条（0-10 档，映射 20-200，隐藏档 255）
5. THE Settings SHALL 第三项为音量弹窗滑条（0-10 档，映射 0-230，隐藏档 255）
6. THE Settings 弹窗 SHALL 支持 IMU Roll 倾斜调节滑块（左倾→左移，右倾→右移）
7. THE Settings 弹窗 SHALL 支持 KEY2 确认、KEY1 短按取消
8. THE Settings 弹窗亮度 SHALL 实时预览屏幕亮度
9. THE Settings 弹窗音量 SHALL 播放 80ms 短促 beep 预览（200~2000Hz 递增）
10. THE Settings 光标切换 SHALL 播放 880Hz 导航音（50ms）
11. WHEN 在 Settings 主菜单长按 KEY1 时, THE 设备 SHALL 退出 Settings
12. THE Settings SHALL 支持隐藏档位（滑块在最大值时长按 KEY2 激活 255 值）

### 需求 8：设置持久化

**用户故事：** 作为用户，我希望设备重启后能记住上次的设置。

#### 验收标准

1. THE 设备 SHALL 使用 NVS（Preferences）持久化以下设置：BLE 开关、Octave、CH、亮度、音量
2. WHEN 设备启动时, THE 设备 SHALL 从 NVS 加载并应用所有保存的设置
3. WHEN 用户修改任何设置时, THE 设备 SHALL 立即保存到 NVS

### 需求 9：低功耗管理

**用户故事：** 作为用户，我希望设备在不用时自动降低功耗。

#### 验收标准

1. WHEN 30 秒内无按键操作且无 IMU 活动时, THE 设备 SHALL 调暗屏幕背光至 20
2. WHEN 5 分钟内无活动时, THE 设备 SHALL 关闭屏幕（亮度 0），保持 BLE 连接
3. WHEN 15 分钟内无活动时, THE 设备 SHALL 进入深度睡眠（esp_deep_sleep），按 GPIO0 唤醒
4. WHEN 用户操作设备时, THE 设备 SHALL 恢复正常亮度和工作状态

### 需求 10：PlatformIO 构建配置

**用户故事：** 作为开发者，我希望项目有完整的 PlatformIO 构建配置。

#### 验收标准

1. THE 项目 SHALL 提供 platformio.ini，使用 espressif32 平台、m5stack-stamps3 板定义
2. THE 项目 SHALL 依赖 M5Unified、M5GFX、NimBLE-Arduino 库
3. WHEN 开发者执行 `pio run -t upload` 时, THE 固件 SHALL 成功编译并通过 USB 烧录
