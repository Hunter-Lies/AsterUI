# UI 架构与范围

[中文](architecture.md) | [English](en/architecture.md)

目标平台：**Grand Theft Auto V PC 传承版（Legacy），Windows，单机剧情模式**，不支持增强版。

## 运行架构

```text
GTA5.exe（游戏进程）
 ├─ ScriptHookV（脚本钩子；可选兼容模式下的 Present 回调）
 └─ AsterUI.asi（进程内界面引擎）
      ├─ 内嵌 CEF 浏览器进程（无边框窗口 + 外部 BeginFrame）
      ├─ 自建 Present 钩子（DXGI 交换链）
      ├─ GPU 共享纹理桥（私有 D3D11 设备 + KEYEDMUTEX 共享纹理）
      ├─ 软件帧回退（FrameStore → 动态纹理上传）
      └─ 输入路由（游戏窗口 WndProc）

AsterUI.Host.exe（CEF 子进程：renderer / gpu-process / utility）
```

- `AsterUI.asi` 在游戏进程内初始化 CEF 并运行消息循环，页面渲染结果直接绘制到游戏交换链的 backbuffer。
- `AsterUI.Host.exe` 只是 CEF 的渲染 / GPU / 辅助子进程入口，必须和 `libcef.dll` 一起保存在 `AsterUI/` 目录中。
- 页面和插件之间只传 JSON：页面通过 `window.asterui` 收发事件，插件通过 C API 创建页面并处理业务逻辑。

## 渲染流程

### GPU 共享纹理路径（默认）

1. 游戏每帧调用 Present 时，AsterUI 驱动 CEF 的外部 BeginFrame（按 `maxFps` 节流，最高 240）。
2. CEF 的 GPU 子进程完成合成，通过 `OnAcceleratedPaint` 给出共享纹理句柄。
3. AsterUI 在私有 D3D11 设备（创建在游戏同一显卡适配器上）打开该纹理，拷贝到带头锁（keyed mutex）的共享纹理。
4. 游戏设备的 Present 钩子里打开共享纹理、加锁并采样绘制到游戏 backbuffer，然后恢复游戏原有的 D3D 状态。

界面帧率跟随游戏 Present 节奏；界面点击到画面显示的平均延迟约 14-16ms。

### 软件帧回退路径

当 `uiGpu` 关闭，或共享纹理不可用（超过 4 秒没有加速帧、纹理打开失败等）时，该页面自动重建为软件帧模式：CEF 在 `OnPaint` 中给出像素，写入进程内 `FrameStore`，再由游戏设备上传到动态纹理并绘制。界面不会消失。

## 钩子与回退

- 默认使用自建的 DXGI 交换链 vtable Present/Present1 钩子，不依赖 ScriptHookV 的绘制回调。
- 配置 `"presentHook": "shv"`，或自建钩子安装失败时，自动改用 ScriptHookV 的 present 回调触发绘制。
- 只处理游戏自己的交换链：忽略 Rockstar 辅助临时窗口（`RGSCD3D*_TEMPWINDOW` / `TEMPWINDOW`）以及隐藏的辅助窗口，输入钩子同样只绑定游戏窗口。

## 多显卡与兼容性

- 渲染设备取自游戏交换链，私有桥接设备建在同一适配器上，跨设备共享纹理只在同一显卡内交换。
- 若 CEF 的 GPU 进程运行在另一块显卡（部分混合显卡笔记本），共享纹理打不开时页面会自动回退到软件帧模式。
- 启动时创建哑交换链用于获取 DXGI vtable，按硬件 11.1 → 11.0 → 软件 WARP 的顺序回退；日志会记录选中的显卡与特性级别。
- 已知兼容性：LSPDFR 的 Discord 状态显示在进程内 CEF 下会导致初始化崩溃，需要在 `lspdfr/lspdfr.ini` 中设置 `Networking.DisableDiscordRichPresence = true`。

## 插件负责

- 什么时候打开页面
- 热键
- 页面尺寸、焦点、层级
- 事件对应的游戏功能
- 数据持久化

本文所说的“插件”指加载 AsterUI 页面、接收页面事件并调用游戏功能的 ASI/RPH 插件。

## 页面模型

- 每个页面是独立的浏览器 surface。
- 页面收到分配好的尺寸，并随 `SetVisible` / `SetFocus` / `SetLayer` / `SetOpacity` 更新状态。
- `asterui:ready` 触发后桥接可用。
- 页面和插件之间只传 JSON。
- 页面从 `AsterUI/ui` 加载，生产页面应只使用本地相对路径资源。
