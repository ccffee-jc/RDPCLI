# HelloAGENTS 知识库索引

## 项目

- 名称：`RDP Control Center`
- 类型：跨平台 RDP 远程控制桌面应用
- 当前阶段：方案设计完成，等待进入开发实施

## 入口文档

- 项目上下文：`helloagents/context.md`
- 变更记录：`helloagents/CHANGELOG.md`
- 模块索引：`helloagents/modules/_index.md`

## 当前方案包

- `helloagents/plan/202603081800_rdp-control-foundation/`

## 设计摘要

- 采用 `FreeRDP 3.x` 作为底层协议引擎
- 采用 `Qt 6` 作为跨平台 GUI 外壳
- 采用“核心库 + 本地守护进程 + CLI + GUI”分层架构
- 第一阶段聚焦截图、输入控制、录屏链路打通
