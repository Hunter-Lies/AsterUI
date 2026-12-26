# AsterUI

[Chinese](README.md) | [English](README.en.md) | [Documentation](https://hunter-lies.github.io/AsterUI/en/)

[![License: MIT](https://img.shields.io/badge/license-MIT-6fae94)](LICENSE)
[![Version](https://img.shields.io/badge/version-1.2.0-6fae94)](CHANGELOG.md)
[![Documentation](https://img.shields.io/badge/docs-GitHub%20Pages-6fae94)](https://hunter-lies.github.io/AsterUI/en/)

<p align="center">
  <img src="assets/demo-console.png" alt="AsterUI Demo Console" width="100%">
</p>

Local HTML/CSS/JavaScript UI runtime for **GTA V Legacy Edition, Story Mode on Windows**. AsterUI owns pages, CEF rendering, input, and the JSON bridge; ASI/RPH plugins handle page launch and game actions.

Since 1.2.0 the engine runs in-process inside the game and draws pages through a GPU shared texture: about 14-16 ms click-to-pixel latency, crisp output, and multi-GPU / hybrid laptop hardening with automatic fallback.

The demo supports exclusive fullscreen, borderless fullscreen, and windowed mode.

## Highlights

- **In-process CEF**: `AsterUI.asi` starts CEF inside the game process; `AsterUI.Host.exe` is only the CEF subprocess entry.
- **GPU shared texture**: CEF frames reach the game's D3D11 device through a shared texture, with automatic software-frame fallback.
- **Self-installed Present hook**: `presentHook: "shv"` remains as a compatibility mode.
- **Low latency**: UI frames follow the game Present (up to 240 FPS); rapid clicks are not dropped.
- **Local first**: pages load relative local assets from `AsterUI/ui`.

## Quick start

1. Put `AsterUI.asi` and the whole `AsterUI/` folder in the game root (ScriptHookV and an ASI loader are required).
2. Copy `examples/hello-overlay` to `AsterUI/ui/my-ui/` with `index.html` as the entry point.
3. Wait for the bridge:

```js
window.addEventListener("asterui:ready", () => {
  window.asterui.on("myui:state", (state) => {
    console.log(state);
  });

  window.asterui.emit("myui:request", {});
});
```

4. Include `sdk/js/mock.js` for browser preview.

## UI model

```text
HTML interaction
  -> window.asterui.emit("myui:action", payload)
  -> game plugin
  -> plugin sends myui:state
  -> window.asterui.on receives JSON
  -> HTML update
```

AsterUI owns page lifecycle, rendering, mouse and keyboard input, and JSON event transport. The plugin owns event semantics, launch policy, hotkeys, and game actions.

## Documentation

- [Getting started](https://hunter-lies.github.io/AsterUI/en/getting-started)
- [Full UI guide](https://hunter-lies.github.io/AsterUI/en/ui-guide)
- [JavaScript bridge](https://hunter-lies.github.io/AsterUI/en/js-api)
- [Configuration](https://hunter-lies.github.io/AsterUI/en/configuration)
- [Preview and debugging](https://hunter-lies.github.io/AsterUI/en/development)
- [Architecture and scope](https://hunter-lies.github.io/AsterUI/en/architecture)
- [Troubleshooting](https://hunter-lies.github.io/AsterUI/en/troubleshooting)
- [Changelog](https://hunter-lies.github.io/AsterUI/en/changelog)

## Examples

- `demo-ui`: player state and actions, vehicle controls, GTA waypoint and destination teleport, time and weather controls, and Chinese/English language switching.
- `hello-overlay`: minimal bridge handshake.
- `interactive-menu`: tabs, switches, pointer input.
- `notification`: event-driven notifications.
- `vite-starter`: browser-side development with Vite.

`AsterUI.Demo.asi` is only a public demo plugin and is not part of the UI authoring guide.

## Contributors

<p align="center">
  <a href="https://github.com/Hunter-Lies/AsterUI/graphs/contributors">
    <img src="https://contrib.rocks/image?repo=Hunter-Lies/AsterUI" alt="AsterUI contributors">
  </a>
</p>

Avatars are generated from merged commits. Maintainer and contributor rules are in [CONTRIBUTORS.en.md](CONTRIBUTORS.en.md).

## Engine maintenance

```powershell
.\scripts\bootstrap.ps1 -ScriptHookVSdk C:\SDK\ScriptHookV
.\scripts\build.ps1
.\scripts\package.ps1
.\scripts\test.ps1
```

Documentation development:

```powershell
npm install
npm run docs:dev
```

## License

MIT. See [LICENSE](LICENSE) and [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).
