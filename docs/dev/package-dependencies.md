# 包依赖图与分层约束

本文是插件源码（`src/`）的包级依赖图。每个包固定在某一层，**跨包依赖只能从高层指向低层**，不允许反向或同层跨包依赖；包内部文件之间的依赖不计入跨包边。

- 模块职责与数据流见 [`architecture.md`](architecture.md)
- 校验脚本：[`tools/check-package-layering.py`](../../tools/check-package-layering.py)
- 校验已接入 CTest（`package_layering`）

## 1. 层级定义

| 层级 | 职责 | 允许依赖 |
|------|------|----------|
| L5 入口与装配 | OBS 模块入口、对象创建与生命周期 | 任意更低层 |
| L4 停靠面板 | 面板整体协调、账户/推流/设置入口装配 | L0–L3 |
| L3 UI 组件 | 可复用界面组件与对话框 | L0–L2 |
| L2 应用服务 | 状态编排、连接状态机、TTS 队列与路由 | L0–L1 |
| L1 基础设施与协议适配 | HTTP/配置/协议编解码/音频与 OBS 适配 | L0 |
| L0 基础类型与抽象接口 | 纯数据类型、协议常量、后端接口 | 无 |

## 2. 包清单

| 层级 | 包 | 文件 | 职责 |
|------|----|------|------|
| L0 | `danmaku-types` | `danmaku/danmaku-types.h` | 弹幕/礼物/SC/大航海/点赞/进房消息结构 |
| L0 | `open-live-types` | `danmaku/open-live-types.h` | 开放平台凭据与响应 DTO |
| L0 | `danmaku-packet` | `danmaku/danmaku-packet.h` | 长连协议包头、操作码与命令常量 |
| L0 | `tts-contracts` | `tts/tts-types.h`、`tts/tts-backend.h` | TTS 配置/消息类型与 `ITtsBackend` 接口 |
| L1 | `bilibili-api` | `bilibili-api.{h,cpp}` | B站 Web API（libcurl） |
| L1 | `config` | `config-manager.{h,cpp}` | 配置持久化、字段加密与运行时映射 |
| L1 | `open-live-client` | `danmaku/open-live-client.{h,cpp}` | 开放平台 HTTP 协议客户端（签名/请求/解析） |
| L1 | `danmaku-codec` | `danmaku/danmaku-codec.{h,cpp}` | 长连二进制包编解码与解压 |
| L1 | `danmaku-parser` | `danmaku/danmaku-parser.{h,cpp}` | 业务消息 JSON → 领域消息结构 |
| L1 | `obs-stream-service` | `obs-stream-service.{h,cpp}` | OBS 推流服务临时覆盖与恢复 |
| L1 | `tts-cleaner` | `tts/tts-cleaner.{h,cpp}` | 播报文本清洗与 SSML 文本构造 |
| L1 | `azure-tts-backend` | `tts/azure-tts-backend.{h,cpp}` | Azure Speech 合成实现 |
| L1 | `pcm-audio-sink` | `tts/pcm-audio-sink.{h,cpp}` | 通道 A：本机音频设备播放 |
| L1 | `obs-audio-source` | `tts/obs-audio-source.{h,cpp}` | 通道 B：OBS 音频输入源与 PCM 泵送 |
| L2 | `auth-service` | `auth-service.{h,cpp}` | `SessionState` / `UserService` / `LiveService` / `AuthService` |
| L2 | `danmaku-ws` | `danmaku-ws.{h,cpp}` | 弹幕长连客户端（状态机、心跳、重连、故障切换） |
| L2 | `tts-manager` | `tts/tts-manager.{h,cpp}` | TTS 队列、过滤合并、路由与播放编排 |
| L3 | `danmaku-display` | `danmaku-display.{h,cpp}` | 弹幕列表与连接状态控件 |
| L3 | `danmaku-settings-dialog` | `danmaku-settings-dialog.{h,cpp}` | 开放平台弹幕设置对话框 |
| L3 | `tts-settings-dialog` | `tts/tts-settings-dialog.{h,cpp}` | TTS 设置与试听对话框 |
| L4 | `bili-dock` | `bili-dock.h`、`bili-dock*.cpp` | 停靠面板骨架及布局/账户/推流分文件实现 |
| L5 | `plugin-main` | `plugin-main.cpp` | OBS 模块入口、服务装配与生命周期 |

## 3. 依赖图

箭头 `A --> B` 表示「包 A 依赖包 B」，方向只能自上层指向下层。

