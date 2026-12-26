# UI Architecture and Scope

[中文](../architecture.md) | [English](architecture.md)

Target platform: **Grand Theft Auto V Legacy Edition, Windows PC, Story Mode**.
The Enhanced Edition is not supported.

## Runtime architecture

```text
GTA5.exe (game process)
 ├─ ScriptHookV (optional Present callback in compatibility mode)
 └─ AsterUI.asi (in-process UI engine)
      ├─ embedded CEF browser process (windowless OSR + external BeginFrame)
      ├─ self-installed DXGI swap-chain Present hook
      ├─ GPU shared-texture bridge (private D3D11 device + keyed-mutex texture)
      ├─ software-frame fallback (FrameStore -> dynamic texture upload)
      └─ input routing (game window WndProc)

AsterUI.Host.exe (CEF subprocess: renderer / gpu-process / utility)
```

- `AsterUI.asi` initializes CEF inside the game process and draws pages directly
  onto the game swap chain back buffer.
- `AsterUI.Host.exe` is only the CEF renderer / GPU / utility subprocess entry and
  must stay in `AsterUI/` together with `libcef.dll`.
- Pages and plugins exchange JSON only: pages use `window.asterui`, plugins use
  the C API to create pages and implement game logic.

## Rendering pipeline

### GPU shared-texture path (default)

1. On every game Present, AsterUI drives CEF's external BeginFrame (throttled by
   `maxFps`, up to 240).
2. CEF's GPU subprocess composites the page and delivers a shared texture handle
   through `OnAcceleratedPaint`.
3. AsterUI opens that texture on a private D3D11 device created on the game's
   adapter and copies it into a keyed-mutex shared texture.
4. The Present hook opens the shared texture on the game device, locks it, draws
   it into the game back buffer, and restores the game's D3D state.

UI frames follow the game present cadence. Click-to-pixel latency is roughly
14-16 ms.

### Software fallback path

When `uiGpu` is off, or the shared texture is unavailable (no accelerated frame
for 4 seconds, open failure, and so on), the page is recreated in software mode:
CEF delivers pixels through `OnPaint`, they are stored in the in-process
`FrameStore`, uploaded to a dynamic texture on the game device and drawn. The
UI stays visible.

## Hooks and fallback

- By default AsterUI installs its own DXGI swap-chain vtable Present/Present1
  hook and does not depend on the ScriptHookV present callback.
- With `"presentHook": "shv"`, or when the self-installed hook fails, drawing is
  triggered through the ScriptHookV present callback instead.
- Only the game's own swap chain is handled. Auxiliary Rockstar helper windows
  (`RGSCD3D*_TEMPWINDOW` / `TEMPWINDOW`) and hidden helper windows are ignored;
  the input hook binds to the game window only.

## Multi-GPU and compatibility

- The renderer uses the game's own D3D11 device; the private bridge device is
  created on the same adapter, so shared textures never cross GPUs.
- If CEF's GPU process runs on the other adapter (some hybrid laptops), the
  shared texture cannot be opened and the page falls back to software frames.
- A hidden dummy swap chain is used only to obtain the DXGI vtable, with
  hardware 11.1 -> 11.0 -> WARP fallback; the log records the chosen adapter
  and feature level.
- Known compatibility note: LSPDFR's Discord rich presence crashes during
  startup with the in-process engine. Set
  `Networking.DisableDiscordRichPresence = true` in `lspdfr/lspdfr.ini`.

## What AsterUI does not define

- what a page means
- when a plugin should open it
- which hotkey opens it
- what a native action event does
- how application data is persisted

In this documentation, "plugin" means the ASI/RPH plugin that hosts AsterUI
pages, receives page events, and calls game functions.

## Page model

- Each page is a separate browser surface.
- A plugin chooses its URL, size, visibility, focus, layer, and opacity through
  the C API / C++ wrapper.
- `window.asterui` becomes available before `asterui:ready`.
- Events cross the boundary as JSON.
- Pages are loaded from `AsterUI/ui`; production pages should only use local
  relative assets.
