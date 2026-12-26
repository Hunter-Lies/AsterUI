# AsterUI UI 故障排查

[中文](troubleshooting.md) | [English](en/troubleshooting.md)

## 没有 `window.asterui`

等待桥接就绪：

```js
window.addEventListener("asterui:ready", () => {
  console.log(window.asterui);
});
```

初始 HTML 解析期间不能直接调用桥接对象。

## Chrome 可打开，游戏内空白或不显示

- 检查资源是否全部使用相对路径。
- 入口必须是 `index.html`，页面必须在 `AsterUI/ui` 下。
- 页面 URL 使用相对路径（如 `ui/my-ui/index.html`）或 `file:///` 地址；不支持 localhost 页面。
- 删除 CDN、远程字体、远程图片和外部 `fetch`。
- 确认 `AsterUI/` 目录完整：`AsterUI.Host.exe`、`libcef.dll`、`resources.pak`、`locales/` 等缺一不可。
- 查看 `AsterUI/AsterUI.log`：
  - 正常启动应包含 `present hook installed`（或 `config: presentHook=shv`）、`input hook installed`、`shader pipeline ready`；
  - 出现 `browser N requested (shared-texture): ...` 表示页面已开始创建。

## 界面显示或性能问题

- 日志出现 `switching to software rendering`：共享纹理不可用，已自动回退软件帧模式，界面仍会显示（常见于 CEF 与游戏不在同一块显卡的混合显卡笔记本，或驱动不支持跨设备共享）。
- 日志出现 `self present hook unavailable`：自建钩子安装失败，已自动改用 ScriptHookV present 回调；也可主动在 `AsterUI.json` 中设置 `"presentHook": "shv"`。
- 日志出现 `no accelerated paint frame after 4 s`：页面 4 秒内没有收到 GPU 加速帧，已回退软件帧模式。
- 页面刷新跟随游戏 Present：游戏卡顿时界面也会暂停，这是正常现象。
- 需要量化延迟时，开启 `latencyProbe` 查看每 2 秒的统计日志，详见[配置说明](/configuration)。
- 多显卡用户可在启动日志中确认实际使用的显卡：`renderer: game device adapter='...'`。

## 启动卡住或闪退（LSPDFR）

使用 LSPDFR 时，其 Discord 状态显示（Rich Presence）与进程内 CEF 同时运行会在启动阶段崩溃，表现为加载界面卡住或闪退。在 `lspdfr/lspdfr.ini` 中设置：

```ini
Networking.DisableDiscordRichPresence = true
```

只关闭 Discord 中的“正在玩 LSPDFR”状态，不影响 LSPDFR 其它功能。

## 页面收不到状态

- 在 `asterui:ready` 后发送请求事件。
- 请求和响应事件名必须完全一致。
- 数据必须可以 JSON 序列化。
- 响应由插件决定，AsterUI 只负责传递。

## 布局或输入问题

- 使用插件实际提供的尺寸测试。
- 控件必须位于视口内。
- 提供 hover、focus、active、disabled 状态。
- 快速连续点击已按普通按下处理，不会丢失第二次点击。
- 不要假设只有鼠标输入。