```mermaid
flowchart TD
  subgraph L5["L5 入口与装配"]
    plugin_main["plugin-main"]
  end

  subgraph L4["L4 停靠面板"]
    bili_dock["bili-dock"]
  end

  subgraph L3["L3 UI 组件"]
    danmaku_display["danmaku-display"]
    danmaku_settings["danmaku-settings-dialog"]
    tts_settings["tts-settings-dialog"]
  end

  subgraph L2["L2 应用服务"]
    auth_service["auth-service"]
    danmaku_ws["danmaku-ws"]
    tts_manager["tts-manager"]
  end

  subgraph L1["L1 基础设施与协议适配"]
    bilibili_api["bilibili-api"]
    config["config"]
    open_live_client["open-live-client"]
    danmaku_codec["danmaku-codec"]
    danmaku_parser["danmaku-parser"]
    obs_stream["obs-stream-service"]
    tts_cleaner["tts-cleaner"]
    azure_tts["azure-tts-backend"]
    pcm_sink["pcm-audio-sink"]
    obs_source["obs-audio-source"]
  end

  subgraph L0["L0 基础类型与抽象接口"]
    danmaku_types["danmaku-types"]
    open_live_types["open-live-types"]
    danmaku_packet["danmaku-packet"]
    tts_contracts["tts-contracts"]
  end

  plugin_main --> bili_dock
  plugin_main --> auth_service
  plugin_main --> danmaku_ws
  plugin_main --> tts_manager
  plugin_main --> bilibili_api
  plugin_main --> config
  plugin_main --> obs_source

  bili_dock --> auth_service
  bili_dock --> tts_manager
  bili_dock --> config
  bili_dock --> danmaku_display
  bili_dock --> danmaku_settings
  bili_dock --> tts_settings
  bili_dock --> obs_stream

  danmaku_display --> danmaku_ws
  danmaku_settings --> config
  tts_settings --> tts_manager
  tts_settings --> tts_contracts

  auth_service --> bilibili_api
  auth_service --> config
  danmaku_ws --> config
  danmaku_ws --> open_live_client
  danmaku_ws --> danmaku_codec
  danmaku_ws --> danmaku_parser
  danmaku_ws --> danmaku_packet
  danmaku_ws --> danmaku_types
  tts_manager --> azure_tts
  tts_manager --> tts_cleaner
  tts_manager --> pcm_sink
  tts_manager --> obs_source
  tts_manager --> danmaku_types
  tts_manager --> tts_contracts

  config --> open_live_types
  config --> tts_contracts
  open_live_client --> open_live_types
  danmaku_codec --> danmaku_packet
  danmaku_parser --> danmaku_packet
  danmaku_parser --> danmaku_types
  tts_cleaner --> tts_contracts
  azure_tts --> tts_contracts
```

## 4. 分层规则

1. **只许向下**：包间依赖必须满足 `layer(source) > layer(target)`；发现反向或同层跨包依赖即视为失败。
2. **协议层不认识服务层**：`danmaku-parser` / `danmaku-codec` 只能依赖 L0，不得引用 `danmaku-ws`、`config` 或 UI。
3. **服务层不依赖 UI**：`auth-service`、`danmaku-ws`、`tts-manager` 只通过信号/返回值对外暴露，不引用面板或对话框。
4. **UI 组件不直接实现协议/音频**：UI 只做展示与参数收集，网络、编解码、音频泵送留在 L1/L2。
5. **入口层做装配**：`plugin-main` 负责创建与销毁服务，其他包不拥有全局服务生命周期。
6. **共享契约放 L0**：仅跨层共享的数据结构与抽象接口放在 L0，避免基础包反向依赖上层实现。

## 5. 校验方式

```bash
python3 tools/check-package-layering.py
# 或运行全部测试（包含 package_layering）
ctest --test-dir build --output-on-failure
```

脚本会检查：

- `src/` 下每个 `.h/.cpp` 恰好归属一个包；
- 所有双引号内部 `#include` 均可解析并归属到已知包；
- 不存在 `layer(target) >= layer(source)` 的跨包依赖；
- 输出每个包的直接依赖清单。

新增/拆分源文件时必须同步更新脚本里的 `PACKAGES` 映射和本文第 2 节。

## 6. 迭代记录

### 第 1 轮：识别初始依赖问题

初始状态下存在以下不合理的跨包依赖：

| 位置 | 问题 |
|------|------|
| `danmaku/danmaku-parser.h` → `../danmaku-ws.h` | 协议解析包反向依赖服务包 `danmaku-ws`，并与 `danmaku-ws.cpp` → `danmaku-parser.h` 形成包级环；同时把 `config`、Qt Network 等拖入解析层 |
| `config-manager.h` → `danmaku/open-live-client.h` | 配置包仅为 `OpenLiveCredentials` 依赖整个 HTTP 协议客户端 |
| `tts/tts-manager.h` → `../danmaku-ws.h` | TTS 服务仅为消息结构体依赖弹幕长连服务 |
| `bili-dock.h` → `bilibili-api.h` | 面板头文件未直接使用却包含 HTTP 客户端头，增加 UI 对基础设施的直接耦合并拖慢编译 |

### 第 2 轮：拆分共享类型并修正引用

- 新增 `danmaku/danmaku-types.h`，承接原 `danmaku-ws.h` 中的 6 类消息结构；`danmaku-ws.h`、`danmaku-parser.h`、`tts-manager.h` 改为引用该头文件。
- 新增 `danmaku/open-live-types.h`，承接 `OpenLiveCredentials` / `OpenLiveStartResult` / `OpenLiveAck`；`config-manager.h` 与 `open-live-client.h` 改为引用该头文件。
- 移除 `bili-dock.h` 对 `bilibili-api.h` 的无用包含。
- `danmaku-parser.h` 补上自身直接使用的 `nlohmann/json.hpp`，不再依赖别的头文件间接带入。
- 包级环与反向依赖全部消失。

### 第 3 轮：收敛分层并接入自动校验

- 首版校验脚本报出 `tts-backend(L0) → tts-types(L0)` 的同层跨包依赖；将两者合并为基础契约包 `tts-contracts`，使所有跨包依赖严格指向更低层。
- 校验脚本接入 CTest：每次运行 `ctest` 都会执行 `package_layering`，分层规则从文档约定变成可执行门禁。
- 校验结果：所有包均已归层，无未归属文件、无未解析 include、无反向/同层跨包依赖（`PASS`）。
