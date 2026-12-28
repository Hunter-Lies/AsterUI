# AsterUI 1.2.2

进程内 CEF 引擎与 GPU 共享纹理渲染；绘制改用 ScriptHookV Present 回调。

## 游戏支持

- 仅支持 GTA V PC 传承版、Windows、单机剧情模式。
- 需要自行安装 ScriptHookV、ASI Loader，并使用 ASI/RPH 插件加载 AsterUI。

## 包含内容

- `AsterUI.asi`（进程内 CEF 界面引擎）与 `AsterUI/` 运行时（含 CEF 子进程入口 `AsterUI.Host.exe`）。
- `AsterUI.Demo.asi` 与中英文切换的 F5 Demo 控制台。
- 玩家操作、车辆控制、路点与地点传送、时间天气控制。
- 支持 GTA V 独占全屏、无边框全屏和窗口模式。
- 稳定 C ABI v1 与 C++ 包装头文件。
- JavaScript 通讯声明、浏览器 mock 和公开示例。
- 默认 `AsterUI.json`（`maxFps` 240、`uiGpu`、`sharedTexture`、`presentHook`、`maxBrowsers` 等，详见文档「配置说明」）。

## 更新日志

- 修复软件帧回退竞态：旧浏览器关闭通知在重建期间误删新浏览器状态，导致 Intel Arc 等共享纹理创建失败的机器上 HUD 不显示、命令被拒绝的问题。
- 共享纹理创建失败日志补充 HRESULT、尺寸与格式信息。
- 界面引擎改为运行在游戏进程内，使用 GPU 共享纹理直接渲染到游戏画面。
- 界面更清晰、操作更跟手；点击到显示的平均延迟由约 18-26ms 降至约 14-16ms。
- 界面刷新跟随游戏画面，最高 240 FPS。
- 绘制固定由 ScriptHookV 的 present 回调驱动，不再安装自建 DXGI Present 钩子，也不再创建哑交换链或改写 DXGI vtable（修复与 ReShade 6.8 `d3d12.dll` + QuantV 的启动崩溃）。
- 修复快速连续点击时第二次点击无响应的问题。
- 修复连续点击后界面越来越慢、掉帧卡顿的问题。
- 修复关闭页面后资源未及时释放的问题。
- 多显卡 / 混合显卡笔记本兼容加固：忽略辅助临时窗口交换链，共享纹理不可用时自动切换软件帧模式，界面不会消失。
- 启动日志记录显卡名称与 D3D 特性级别，便于排查问题。
- 新增延迟诊断开关 `latencyProbe` / `latencyPage` / `latencyPageSeconds`（默认关闭）。
- 当游戏设备无法创建 Shader Model 5.0 时，自动回退到 Shader Model 4.0。

## 已知兼容性

- 使用 LSPDFR 时，请在 `lspdfr/lspdfr.ini` 中设置 `Networking.DisableDiscordRichPresence = true`。
- 已与以 `d3d12.dll` 代理方式安装的 ReShade 6.8 + QuantV 在 GTA V 传承版上验证共存。

## 演示

- 演示图仅用于 GitHub README 展示。
