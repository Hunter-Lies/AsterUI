# Changelog

## 1.2.2 - Shared-texture fallback fix

- Fixed the software-frame fallback race: when the old browser closed before the replacement browser finished creating, its close notification erased the rebuilt browser from the manager. Subsequent state/event commands were rejected and the HUD stayed invisible (observed on Intel Arc with shared-texture creation failure).
- Shared copy texture creation failures now log the HRESULT, texture size and DXGI format.

## 1.2.1 - ScriptHookV Present callback

- Present is now always driven by the ScriptHookV present callback (`presentHook` defaults to and is fixed at `shv`).
- Removed the self-installed DXGI swap-chain Present/Present1 hook, which created a dummy swap chain and patched the DXGI vtable and crashed with ReShade 6.8's `d3d12.dll` proxy + QuantV.
- In-process CEF and GPU shared-texture rendering are unchanged.

## 1.2.0 - In-process engine and GPU shared-texture rendering

- Moved the CEF browser process into AsterUI.asi (the game process); AsterUI.Host.exe is now only the CEF renderer / GPU / utility subprocess.
- Added GPU shared-texture rendering: CEF accelerated paint is copied on a private D3D11 device (game adapter) into a keyed-mutex texture and drawn directly on the game swap chain.
- Added a self-installed DXGI swap-chain Present / Present1 hook with a ScriptHookV present-callback compatibility mode (`presentHook`: `self` | `shv`).
- Input is posted in-process; `WM_*BUTTONDBLCLK` maps to a normal press so rapid clicks are not dropped.
- Added automatic software-frame fallback when the shared texture is unavailable or cannot be opened on the game device.
- Hardened for multi-GPU and hybrid laptops: auxiliary Rockstar swap-chain filtering, dummy swap-chain fallbacks (hardware 11.1 -> 11.0 -> WARP), bridge device retry (11.1 -> 11.0), adapter and feature-level logging.
- Added optional `latencyProbe` / `latencyPage` / `latencyPageSeconds` diagnostics (off by default).
- Fixed closed pages not calling CloseBrowser, shared-texture handles being reopened every frame, and the latency probe growing while CEF is idle.
- Removed the old Host-process pipe / shared-memory transport and the loopback development allowlist; in-game pages load from `AsterUI/ui` only.
- C ABI v1 unchanged.

## 1.1.9 - D3D shader compatibility

- Added automatic Shader Model 4.0 fallback when the game D3D11 device cannot create Shader Model 5.0 pipelines.
- Added D3D feature-level, shader compilation, and shader creation diagnostics to the AsterUI log.

## 1.1.8 - Demo and documentation refresh

- Reworked and documented the bilingual F5 demo console.
- Documented fullscreen support without requiring windowed mode.
- Added the in-game demo screenshot to the README.
- Unified public terminology around "plugin" and removed obsolete architecture wording.
- Aligned CEF rendering with physical game pixels for a 1:1 shared-frame output.
- Simplified waypoint teleport to resolve ground synchronously and avoid high-altitude fallback.
- Added clearer player, vehicle, teleport, world, and architecture reference pages.

## 1.1.7 - Public engineering baseline

- Added public C ABI v1 headers and a header-only C++ wrapper.
- Added TypeScript declarations and a browser preview mock.
- Added package-local request filtering for all subresources.
- Added opt-in exact-loopback development origins for localhost HMR.
- Replaced machine-specific build assumptions with environment-driven CMake.
- Added dependency lock metadata and CEF bootstrap verification.
- Added generic overlay, menu, notification, and Vite examples.
- Added an installable F5 demo ASI with player actions and waypoint teleport.
- Added open-source governance, security, and SDK documentation.
