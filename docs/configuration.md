# 配置说明

[中文](configuration.md) | [English](en/configuration.md)

配置文件位置：

```text
<游戏目录>/AsterUI/AsterUI.json
```

文件不存在或某项缺失时使用默认值；修改后重启游戏生效。启动时的实际配置会记录在 `AsterUI/AsterUI.log` 中（`config: maxFps=...`）。

## 默认配置

```json
{
  "maxFps": 240,
  "uiGpu": true,
  "sharedTexture": true,
  "presentHook": "self",
  "maxBrowsers": 8,
  "latencyProbe": false,
  "latencyPage": false,
  "latencyPageSeconds": 120
}
```

## 配置项

| 键 | 类型 | 默认值 | 说明 |
| --- | --- | --- | --- |
| `maxFps` | 数字 1-240 | `60`（推荐 `240`） | CEF 合成帧率上限。界面刷新由游戏 Present 驱动，实际帧率跟随游戏画面且不超过此值。 |
| `uiGpu` | 布尔 | `false`（推荐 `true`） | 是否启用 CEF GPU 合成。关闭后所有页面使用软件帧模式。 |
| `sharedTexture` | 布尔 | `true` | 在 `uiGpu` 开启时优先使用 GPU 共享纹理直通；失败时自动回退软件帧。 |
| `presentHook` | `"self"` / `"shv"` | `"self"` | `"self"` 使用 AsterUI 自建的 Present 钩子；`"shv"` 改用 ScriptHookV 的 present 回调（兼容模式）。 |
| `maxBrowsers` | 数字 1-8 | `8` | 同时存在的页面数量上限。 |
| `latencyProbe` | 布尔 | `false` | 每 2 秒在日志中输出一次延迟/帧率统计（`latency: ...`），用于性能排查。 |
| `latencyPage` | 布尔 | `false` | 启动后自动打开 `ui/latency-test/index.html` 测试页。 |
| `latencyPageSeconds` | 数字 5-3600 | `90` | 测试页自动关闭前的显示秒数（仅 `latencyPage` 开启时生效）。 |

## 注意事项

- `AsterUI/` 目录必须完整保留，包括 `AsterUI.Host.exe`、`libcef.dll` 等 CEF 运行时文件和 `ui/` 页面目录。
- 修改 `maxFps` 不会让界面超过游戏帧率；如果游戏掉帧，界面刷新也会随游戏 Present 一起暂停。
- 与 ReShade（`d3d12.dll` 代理方式）共存已在 GTA V 传承版上验证；如遇其他覆盖层导致自建钩子冲突，可尝试 `"presentHook": "shv"`。
- 使用 LSPDFR 时，请在 `lspdfr/lspdfr.ini` 中设置 `Networking.DisableDiscordRichPresence = true`。
