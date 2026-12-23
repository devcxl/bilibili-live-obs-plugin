# 架构总览

本文描述插件当前实现的模块划分、依赖方向、线程模型与关键数据流，供开发与评审时快速建立全局视图。

- 术语约定见 [`CONTEXT.md`](../../CONTEXT.md)
- 包级依赖图、分层约束与校验见 [`package-dependencies.md`](package-dependencies.md)
- 非显然的设计决策见 [`docs/adr/`](../adr/)
- 已完成的特性方案见 [`docs/dev/specs/`](specs/)
- 历史缺陷与修复背景见 [`docs/dev/research/codebase-audit-report.md`](research/codebase-audit-report.md)

## 1. 定位与范围

本仓库是一个 **C++ 原生 OBS Studio 插件**（非 OBS 脚本、非外部服务），运行在 OBS 主进程内，提供：

1. B站账号扫码登录与登录态缓存
2. 直播标题/分区设置、开播/停播、OBS 推流服务自动配置
3. 基于开放平台官方长连的实时弹幕展示
4. 基于 Azure Speech 的弹幕语音播报（双通道音频）

插件不代理推流：推流由 OBS 自身的串流模块完成，插件负责向 B站申请开播，并将返回的推流地址/推流码写入 OBS 自定义推流服务（支持主/备用线路切换）。

## 2. 目录结构

```
src/
├── plugin-main.cpp            # OBS 模块入口、服务装配与生命周期
├── bili-dock.{h,cpp}          # 停靠面板骨架：服务接线、弹幕互动开关、设置入口
├── bili-dock-ui.cpp           # 面板布局与控件装配
├── bili-dock-account.cpp      # 扫码登录、账户展示与分区/标题事件
├── bili-dock-stream.cpp       # 开播/停播、推流线路切换与 OBS 前端事件
├── obs-stream-service.{h,cpp} # OBS 推流服务临时覆盖与恢复
├── danmaku-settings-dialog.{h,cpp} # 开放平台弹幕设置对话框
├── danmaku-display.{h,cpp}    # 弹幕列表 QWidget（展示 + 连接状态按钮）
├── auth-service.{h,cpp}       # SessionState / UserService / LiveService / AuthService
├── bilibili-api.{h,cpp}       # B站 Web API（HTTP + 扫码登录 + 直播接口）
├── config-manager.{h,cpp}     # 配置持久化与字段加密
├── danmaku-ws.{h,cpp}         # Open Live 长连客户端（状态机、心跳、重连、故障切换）
├── danmaku/
│   ├── open-live-client.{h,cpp}  # 开放平台 HTTP 协议（签名/start_app/heartbeat/end_app）
│   ├── open-live-types.h         # 开放平台凭据与响应 DTO
│   ├── danmaku-types.h           # 弹幕/礼物/SC 等领域消息结构
│   ├── danmaku-codec.{h,cpp}     # 官方长连二进制包编解码
│   ├── danmaku-parser.{h,cpp}    # 业务消息 JSON → 领域消息结构
│   └── danmaku-packet.h          # 包头与协议常量
└── tts/
    ├── tts-manager.{h,cpp}       # 队列、路由、状态编排（消费者）
    ├── tts-backend.h             # 后端接口
    ├── azure-tts-backend.{h,cpp} # Azure REST + PCM 流式合成
    ├── tts-cleaner.{h,cpp}       # 文本清洗与 SSML 文本构造
    ├── pcm-audio-sink.{h,cpp}    # 通道 A：QAudioSink 本机设备播放
    ├── obs-audio-source.{h,cpp}  # 通道 B：注册 OBS 音频输入源并泵送 PCM
    └── tts-settings-dialog.{h,cpp} # TTS 设置对话框
tests/                          # Qt Test 单元/集成测试（见 testing.md）
tools/tts-poc/                  # Azure TTS 可行性原型（不参与插件构建）
data/locale/                    # 运行时本地化数据（当前为空）
vendor/nlohmann/                # 单头 JSON 库
```

## 3. 分层与依赖方向

```
┌─────────────────────────────────────────────┐
│                  UI 层                       │
│  BiliDock / DanmakuDisplay / TtsSettingsDialog
└───────────────┬─────────────────────────────┘
                │ 调用（同步方法 + Qt 信号槽）
┌───────────────▼─────────────────────────────┐
│                 服务层                       │
│ AuthService / UserService / LiveService     │
│ DanmakuWebSocket / TtsManager               │
└───────────────┬─────────────────────────────┘
                │
┌───────────────▼─────────────────────────────┐
│              基础设施层                      │
│ BilibiliApi (curl) / OpenLiveClient (QNAM)  │
│ ConfigManager / AzureTtsBackend / 音频 Sink │
└─────────────────────────────────────────────┘
```

