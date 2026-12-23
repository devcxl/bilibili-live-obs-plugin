# B站直播工具 — OBS 插件

![](docs/img/bilibili-live-obs-demo.png)

C++ 原生 OBS 插件，提供 B站直播控制面板：扫码登录、标题/分区设置、一键开播/停播、OBS 推流自动配置（支持主/备用线路切换）、实时弹幕显示，以及基于 Azure 语音服务的弹幕语音播报（双通道音频分流）。

## 安装

### DEB (Ubuntu/Debian)

从 [Releases](https://github.com/devcxl/bilibili-live-obs-plugin/releases) 下载 `.deb` 包：

```bash
sudo dpkg -i bilibili-live-obs_*.deb
```

### 从旧版本升级（包名与安装路径已变更）

旧版本使用 `bili-live-obs` / `libbili-live-obs.so` / `/usr/share/obs/obs-plugins/bili-live-obs`，
必须先卸载，否则会与新版插件同时加载并冲突：

```bash
# dpkg -r 会移除包内文件（/usr/lib/<multiarch>/obs-plugins/libbili-live-obs.so）
sudo dpkg -r bili-live-obs
# 若曾手动拷贝过插件或数据目录，一并清理
sudo rm -f /usr/lib/obs-plugins/libbili-live-obs.so
sudo rm -rf /usr/share/obs/obs-plugins/bili-live-obs
```

> 另：加密 salt 已变更，升级后需重新扫码登录。
>
> TTS 双通道：升级后若启用「OBS 混音推流源」，请关闭桌面音频捕获或本机通道，避免直播间重复出声（详见 `docs/user-guide.md` 6.4）。

### 从源码编译

```bash
# 依赖（OBS 30+ / Qt6）
sudo apt install cmake ninja-build g++ pkg-config \
  libobs-dev libobs-frontend-api-dev \
  qt6-base-dev qt6-websockets-dev qt6-multimedia-dev \
  libcurl4-openssl-dev libqrencode-dev libssl-dev libbrotli-dev

# 编译
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build

# 安装
sudo cp build/libbilibili-live-obs.so /usr/lib/obs-plugins/
```

## 使用

1. 重启 OBS
2. 菜单 **停靠窗口 → B站直播工具**
3. **扫码登录** — 点击按钮，用 B站客户端扫码确认
4. **配置直播** — 填写标题，选择分区
5. **开播** — 点击「开始直播」，插件自动配置 OBS 推流服务并开始推流（支持主/备用线路切换）
6. **停播** — 点击「停止直播」，结束 B站直播、停止 OBS 串流并恢复原推流配置

> OBS 的「停止串流」不会结束 B站直播，需在面板中操作。

## 账号说明

- 插件**仅支持单账号**：同一时间只有一个登录态，不支持多账号切换
- 登录后右上角显示退出按钮，点击清除登录态

## 弹幕与语音播报（可选）

这两项功能需要分别申请第三方凭据；所有凭据仅保存在本地配置文件（敏感字段加密），不会上传到第三方服务器：

- **实时弹幕**：需要 B站直播开放平台（Open Live）的项目 App ID、AccessKey ID、AccessKey Secret 与主播身份码
- **弹幕语音播报**：需要 Azure 语音服务（Speech）的 Key（提供免费层）

完整申请流程、配置步骤与常见问题见 **[新用户使用指南](docs/user-guide.md)**：

- [实时弹幕：凭据申请与配置](docs/user-guide.md#5-实时弹幕需申请开放平台凭据)
- [语音播报：Azure 申请与双通道配置](docs/user-guide.md#6-弹幕语音播报-tts需申请-azure-密钥)

## 项目结构

```
├── CMakeLists.txt            # 构建系统
├── src/
│   ├── plugin-main.cpp       # OBS 入口与服务装配
│   ├── bili-dock.*           # 停靠面板 UI（布局/账户/推流按文件拆分）
│   ├── danmaku-display.*     # 弹幕展示组件
│   ├── auth-service.*        # 登录/用户/直播服务
│   ├── bilibili-api.*        # B站 Web API 客户端
│   ├── config-manager.*      # 配置持久化 + 加密
│   ├── danmaku-ws.*          # 弹幕长连客户端
│   ├── danmaku/              # 开放平台协议（签名/编解码/解析）
│   └── tts/                  # 语音播报（Azure 后端 + 双通道音频）
├── tests/                    # Qt Test 单元/集成测试
├── tools/tts-poc/            # TTS 可行性原型
├── docs/                     # 用户指南、ADR、方案、调研
├── data/                     # locale 等运行时数据
└── .github/workflows/        # CI 自动构建 + Release
```

## 文档

- [文档索引](docs/README.md)
- [新用户使用指南](docs/user-guide.md)
- [架构总览](docs/dev/architecture.md)
- [包依赖图与分层约束](docs/dev/package-dependencies.md)
- [测试指南](docs/dev/testing.md)
- [ADR（架构决策记录）](docs/adr/)