# Changelog

All notable changes to this project will be documented in this file.

The format is based on Keep a Changelog.

## [0.1.0] - 2026-03-08

### Added
- **[project-bootstrap]**: 初始化 `RDP Control Center` 项目目录、构建骨架与 HelloAGENTS 知识库
  - 方案：`helloagents/plan/202603081800_rdp-control-foundation/`
- **[engineering-skeleton]**: 新增 `rdp-core`、`rdpcd`、`rdpctl`、`rdp-studio` 和 `tests` 首轮实现
  - 方案：`helloagents/plan/202603081800_rdp-control-foundation/`
- **[native-linux-backend]**: 新增 Linux 真实后端，基于 `Xvfb + xfreerdp + XTest + ffmpeg` 托管真实 RDP 会话
  - 支持截图、键盘/鼠标输入、录屏
  - 运行时默认优先于 `FakeSessionBackend`
- **[backend-selection]**: 新增 `RDPCC_BACKEND` 运行时后端选择能力
  - 支持 `xfreerdp` / `freerdp` / `fake`
- **[real-host-validation]**: 完成授权目标主机的真实联调验证
  - 已验证远程登录页面截图
  - 已验证键鼠输入可完成桌面登录
  - 已验证录屏文件导出

### Changed
- **[git-bootstrap]**: 初始化 Git 仓库准备，补充构建产物与临时录屏目录的忽略规则
- **[session-loop]**: 调整 `Session::runFrameLoop()` 的锁粒度
  - 将慢速抓帧操作移到锁外，避免守护进程查询与抓图被后台帧循环阻塞
- **[daemon-io]**: 修复守护进程 fork 子进程时继承客户端 socket 导致 CLI 卡住的问题
  - 检测依据: 子进程继承 TCP 连接，客户端一直等不到 EOF
- **[gui-status]**: `rdp-studio` 状态展示由 `FreeRDP/Fake` 调整为 `真实后端/模拟后端`
- **[documentation]**: 更新 `README.md` 与知识库，补充当前真实后端架构、使用方式与实机验证结果

### Known Issues
- **[embedded-freerdp]**: 仓库内嵌 `FreeRdpSessionBackend` 在部分目标主机上仍存在协议激活阶段兼容问题
  - 当前 Linux MVP 默认通过 `xfreerdp` 真实后端兜底
