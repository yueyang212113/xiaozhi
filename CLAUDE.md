# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## 项目简介

小智 (XiaoZhi) 是一个基于 MCP 协议的 AI 语音聊天机器人固件，运行在 ESP32 系列芯片上。通过流式 ASR + LLM + TTS 架构连接云端大模型（通义千问、DeepSeek 等）实现实时语音交互，并通过 MCP（Model Context Protocol）协议控制硬件设备。

## 构建系统

- **框架**: ESP-IDF >= 5.5.2（**不要使用 v6.0+**，与本项目不兼容）
- **构建工具**: CMake（根目录 `CMakeLists.txt`，主程序 `main/CMakeLists.txt`）
- **依赖管理**: `main/idf_component.yml`（IDF 组件管理器）
- **分区表**: `partitions/v2/`，支持 4/8/16/32MB 闪存（默认 16MB）
- **最小化构建**: 根目录 `CMakeLists.txt` 中 `idf_build_set_property(MINIMAL_BUILD ON)` 减少编译时间

```bash
idf.py set-target esp32s3          # 设置目标芯片
idf.py menuconfig                  # 配置板子（Xiaozhi Assistant → Board Type）
idf.py build                       # 编译
idf.py flash                       # 烧录
idf.py flash monitor               # 烧录并监控
python scripts/release.py <board>  # 自动化编译+烧录脚本
```

## 架构

### 核心单例: Application (`main/application.cc`)

入口: `app_main()` → `Application::GetInstance().Initialize()` → `Application::Run()`。主循环是基于 FreeRTOS EventGroups 的事件驱动状态机。

### 状态机 (`main/device_state_machine.h`)

状态流转: `Unknown → Starting → WifiConfiguring → Idle → Connecting → Listening ↔ Speaking → Upgrading / Activating / AudioTesting / FatalError`

### 音频流水线 (`main/audio/audio_service.h`)

三个 FreeRTOS 任务（input、output、opus_codec）处理两条数据流：
- **上行**: 麦克风 → [音频处理器] → 编码队列 → Opus编码器 → 发送队列 → 云端
- **下行**: 云端 → 解码队列 → Opus解码器 → 播放队列 → 扬声器
- 编码格式: Opus，60ms 帧时长，16kHz 单声道

### 协议层 (`main/protocols/`)

`Protocol`（抽象基类）→ `WebSocketProtocol` / `MQTTProtocol`。WebSocket 为主协议；MQTT+UDP 为备选。二进制帧格式: `BinaryProtocol2`（16字节头部）和 `BinaryProtocol3`（6字节头部）。

### MCP 服务端 (`main/mcp_server.h`)

设备端 MCP 实现，将硬件能力暴露为工具。通过协议层使用 JSON-RPC 2.0 通信。

### 显示系统 (`main/display/`)

```
Display (抽象基类)
  ├── NoDisplay          (无显示)
  ├── OledDisplay        (单色 OLED: SSD1306, SH1106)
  ├── EmoteDisplay       (基础表情动画)
  └── LvglDisplay        (LVGL 9.5 UI)
       └── LcdDisplay    (LCD 面板)
            ├── SpiLcdDisplay   (SPI 接口)
            ├── RgbLcdDisplay   (RGB 接口)
            └── MipiLcdDisplay  (MIPI 接口)
```

### 板级抽象 (`main/boards/`)

支持 70+ 种开发板。类继承: `Board`（基类）→ `WifiBoard`（WiFi 板）或 `Ml307Board`（4G 板）。

每个板子目录 `main/boards/<name>/` 包含:
- **`config.h`** — GPIO 引脚定义和硬件常量
- **`config.json`** — 构建配置（目标芯片、Flash 大小、分区表、sdkconfig 追加项）
- **`<name>_board.cc`** — 板级实现类，以 `DECLARE_BOARD(ClassName)` 结尾

板级类通过 `DECLARE_BOARD` 宏注册到工厂。板子文件由 `main/CMakeLists.txt` 中的 `CONFIG_BOARD_TYPE_*` 条件编译块和 `main/Kconfig.projbuild` 中的 `choice BOARD_TYPE` 菜单联动。

公共组件在 `main/boards/common/` 中: `button.h`, `backlight.h`, `i2c_device.h`, `adc_battery_monitor.h`, `esp32_camera.h` 等。

### 音频编解码器 (`main/audio/codecs/`)

- **`NoAudioCodecSimplex`** — 无编解码芯片，独立 I2S 总线（如 INMP441 麦克风 + MAX98357A 功放）
- **`NoAudioCodecDuplex`** — 无编解码芯片，共享 I2S 总线
- **`Es8311AudioCodec`** — ES8311 I2C 编解码器
- **`Es8374AudioCodec`** — ES8374 I2C 编解码器
- **`BoxAudioCodec`** — ESP-BOX 组合 ES8311+ES7210

### 资源系统 (`main/assets.cc`)

8MB 专用 Flash 分区存放动态内容（唤醒词、主题、字体、表情包）。支持网络下载更新。

## 添加新板子的步骤

1. 创建 `main/boards/<board-name>/` 目录
2. 编写 `config.h`（引脚定义）、`config.json`（构建配置）、`<name>_board.cc`（板级实现）
3. 在 `main/Kconfig.projbuild` 的 `choice BOARD_TYPE` 块中添加 `config BOARD_TYPE_<NAME>`
4. 在 `main/CMakeLists.txt` 中添加对应的 `elseif(CONFIG_BOARD_TYPE_<NAME>)` 块，设置 `BOARD_TYPE`、`BUILTIN_TEXT_FONT`、`BUILTIN_ICON_FONT`、`DEFAULT_EMOJI_COLLECTION`
5. **绝不要覆盖已有板子的 config** — 始终创建唯一的板型名，防止 OTA 更新冲突

字体选择参考:
- OLED 小屏 (128x32/64): `font_puhui_basic_14_1`, `font_awesome_14_1`
- 小 LCD (~1.5" 128x160/240x240): `font_puhui_basic_16_4`, `font_awesome_16_4`
- 中 LCD (~2" 240x320): `font_puhui_basic_20_4`, `font_awesome_20_4`
- 大 LCD (480x320+): `font_puhui_basic_30_4`, `font_awesome_30_4`

Emoji 集合: `twemoji_32`, `twemoji_64`, `noto-emoji_64`, `noto-emoji_128`, `otto-gif`

## 关键配置文件

- `sdkconfig.defaults`: 编译优化（体积优化、LVGL 组件裁剪、内存调优）
- `sdkconfig.defaults.esp32s3` 等: 芯片特定默认配置
- `main/Kconfig.projbuild`: 板子选择、OTA 地址、语言（38 种）、AEC 模式、显示风格
- 板子选择: menuconfig 的 `Xiaozhi Assistant → Board Type`

## 代码规范

- C++ Google 风格，全面使用 FreeRTOS RTOS 原语
- 单例模式: `Application`、`Board`、`McpServer`、`AudioService`
- 状态变更通过 `AddStateChangeListener` 使用观察者模式
- 组件间通信基于回调函数
- JSON 处理使用 `cJSON` 库
- 多语言字符串外置在 `main/assets/lang_config.h`
