---
layout: home

hero:
  name: AsterUI
  text: Build game UI with HTML
  tagline: Local HTML/CSS/JavaScript UI runtime for Grand Theft Auto V Legacy Edition Story Mode on Windows. CEF runs in-process inside the game and draws pages directly onto the game swap chain through a GPU shared texture.
  actions:
    - theme: brand
      text: Get started
      link: /en/getting-started
    - theme: alt
      text: Configuration
      link: /en/configuration
    - theme: alt
      text: Changelog
      link: /en/changelog
    - theme: alt
      text: GitHub
      link: https://github.com/Hunter-Lies/AsterUI
  image:
    src: /logo.svg
    alt: AsterUI
features:
  - title: In-process engine
    details: The CEF browser process runs inside AsterUI.asi and draws straight onto the game swap chain. No separate UI process and no cross-process frame copies.
  - title: GPU shared texture
    details: CEF's accelerated frames reach the game's D3D11 device through a shared texture, with automatic software-frame fallback when unavailable.
  - title: Low latency
    details: The game Present drives UI frames (up to 240 FPS) and input is posted in-process, for roughly 14-16 ms click-to-pixel latency.
  - title: Multi-GPU ready
    details: Rendering always uses the game's own device and adapter. Auxiliary swap chains are ignored and shared-texture failures fall back to software frames.
  - title: JSON bridge
    details: Exchange structured events between pages and plugins with window.asterui on, off, and emit. Application logic stays in the plugin.
  - title: Previewable · Fullscreen
    details: Develop in a normal browser with sdk/js/mock.js. Supports exclusive fullscreen, borderless fullscreen, and windowed mode.
---

<p class="aui-chips">
  <span>In-process CEF</span>
  <span>GPU shared texture</span>
  <span>Low latency</span>
  <span>Multi-GPU ready</span>
  <span>Software fallback</span>
  <span>Fullscreen</span>
</p>

## Minimal bridge example

```js
window.addEventListener("asterui:ready", () => {
  window.asterui.on("myui:state", (state) => {
    document.getElementById("value").textContent = state.value;
  });

  window.asterui.emit("myui:request", {});
});
```

## What's new in 1.2.2

- Fixed the software-frame fallback race so the HUD displays correctly on GPUs where shared textures are unavailable, such as Intel Arc.
- Drawing is now always driven by the ScriptHookV present callback; the self-installed DXGI Present hook was removed, fixing startup crashes with ReShade 6.8 (`d3d12.dll`) + QuantV.

- Drawing is now always driven by the ScriptHookV present callback; the self-installed DXGI Present hook was removed, fixing startup crashes with ReShade 6.8 (`d3d12.dll`) + QuantV.
- The UI engine runs in-process with GPU shared-texture rendering: sharper output and more responsive interaction.
- Click-to-pixel latency drops from about 18-26 ms to about 14-16 ms, and UI frames follow the game present rate (up to 240).
- Fixed dropped rapid clicks, UI slowing down after repeated clicks, and leaked resources after closing pages.
- Hardened for multi-GPU and hybrid laptops, with automatic software-frame fallback.
- Added optional `latencyProbe` / `latencyPage` diagnostics (off by default).

[Read the full changelog →](/en/changelog)

## Development path

1. Copy `examples/hello-overlay` to `AsterUI/ui/my-ui/`.
2. Preview in Chrome with `sdk/js/mock.js`.
3. Load the page in-game and wait for `asterui:ready`.
4. Ship the page with all local assets.

[Build your first page →](/en/getting-started)

## Contributors

<p align="center">
  <a href="https://github.com/Hunter-Lies/AsterUI/graphs/contributors">
    <img src="https://contrib.rocks/image?repo=Hunter-Lies/AsterUI" alt="AsterUI contributors">
  </a>
</p>

Avatars are generated from merged commits. See [contributor policy](https://github.com/Hunter-Lies/AsterUI/blob/main/CONTRIBUTORS.en.md).
