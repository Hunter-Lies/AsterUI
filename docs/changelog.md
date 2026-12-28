# 更新日志

[中文](changelog.md) | [English](en/changelog.md)

## 1.2.2 — 软件帧回退修复

### 修复

- 修复软件帧回退竞态：旧浏览器关闭通知先于替换浏览器创建到达时，会误删重建中的浏览器状态，导致后续 `state/event` 命令被拒绝、HUD 不显示（Intel Arc 上共享纹理创建失败时触发）。
- 共享纹理创建失败日志补充 HRESULT、尺寸与 DXGI 格式。

## 1.2.1 — ScriptHookV Present 回调

### 修复

- 绘制改为固定由 ScriptHookV 的 present 回调驱动，移除自建 DXGI 交换链 Present/Present1 钩子；不再创建哑交换链或改写 DXGI vtable，修复与 ReShade 6.8（`d3d12.dll` 代理）+ QuantV 的启动崩溃。
- `presentHook` 默认值改为 `"shv"`；进程内 CEF 与 GPU 共享纹理渲染保持不变。

## 1.2.0 — 进程内引擎与 GPU 共享纹理渲染

### 新特性

- 界面引擎改为运行在游戏进程内（内嵌 CEF 浏览器进程），不再使用独立的 Host UI 进程。
- `AsterUI.Host.exe` 改为 CEF 子进程入口（renderer / gpu-process / utility），需与 `libcef.dll` 一起保留在 `AsterUI/`。
- 新增 GPU 共享纹理渲染：CEF 的加速画面通过共享纹理直接绘制到游戏 backbuffer，省去每帧 CPU 像素拷贝。
- 新增自建 DXGI 交换链 Present / Present1 钩子；保留 ScriptHookV present 回调作为兼容模式（`presentHook: "shv"`）。
- 输入在游戏消息循环内直接转发给页面；快速连续点击不再丢失。
- 新增延迟诊断开关：`latencyProbe`、`latencyPage`、`latencyPageSeconds`（默认关闭）。
- 新增「配置说明」文档页。

### 性能

- 界面点击到画面显示的平均延迟由约 18-26ms 降至约 14-16ms。
- 界面刷新由游戏 Present 驱动，跟随游戏画面，最高 240 FPS。
- 共享纹理按句柄缓存，仅在句柄变化时重新打开；关键锁等待调整为 5ms。

### 修复

- 修复按住松开后立即再点时第二次点击无响应的问题（双击消息按普通按下处理）。
- 修复连续点击后界面越来越慢、掉帧卡顿的问题。
- 修复关闭页面后未及时通知 CEF 关闭浏览器的问题。
- 修复 CEF 空闲或游戏最小化时延迟统计 `paint->present` 持续增长的问题。

### 兼容性

- 多显卡 / 混合显卡笔记本加固：忽略 Rockstar 辅助临时窗口交换链与隐藏辅助窗口，只处理游戏窗口。
- 哑交换链按 硬件 11.1 → 11.0 → 软件 WARP 顺序回退；桥接设备创建在游戏适配器上，支持 11.1 → 11.0 重试。
- 共享纹理打开失败时重试并自动回退到软件帧模式，界面不会消失。
- 启动日志记录选中的显卡名称与 D3D 特性级别，便于排查多显卡问题。
- 已与以 `d3d12.dll` 代理方式安装的 ReShade 6.8 在 GTA V 传承版上验证共存。
- C ABI v1 保持不变。

### 已知问题

- 使用 LSPDFR 时，其 Discord 状态显示在进程内 CEF 下会导致启动崩溃。请在 `lspdfr/lspdfr.ini` 中设置 `Networking.DisableDiscordRichPresence = true`。

## 1.1.9 — D3D 着色器兼容

- 游戏 D3D11 设备无法创建 Shader Model 5.0 管线时自动回退到 Shader Model 4.0。
- 日志新增 D3D 特性级别、着色器编译与创建诊断。

## 1.1.8 — 示例与文档更新

- 重做并文档化中英文 F5 Demo 控制台。
- 文档化独占全屏 / 无边框全屏 / 窗口模式支持。
- 统一公开术语，补充玩家、车辆、传送、世界与架构参考页。

## 1.1.7 — 公开工程基线

- 公开 C ABI v1 头文件与 C++ 包装。
- TypeScript 声明与浏览器预览 mock。
- 本包内资源请求过滤与开发用 loopback 热重载（1.2.0 起改为进程内架构，loopback 热重载已移除）。
- 环境变量驱动的 CMake 构建、依赖锁定与 CEF 引导校验。
- 公开示例与 F5 Demo 插件 ASI。
