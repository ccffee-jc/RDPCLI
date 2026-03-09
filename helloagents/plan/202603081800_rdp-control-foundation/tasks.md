# 任务清单: rdp-control-foundation

目录: `helloagents/plan/202603081800_rdp-control-foundation/`

---

## 任务状态符号说明

| 符号 | 状态 | 说明 |
|------|------|------|
| `[ ]` | pending | 待执行 |
| `[√]` | completed | 已完成 |
| `[X]` | failed | 执行失败 |
| `[-]` | skipped | 已跳过 |
| `[?]` | uncertain | 待确认 |

---

## 执行状态
```yaml
总任务: 16
已完成: 15
完成率: 94%
```

---

## 任务列表

### 1. 工程初始化

- [√] 1.1 在 `CMakeLists.txt` 与 `cmake/` 中建立跨平台构建骨架
- [√] 1.2 创建 `libs/`、`apps/`、`tests/`、`docs/` 基础目录结构

### 2. `rdp-core` 核心库

- [√] 2.1 在 `libs/rdp-core/` 中封装会话配置、连接生命周期与错误模型
- [√] 2.2 在 `libs/rdp-core/` 中接入真实 RDP 后端并维护帧缓冲
- [√] 2.3 在 `libs/rdp-core/` 中实现键盘与鼠标输入分发
- [√] 2.4 在 `libs/rdp-core/` 中实现截图导出能力

### 3. `rdpcd` 守护进程

- [√] 3.1 在 `apps/rdpcd/` 中实现会话注册、打开、关闭接口
- [√] 3.2 在 `apps/rdpcd/` 中实现本地控制 API（会话、截图、输入、录屏）
- [ ] 3.3 在 `apps/rdpcd/` 中实现录屏任务管理与状态查询

### 4. `rdpctl` 命令行

- [√] 4.1 在 `apps/rdpctl/` 中实现 `session open/close` 命令
- [√] 4.2 在 `apps/rdpctl/` 中实现 `capture`、`input`、`record` 命令

### 5. `rdp-studio` 图形界面

- [√] 5.1 在 `apps/rdp-studio/` 中实现连接窗口与会话主界面
- [√] 5.2 在 `apps/rdp-studio/` 中实现远程桌面画面预览与输入转发
- [√] 5.3 在 `apps/rdp-studio/` 中实现截图与录屏控制入口

### 6. 测试与交付

- [√] 6.1 在 `tests/` 中补充核心库、CLI 和守护进程的单元/集成测试
- [√] 6.2 验证构建说明并补充 `README.md` 使用文档

---

## 执行备注

| 任务 | 状态 | 备注 |
|------|------|------|
| 2.2 | 已完成 | 已新增 `XFreeRdpProcessSessionBackend`，并在 Linux 上通过 `Xvfb + xfreerdp + XTest + ffmpeg` 打通真实会话、截图、输入和录屏 |
| 2.2 | 跟踪项 | `FreeRdpSessionBackend` 仍需继续补齐协议阶段兼容性，但已不阻塞当前 MVP 真实能力交付 |
| 3.2 | 已完成 | 已修复子进程继承守护进程 socket 导致 CLI 卡住的问题 |
| 5.2 | 已完成 | GUI 状态已区分“真实后端/模拟后端”，并继续通过守护进程转发键鼠输入 |
| 6.1 | 已完成 | `ctest` 持续通过，包含契约测试、录屏选项测试与会话冒烟测试 |
| 实机联调 | 已完成 | 已在 2026-03-08 对授权主机完成截图、密码页输入、桌面登录与录屏导出验证 |
