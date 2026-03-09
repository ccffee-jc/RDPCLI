# 模块：daemon-cli

## 职责

- 通过本地守护进程持有活动会话
- 为 CLI 提供稳定的控制入口
- 暴露截图、输入、录屏等自动化命令

## 当前接口

- `daemon.ping`
- `daemon.stop`
- `session.open`
- `session.close`
- `session.info`
- `frame.capture`
- `input.key`
- `input.text`
- `input.mouse`
- `record.start`
- `record.stop`

## 设计重点

- 命令结果保持机器可读 JSON
- 守护进程负责会话复用，避免 CLI 每次命令都重新建立连接
- 守护进程对子进程资源必须严格隔离，避免 socket/file descriptor 泄漏

## 当前实现进度

- `rdpcd` 已具备参数解析、本地 TCP 监听、会话仓库和请求分发
- `rdpctl` 已通过守护进程发送 `daemon`、`session`、`capture`、`input`、`record` 命令
- 已支持 `session info`，可查询会话状态、帧更新时间、输入统计和真实后端标识
- 已支持 `rdpctl capture` 基于活动会话导出 `PPM` 文件
- 已完成真实主机链路验证：`session open`、`session info`、`capture`、`record start/stop` 正常返回
- 已修复 fork 子进程继承客户端 socket 导致 CLI 调用卡住的问题

## 当前限制

- `input text` 仍为占位命令
- 录屏状态查询与更完整的守护进程生命周期管理仍待补充
