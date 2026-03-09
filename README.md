# RDP Control Center

一个跨平台的 RDP 远程控制项目，提供桌面 GUI 与命令行控制能力，并支持截图、输入控制与录屏。

## 当前状态

- 已完成：工程骨架、核心会话抽象、守护进程、CLI、Qt GUI、基础测试
- 已完成：Linux 真实后端 MVP，可通过官方 `xfreerdp` 进程托管真实 RDP 会话
- 已完成：真实主机联调，已验证截图、鼠标/键盘输入、登录到桌面、录屏导出
- 仍在推进：仓库内嵌 `FreeRdpSessionBackend` 的协议阶段兼容性

## 当前架构

- `libs/rdp-core/`：会话生命周期、帧缓存、输入分发、录屏桥接、后端选择
- `apps/rdpcd/`：本地 TCP 守护进程，统一持有远程会话
- `apps/rdpctl/`：命令行工具，提供 adb 风格控制接口
- `apps/rdp-studio/`：Qt GUI 客户端，支持连接、截图预览、录屏与键鼠转发
- `tests/`：契约测试、录屏选项测试、会话冒烟测试

## 后端策略

当前 `rdp-core` 支持三类后端：

1. `xfreerdp` 真实后端（Linux MVP，默认优先）
   - 通过 `Xvfb + xfreerdp + XTest + ffmpeg` 托管真实会话
   - 支持截图、键盘/鼠标输入、录屏
2. `FreeRdpSessionBackend`
   - 基于 `libfreerdp` 的嵌入式适配层
   - 已接入连接、GDI 抓帧与基础输入接口
   - 当前对部分目标主机仍存在协议激活阶段兼容问题
3. `FakeSessionBackend`
   - 用于无真实依赖或开发测试场景

可通过环境变量强制选择后端：

- `RDPCC_BACKEND=xfreerdp`
- `RDPCC_BACKEND=freerdp`
- `RDPCC_BACKEND=fake`

## 已验证能力

- `session open / close / info`
- `capture` 单帧截图导出
- `input mouse` 鼠标移动与点击
- `input key` 键盘按键发送
- `record start / stop` 录屏文件导出
- `rdp-studio` 预览刷新、状态轮询、键鼠事件转发

## 构建说明

### 依赖

Ubuntu 22.04 已验证依赖：

- `cmake`
- `qt6-base-dev`
- `freerdp2-dev`
- `freerdp2-x11`
- `xvfb`
- `ffmpeg`
- `x11` / `xtst` 开发库

### 构建命令

- 仅构建核心与命令行：`cmake -S . -B build -DBUILD_GUI=OFF`
- 构建 GUI：`cmake -S . -B build -DBUILD_GUI=ON`
- 启用 `FreeRDP` 适配层：`cmake -S . -B build -DBUILD_GUI=ON -DRDP_USE_FREERDP=ON`
- 启用测试：`cmake -S . -B build -DBUILD_GUI=ON -DRDP_USE_FREERDP=ON -DBUILD_TESTING=ON`
- 编译：`cmake --build build -j`
- 测试：`ctest --test-dir build --output-on-failure`

## CLI 示例

- 启动守护进程：`./rdpcd --host 127.0.0.1 --port 4721`
- 守护进程探活：`./rdpctl daemon ping`
- 打开会话：`./rdpctl session open --host 192.168.2.10 --user demo --password '***'`
- 查询会话：`./rdpctl session info --session session-1`
- 单次抓图：`./rdpctl capture --session session-1 --output capture.ppm`
- 发送按键：`./rdpctl input key --session session-1 --code 30`
- 发送鼠标：`./rdpctl input mouse --session session-1 --x 640 --y 360 --button-mask 4096 --action down`
- 开始录屏：`./rdpctl record start --session session-1 --output demo.mp4`
- 停止录屏：`./rdpctl record stop --session session-1`
- 停止守护进程：`./rdpctl daemon stop`

## GUI 进展

- `rdp-studio` 已能打开会话并轮询 `session info`
- 已能触发截图并在预览区显示 `PPM` 图像
- 已能把预览区键盘与鼠标事件转发到守护进程
- 已能触发录屏开始与停止
- 当前预览仍以周期截图刷新为主，尚未接入持续视频流

## 实机联调结果

在 2026-03-08 已对授权目标主机完成真实联调：

- 已成功建立真实 RDP 会话
- `session info` 返回 `uses_native_backend=true`
- 已成功抓取远程登录页面与登录后桌面画面
- 已成功通过鼠标/键盘输入完成桌面登录
- 已成功导出录屏文件

## 当前已知限制

- `input text` 仍是占位命令，尚未实现文本级输入接口
- 嵌入式 `FreeRdpSessionBackend` 仍需继续补齐协议兼容性
- 录屏状态查询与更完整的录屏任务管理仍待补充
