# 模块：core-engine

## 职责

- 管理 RDP 连接生命周期
- 接收并缓存远端桌面帧
- 下发键盘、鼠标输入事件
- 为截图和录屏提供统一帧源
- 在不同运行环境下选择合适的会话后端

## 当前子组件

- `SessionConfig`
- `Session`
- `SessionBackend`
- `FakeSessionBackend`
- `FreeRdpSessionBackend`
- `XFreeRdpProcessSessionBackend`
- `FrameInfo` / `SessionSnapshot` / `SessionEvent`

## 核心约束

- 底层会话只能由单一后端实例持有
- 慢速抓帧与共享状态更新必须解耦，避免阻塞守护进程控制面
- GUI、CLI、守护进程都只能通过线程安全的 `Session` 接口访问会话

## 当前实现进度

- 已建立 `SessionConfig`、`Result`、`SessionCapabilities`、`FrameInfo`、`Session` 等核心模型
- 已建立 `SessionBackend` 抽象与多后端选择机制
- 已提供 `FakeSessionBackend` 作为开发/测试兜底后端
- 已提供可选编译的 `FreeRdpSessionBackend`
  - 已接入连接、`freerdp_check_fds()`、GDI 主缓冲抓帧、键盘和鼠标事件发送骨架
  - 当前对部分目标主机仍有协议激活阶段兼容问题
- 已提供 `XFreeRdpProcessSessionBackend`
  - 基于 `Xvfb + xfreerdp + XTest + ffmpeg`
  - 已验证截图、键鼠输入与录屏
  - 已验证可在真实主机上完成桌面登录
- 已实现 `open()`、`close()`、`captureFrame()`、`sendKey()`、`sendPointer()`、`startRecording()`、`stopRecording()`、`snapshot()`、`consumeEvents()`
- 已修复后台帧循环锁竞争问题，避免慢速抓帧阻塞控制命令

## 当前已知限制

- `input text` 尚未升格为核心接口
- 嵌入式 `FreeRdpSessionBackend` 仍需继续补齐协议兼容性与像素格式细节
- 连续视频流预览尚未接入，当前仍以周期截图刷新为主
