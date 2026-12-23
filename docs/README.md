# 文档索引

本仓库的文档按"面向谁、解决什么问题"组织。新增文档时请先确认它属于哪一类，避免 PRD、方案、调研、ADR 混写。

## 我是……

### 第一次使用插件

1. [新用户使用指南](user-guide.md) — 安装、扫码登录、开播/停播
2. [新用户使用指南 · 实时弹幕](user-guide.md#5-实时弹幕需申请开放平台凭据) — 开放平台凭据申请与配置
3. [新用户使用指南 · 弹幕语音播报](user-guide.md#6-弹幕语音播报-tts需申请-azure-密钥) — Azure 密钥申请与双通道配置
4. [新用户使用指南 · 常见问题](user-guide.md#8-常见问题)

### 参与开发

1. [架构总览](dev/architecture.md) — 模块、分层、线程模型、关键数据流
2. [包依赖图与分层约束](dev/package-dependencies.md) — 包级依赖图、层级归属、校验脚本与迭代记录
3. [测试指南](dev/testing.md) — 构建、运行测试、测试设施、新增测试
4. [`CONTEXT.md`](../CONTEXT.md) — 统一语言（领域术语）
5. [ADR 列表](adr/) — 已采纳的关键设计决策
6. [技术方案](dev/specs/) — 已完成特性的落地设计
7. [调研报告](dev/research/) — 协议、选型、缺陷评估的原始依据

### 想了解为什么这样设计

- [ADR-001：弹幕 WebSocket](adr/2026-07-25-danmaku-websocket.md)
- [ADR-002：账号退出与刷新](adr/2026-07-25-account-logout-and-refresh.md)
- [ADR-003：TTS 架构](adr/2026-09-01-danmaku-tts.md)
- [ADR-004：Open Live 协议重构](adr/2026-09-02-open-live-protocol-refactoring.md)
- [ADR-005：移除自动重连](adr/2026-09-13-danmaku-no-auto-reconnect.md)
- [ADR-006：连接状态机](adr/2026-09-13-danmaku-connection-state-machine.md)
- [ADR-007：HTTP 异步与 WSS 集群切换](adr/2026-10-13-danmaku-http-async-and-wss-failover.md)

## 文档分类约定

| 目录 | 用途 | 写作要求 |
|------|------|----------|
| `docs/` | 面向用户与外部读者的文档 | 不假设读者读过源码 |
| `docs/prd/` | 需求（问题、目标、范围、验收标准） | 不写实现细节 |
| `docs/dev/specs/` | 技术方案（架构、接口、数据流、取舍） | 与 PRD 对应；被后续 ADR 取代时在文首标注 |
| `docs/adr/` | 已采纳的架构决策 | 一篇一个决策，含上下文、替代方案、后果 |
| `docs/research/`、`docs/dev/research/` | 调研与评估的原始依据 | 记录日期、来源、结论与置信度 |
| `docs/dev/tasks/` | 任务拆解与执行记录（DAG） | 历史归档，不再更新 |
| `README.md` | 项目门面：安装、使用入口、项目结构 | 保持简短，细节链接到本索引 |

## 维护规则

- **链接可达**：新增文档必须挂到本索引，否则视为不可发现。
- **状态标注**：被取代的文档在文首写明"部分被取代"及取代它的 ADR（参考 `dev/specs/danmaku-display.md`）。
- **不写无上下文 TODO**：待补文档在下方清单中列出原因与范围，而不是在正文里留空。
- **代码与文档同步**：修改用户可见行为（UI 文案、配置项、默认值）时，同步更新 `user-guide.md`。

## 待补文档清单

以下文档尚未编写，按优先级记录：

| 文档 | 动机 | 范围 |
|------|------|------|
| `docs/dev/specs/tts-implementation.md` | TTS 有 14 个源文件与 ADR，缺落地技术方案 | 类职责、队列/合并策略、PCM 泵送、路由矩阵实现、失败处理 |
| `docs/dev/specs/open-live-client.md` | 协议实现细节只散落在头文件注释与 ADR | 签名算法、请求/响应结构、错误码语义、长连包格式 |
| `docs/dev/build-and-release.md` | 构建/打包/发布流程无文档入口 | CMake 选项、CPack/DEB、`install.sh`、CI workflow、版本与 tag 规范 |
| `docs/security.md` | 凭据加密与威胁模型仅在代码中体现 | 存储加密、密钥管理、信任边界、日志脱敏 |
| `docs/prd/` 补齐 | 核心功能无 PRD，仅有"账号退出"一篇 | 扫码登录、开播/停播、弹幕展示、TTS 的目标与验收标准 |
| `CHANGELOG.md` | 发布包无变更记录 | 按版本记录新增/修复/破坏性变更 |
| `CONTRIBUTING.md` | 贡献流程与文档流程散落 | 分支/提交约定、PR 要求、文档写作规范 |
| `LICENSE` | 仓库无法被 GitHub 识别许可证 | 由项目所有者确定许可证类型后添加 |
| `docs/dev/i18n.md` | `data/locale/` 为空目录，无本地化计划 | 支持语言、locale 文件格式、新增语言步骤 |
| `.github/workflows/ci.yml` | 测试未在 CI 中运行 | push/PR 上构建并执行 `ctest` |