约束：

- 包级依赖必须严格向下，每个包固定归属一层；完整包图、分层清单与校验脚本见 [`package-dependencies.md`](package-dependencies.md)。
- UI 层不直接发 HTTP，也不直接解析协议；所有 B站协议细节收敛在 `BilibiliApi` 与 `danmaku/`。
- `danmaku-parser` / `danmaku-codec` 等协议包只依赖 L0 类型与协议常量，不反向引用 `DanmakuWebSocket` 或配置。
- `DanmakuWebSocket` 不依赖 UI，只发 Qt 信号；`DanmakuDisplay` 与 `TtsManager` 都是消费者。
- `TtsManager` 不依赖 `BiliDock`，只依赖消息结构与配置；设置对话框是唯一直接操作它的 UI。
- 服务对象由 `plugin-main.cpp` 创建并持有，`BiliDock` 只保存裸指针，不拥有服务生命周期。

## 4. 启动与退出生命周期

```
obs_module_load()
  ├── register_obs_tts_source()      # 注册 bilibili_live_tts_source 音频源
  └── obs_frontend_add_event_callback()

OBS_FRONTEND_EVENT_FINISHED_LOADING
  └── obs_queue_task(OBS_TASK_UI, dock_load)
        ├── init_services()          # api/cfg/state/user/live/auth/danmaku_ws/tts
        ├── new BiliDock(main_window)
        ├── obs_frontend_add_dock_by_id(...)
        ├── restore_live_state()
        └── QTimer::singleShot(500, refresh_account_info)

OBS_FRONTEND_EVENT_EXIT
  └── dock_unload()
        ├── cfg->save()
        ├── delete dock
        └── destroy_services()       # tts → auth → danmaku_ws → live → user → state → cfg → api
```

注意：OBS 前端事件回调在非 UI 线程触发，所有 UI 操作都通过 `obs_queue_task(OBS_TASK_UI, ...)` 投递。这是历史缺陷 [P0-2] 的修复结果。

## 5. 线程模型

| 组件 | 执行上下文 | 网络方式 | 阻塞风险 |
|------|------------|----------|----------|
| `BilibiliApi` | 调用方线程（当前为 UI 线程） | libcurl 同步请求，10s 超时，每次请求独立 `CURL*` | 有：调用期间 UI 线程阻塞；仅用于用户显式操作路径 |
| `DanmakuWebSocket` | UI 线程 | `QNetworkAccessManager` 异步；自身持有 `nam_`，测试可注入 | 无 |
| `OpenLiveClient` | 调用方（UI 线程） | 由 `DanmakuWebSocket` 传入的 QNAM 异步发送 | 无 |
| `AzureTtsBackend` | UI 线程 | QNAM 异步 + `readyRead` 流式收 PCM | 无 |
| `QAudioSink`（通道 A） | UI 线程 | 系统音频回调 | 无 |
| `ObsAudioSourceSink`（通道 B） | UI 线程 QTimer 每 20ms 泵送；源注册表用互斥锁保护 | 直接 `obs_source_output_audio()`，无环形缓冲 | 有界（单帧 20ms）；源在泵送期间持有 `obs_source_get_ref()` |
| `ConfigManager` | UI 线程 | 文件 I/O | 小文件，可接受 |

设计原则：

- 长连与 TTS 全部异步，避免网络抖动拖死 UI。
- 弹幕协议层不启动额外线程；所有重连/心跳由 `QTimer` 驱动。
- 销毁顺序保证消费者（TTS、弹幕）先于被依赖对象（Api、Config）释放。

## 6. 关键数据流

### 6.1 扫码登录

```
BiliDock::on_login_clicked
  → BilibiliApi::get_passport_qrcode()       # 取二维码 URL
  → 二维码渲染（libqrencode）
  → QTimer 轮询 poll_passport_qrcode()
  → 成功后 UserService::save_user_data()     # 持久化 cookie/uid/room_id/csrf
  → SessionState 更新 → UI 切到已登录态
```

登录态缓存：`ConfigManager` 的 `users` 表 + `current_uid`；`UserService::init_current_user()` 在启动时恢复。

### 6.2 开播 / 停播

```
BiliDock::do_start_live
  → LiveService::start_live(title, area)
      → BilibiliApi::update_title / update_area（如需要）
      → BilibiliApi::start_live(room_id, area_id)  # 返回主/备用 RTMP 地址与密钥
  → 更新 SessionState::is_live
  → configure_obs_stream(主线路)                 # 写入 OBS 自定义推流服务并保存
  → 自动启动 OBS 串流
  → start_danmaku()                              # 自动进入弹幕互动
```

