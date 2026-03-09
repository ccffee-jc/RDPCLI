# 架构概览

## 分层

- `libs/rdp-core/`：协议与会话核心
- `apps/rdpcd/`：本地守护进程，统一持有活动会话
- `apps/rdpctl/`：命令行控制端
- `apps/rdp-studio/`：桌面 GUI
- `tests/`：核心行为与接口测试

## 首轮开发目标

当前提交聚焦工程骨架与最小接口，不直接依赖本机必须已安装 `Qt6` 或 `FreeRDP`，方便先完成结构搭建与接口稳定。

## 会话流

1. `rdpctl` 或 `rdp-studio` 发起控制动作
2. 请求进入 `rdpcd`
3. `rdpcd` 调用 `rdp-core`
4. `rdp-core` 在后续版本中接入 `FreeRDP`
5. 帧数据与状态反馈回 GUI/CLI

## 录屏流

1. `rdp-core` 持有当前帧缓冲
2. 录屏模块订阅帧更新
3. 编码桥接输出视频文件
4. `rdpcd` 返回任务状态给 CLI/GUI
