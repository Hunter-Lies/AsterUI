# Changelog

[中文](../changelog.md) | [English](changelog.md)

## 1.2.2 — Software-frame fallback fix

### Fixed

- Fixed a software-frame fallback race where the old browser's close notification arrived before the replacement browser finished creating and erased the rebuilt browser state; subsequent `state`/`event` commands were rejected and the HUD was invisible (seen on Intel Arc when shared-texture creation failed).
- Shared copy texture creation failures now log the HRESULT, size and DXGI format.

## 1.2.1 — ScriptHookV Present callback

### Fixed

- Drawing is now always driven by the ScriptHookV present callback. Removed the self-installed DXGI swap-chain Present/Present1 hook; it no longer creates a dummy swap chain or patches the DXGI vtable, fixing startup crashes with ReShade 6.8 (`d3d12.dll` proxy) + QuantV.
- `presentHook` now defaults to `"shv"`; in-process CEF and GPU shared-texture rendering are unchanged.

## 1.2.0 — In-process engine and GPU shared-texture rendering

### New

- The UI engine now runs inside the game process (embedded CEF browser process) instead of a separate Host UI process.
- `AsterUI.Host.exe` is now only the CEF subprocess entry (renderer / gpu-process / utility) and must stay in `AsterUI/` with `libcef.dll`.
- Added GPU shared-texture rendering: CEF accelerated frames are drawn directly onto the game back buffer through a shared texture, with no per-frame CPU pixel copy.
- Added a self-installed DXGI swap-chain Present / Present1 hook; the ScriptHookV present callback remains as a compatibility mode (`presentHook: "shv"`).
- Input is posted to pages directly from the game message loop; rapid clicks are no longer dropped.
- Added latency diagnostics: `latencyProbe`, `latencyPage`, `latencyPageSeconds` (off by default).
- Added a Configuration documentation page.

### Performance

- Average click-to-pixel latency drops from about 18-26 ms to about 14-16 ms.
- UI frames are driven by the game Present and follow the game frame rate, up to 240 FPS.
- Shared textures are reopened only when the handle changes; the keyed-mutex wait is 5 ms.

### Fixes

- Fixed the second click being ignored when pressing again right after releasing (double-click messages are treated as a normal press).
- Fixed the UI slowing down and dropping frames after repeated clicks.
- Fixed closed pages not telling CEF to close the browser.
- Fixed the latency probe's `paint->present` growing without bound while CEF is idle or the game is minimized.

### Compatibility

- Multi-GPU / hybrid laptop hardening: auxiliary Rockstar helper swap chains and hidden helper windows are ignored; only the game window is used.
- Dummy swap-chain creation falls back hardware 11.1 -> 11.0 -> WARP; the bridge device is created on the game adapter with an 11.1 -> 11.0 retry.
- Shared-texture open failures retry and then fall back to software frames automatically, so the UI never goes blank.
- Startup logs record the active adapter name and D3D feature level for multi-GPU diagnostics.
- Verified alongside ReShade 6.8 installed as a `d3d12.dll` proxy on GTA V Legacy.
- The C ABI v1 is unchanged.

### Known issues

- With LSPDFR, its Discord rich presence crashes during startup under the in-process engine. Set `Networking.DisableDiscordRichPresence = true` in `lspdfr/lspdfr.ini`.

## 1.1.9 — D3D shader compatibility

- Automatic Shader Model 4.0 fallback when the game D3D11 device cannot create Shader Model 5.0 pipelines.
- Added D3D feature-level, shader compilation, and shader creation diagnostics to the AsterUI log.

## 1.1.8 — Demo and documentation refresh

- Reworked and documented the bilingual F5 demo console.
- Documented fullscreen support without requiring windowed mode.
- Unified public terminology and added player, vehicle, teleport, world, and architecture reference pages.

## 1.1.7 — Public engineering baseline

- Public C ABI v1 headers and header-only C++ wrapper.
- TypeScript declarations and a browser preview mock.
- Package-local request filtering and opt-in loopback HMR for local tooling (removed in 1.2.0 with the in-process engine).
- Environment-driven CMake, dependency lock metadata, and CEF bootstrap verification.
- Public examples and the F5 demo plugin ASI.
