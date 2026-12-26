# Getting started

[中文](../getting-started.md) | [English](getting-started.md)

Target platform: **Grand Theft Auto V Legacy Edition, Windows PC, Story Mode**.
The Enhanced Edition, FiveM, RedM and GTA Online are not supported.

## Install the engine

1. Put `AsterUI.asi` in the game root folder (next to `ScriptHookV.dll` and the ASI loader).
2. Put the whole `AsterUI/` folder in the game root folder. `AsterUI.Host.exe`, `libcef.dll` and the other CEF runtime files must stay together.
3. Optional: add `AsterUI.Demo.asi` for the F5 demo console.
4. ScriptHookV and an ASI loader are required.
5. Startup details are written to `AsterUI/AsterUI.log`.

See [Configuration](/en/configuration) for `AsterUI.json` options. The defaults work for most setups.

## Create a page

This guide is for UI authors and does not require Visual Studio or the ScriptHookV SDK.

Copy `examples/hello-overlay` to:

```text
AsterUI/ui/my-ui/
```

The entry file must be `index.html`.

## First bridge script

```js
window.addEventListener("asterui:ready", () => {
  window.asterui.on("myui:state", (state) => {
    document.getElementById("value").textContent = state.value;
  });

  window.asterui.emit("myui:request", {});
});
```

## Browser preview

```html
<script src="../../sdk/js/mock.js"></script>
<script src="app.js"></script>
```

The mock implements `on`, `off`, `emit` and fires `asterui:ready`.

## Next steps

- [JavaScript bridge](/en/js-api)
- [Full UI guide](/en/ui-guide)
- [Configuration](/en/configuration)
- [Troubleshooting](/en/troubleshooting)
