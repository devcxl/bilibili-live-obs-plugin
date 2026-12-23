# 测试指南

本仓库的测试是 **Qt Test 单元/集成测试**，通过 `tests/stubs/` 把插件从 OBS 运行时剥离，因此测试可以直接在 CI 或本地机器上运行，不需要启动 OBS。

## 1. 前置依赖

测试与插件共用同一套构建依赖（`libobs-dev` 用于主工程配置阶段），额外需要 Qt Test 组件：

```bash
sudo apt install cmake ninja-build g++ pkg-config \
  libobs-dev libobs-frontend-api-dev \
  qt6-base-dev qt6-websockets-dev qt6-multimedia-dev \
  libcurl4-openssl-dev libqrencode-dev libssl-dev libbrotli-dev
```

`qt6-base-dev` 已包含 `Qt6::Test`。

## 2. 构建与运行

```bash
# 配置（CTest 默认开启 BUILD_TESTING）
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug

# 编译插件 + 测试
cmake --build build

# 运行全部测试
ctest --test-dir build --output-on-failure
```

常用变体：

```bash
# 只跑某个测试
ctest --test-dir build -R test_open_live_client --output-on-failure

# 查看测试输出
ctest --test-dir build -R test_danmaku_ws_failover -V

# 关闭测试目标（仅构建插件）
cmake -B build -G Ninja -DBUILD_TESTING=OFF
```

测试可执行文件位于 `build/tests/`，也可以直接运行，例如 `./build/tests/test_open_live_client`。

## 3. 测试清单

| 测试 | 覆盖内容 |
|------|----------|
| `test_open_live_client` | `start_app` / 心跳 / `end_app` 的请求结构（URL、header、body、签名）；响应解析的成功/错误/畸形分支 |
| `test_auth_service` | `UserService::save_user_data` 对 B 站接口字段类型漂移的防御式解析（字符串型 `next_exp`、浮点 `money`、非数字字符串回退） |
| `test_danmaku_ws_lifecycle` | 连接状态机（Closed/Connecting/Connected）、鉴权、心跳、手动关闭后不重连、`start_app` 7001 冷却、析构安全 |
| `test_danmaku_ws_failover` | 多集群 `wss_link` 轮换、单链接冷却、指数退避、显式鉴权拒绝、心跳独立性、握手超时 |
| `test_tts_audio_routing` | 路由矩阵默认值、全局通道开关、配置向后兼容（调用真实 `ConfigManager::parse_tts_routing`）、OBS 音频源注册表生命周期 |
| `package_layering` | 通过 `tools/check-package-layering.py` 校验 `src/` 包归属完整、include 可解析、跨包依赖严格向下（见 [`package-dependencies.md`](package-dependencies.md)） |

### 覆盖边界

这些测试**刻意不覆盖**：

- Qt Widgets 布局与交互（需要 OBS 宿主与真实 GUI），包括 TTS 设置对话框的试听回滚行为
- `QAudioSink` 的真实设备状态（设备缺失、热拔、重建 sink）依赖宿主音频环境，由手动验证覆盖
- `BilibiliApi` 的 libcurl 请求（需要真实网络或完整 curl mock）
- Azure 真实合成音质与延迟（属于外部服务，见 `tools/tts-poc` 的实测数据）

新增协议逻辑时，应优先把纯函数（解析、签名、状态迁移）留在可测试的模块中。

## 4. 测试设施

```
tests/
├── stubs/
│   ├── obs-module.h          # 最小 OBS 日志/源注册桩
│   └── util/platform.h       # 平台兼容桩
├── support/
│   ├── fake_network_access_manager.{h,cpp}  # 记录请求、返回预置响应
│   ├── fake_network_reply.{h,cpp}           # 可控 finished/error/readyRead
│   └── local_ws_server.{h,cpp}              # 本地 WebSocket 服务端（生命周期/故障切换）
├── test_*.cpp
└── CMakeLists.txt
```

关键用法：

- `FakeNetworkAccessManager` 注入给 `DanmakuWebSocket::set_network_access_manager()`，可断言请求数量、URL、body、header。
- `LocalWsServer` 模拟官方长连，可主动断开以触发重连路径。
- `tests/stubs/obs-module.h` 只提供被测试代码引用到的符号，不追求完整 OBS API。

## 5. 新增测试的步骤

1. 在 `tests/` 新建 `test_<主题>.cpp`，使用 `QTEST_MAIN` 或 `QTEST_GUILESS_MAIN`。
2. 按被测对象选择注册方式：
   - **弹幕/协议/配置相关**：在 `tests/CMakeLists.txt` 中调用 `add_danmaku_test(test_<主题>)`，会复用 `DANMAKU_CORE_SOURCES`（codec/parser/open-live-client/danmaku-ws/config-manager）。
   - **TTS/音频相关**：参照 `test_tts_audio_routing`，单独 `add_executable` 并显式列出源文件与链接库。
3. 使用 `QVERIFY` / `QCOMPARE` 断言；异步路径用 `QSignalSpy` + `QTRY_VERIFY`，避免 `sleep`。
4. 运行确认：

```bash
cmake --build build --target test_<主题>
ctest --test-dir build -R test_<主题> --output-on-failure
```

## 6. CI 中的位置

当前 `.github/workflows/release.yml` 只在打 tag 时构建 DEB，不运行测试。若要让 CI 校验测试，需要新增一个在 push/PR 上执行 `cmake --build build && ctest` 的 workflow（见文档索引中的待补项）。