停播走 `LiveService::stop_live` → `BilibiliApi::stop_live`。面板停播会同时停止 OBS 串流并恢复开播前的 OBS 推流服务配置；OBS 自身的「停止串流」只触发 UI 状态同步，不会调用 B站停播接口。

### 6.3 弹幕接收（Open Live）

```
DanmakuWebSocket::connect_to_room()
  → snapshot_credentials()                    # App ID / AK / SK / Code
  → OpenLiveClient::post_start(nam, creds)    # 异步 POST /v2/app/start
  → parse_start_response                     # game_id, auth_body, wss_link[]
  → 选择集群链接 → QWebSocket::open(wss)
  → 发送鉴权包（auth_body）
  → 启动 20s 项目心跳（POST /v2/app/heartbeat）
  → 接收二进制帧 → danmaku-codec 解包 → danmaku-parser 解析
  → 发 Qt 信号：danmaku_received / gift_received / super_chat_received / ...
  → 消费者：DanmakuDisplay（展示）、TtsManager（播报）
```

连接状态机（详见 ADR-006）：

```
Closed ──connect──▶ Connecting ──鉴权成功──▶ Connected
   ▲                    │                       │
   │                    └──失败/超时──┐          │
   └──手动关闭──────────┘             ▼          │
                                  退避重连 ◀────┘（网络抖动/对端关闭）
```

- 网络故障：指数退避 2s → 30s，多集群链接轮换。
- 手动关闭：不发重连，best-effort `end_app`。
- `start_app` 返回 7001：按"未正常 end 需间隔 1 分钟"退避（疑似冷却，官方未证实）。

### 6.4 TTS 播报

```
DanmakuWebSocket 信号
  → TtsManager::on_*_received
  → 过滤（事件类型 / 进房范围）→ 合并（可选）→ 入有界队列
  → process_queue()（串行）
      → TtsCleaner 构造播报文本
      → AzureTtsBackend::synthesize()  # SSML → REST → PCM 流
      → 路由矩阵决定目标通道
          ├── PcmAudioSink::play()      # 通道 A
          └── ObsAudioSourceSink::push()# 通道 B（OBS 混音器）
```

队列有界；TTS 失败只记录错误并继续，不回压弹幕主流程（故障隔离）。

## 7. 配置与持久化

- 路径：`ConfigManager::config_dir()`，默认 `~/.config/bilibili-live-obs/`。
- 文件：`config.json`（账号缓存 + TTS + 弹幕配置）、`.cookie_key`（本地密钥）。
- 敏感字段（AccessKey Secret、Azure Key、cookie 等）经 PBKDF2 派生密钥 + AES 加密后落盘。
- 设置变更通常即时 `save()`；OBS 退出时再保存一次作为兜底。

## 8. 测试架构

测试独立于 OBS 运行时：`tests/stubs/` 提供 `obs-module.h`、`util/platform.h` 等最小桩，`tests/support/` 提供假 QNAM/QNetworkReply 与本地 WebSocket 服务端。

覆盖重点：

- `test_open_live_client`：签名、请求体、响应解析
- `test_danmaku_ws_lifecycle`：连接状态机、手动关闭语义
- `test_danmaku_ws_failover`：集群链接切换、冷却与退避
- `test_auth_service`：账户字段防御式解析
- `test_tts_audio_routing`：路由矩阵与 OBS 音频源泵送

运行方式见 [`testing.md`](testing.md)。

## 9. 已知约束与技术债

| 项 | 说明 | 去向 |
|----|------|------|
| `BilibiliApi` 同步阻塞 | UI 线程调用期间最长阻塞 10s（仅登录/刷新/开播等显式操作路径） | 后续可迁移到 QNAM 或线程池，需评估改动面 |
| 官方协议无公开稳定性承诺 | 7001 冷却语义、鉴权失败细节均未在官方文档证实 | 见 ADR-006 / ADR-007 的假设与回退策略 |
| `end_app` 只能 best-effort | OBS 异常退出时服务端可能残留场次，需等待约 1 分钟 | 已在 UI 提示与退避中体现 |
| 停靠面板按职责分文件 | `bili-dock.cpp` 保留协调入口，布局/账户/推流实现分置于 `bili-dock-*.cpp` | 新增面板功能优先下沉到服务层或独立组件，避免单文件继续膨胀 |
| 无 UI 自动化测试 | 现有测试聚焦协议、状态机与音频路由 | 见 `testing.md` 的覆盖边界说明 |
