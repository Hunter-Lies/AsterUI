# Configuration

[Chinese](../configuration.md) | [English](configuration.md)

Configuration file location:

```text
<Game folder>/AsterUI/AsterUI.json
```

Missing file or missing keys fall back to defaults. Changes take effect after a
game restart. The effective configuration is written to `AsterUI/AsterUI.log`
on startup (`config: maxFps=...`).

## Default configuration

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

## Options

| Key | Type | Default | Description |
| --- | --- | --- | --- |
| `maxFps` | number 1-240 | `60` (recommended `240`) | Upper bound for CEF compositing rate. UI frames are driven by the game Present and never exceed the game frame rate. |
| `uiGpu` | boolean | `false` (recommended `true`) | Enable CEF GPU compositing. When off, every page uses software frames. |
| `sharedTexture` | boolean | `true` | With `uiGpu` on, prefer GPU shared-texture rendering; failures fall back to software frames automatically. |
| `presentHook` | `"self"` / `"shv"` | `"self"` | `"self"` installs AsterUI's own Present hook; `"shv"` uses the ScriptHookV present callback (compatibility mode). |
| `maxBrowsers` | number 1-8 | `8` | Maximum number of live pages. |
| `latencyProbe` | boolean | `false` | Log a latency / frame-rate summary (`latency: ...`) every 2 seconds for profiling. |
| `latencyPage` | boolean | `false` | Automatically open `ui/latency-test/index.html` after startup. |
| `latencyPageSeconds` | number 5-3600 | `90` | Seconds before the test page closes automatically (only with `latencyPage`). |

## Notes

- Keep the `AsterUI/` folder intact, including `AsterUI.Host.exe`, `libcef.dll`
  and the other CEF runtime files, and the `ui/` page directory.
- Raising `maxFps` cannot make the UI faster than the game: when the game
  hitches, UI updates pause with the game Present as well.
- Coexistence with ReShade installed as a `d3d12.dll` proxy is verified on GTA V
  Legacy. If another overlay conflicts with the self-installed hook, try
  `"presentHook": "shv"`.
- When using LSPDFR, set `Networking.DisableDiscordRichPresence = true` in
  `lspdfr/lspdfr.ini`.
