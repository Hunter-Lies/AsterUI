# UI Troubleshooting

[中文](../troubleshooting.md) | [English](troubleshooting.md)

## `window.asterui` is missing

Wait for the bridge:

```js
window.addEventListener("asterui:ready", () => {
  console.log(window.asterui);
});
```

The bridge is not available for direct calls during initial HTML parsing.

## Page works in Chrome but is blank or missing in-game

- Check all asset paths are relative and local.
- The entry must be `index.html` and the page must live under `AsterUI/ui`.
- Page URLs must be relative paths (for example `ui/my-ui/index.html`) or `file:///` URLs; localhost pages are not supported.
- Remove CDN, remote font, remote image, and external `fetch` dependencies.
- Make sure the `AsterUI/` folder is complete: `AsterUI.Host.exe`, `libcef.dll`, `resources.pak`, and `locales/` are all required.
- Inspect `AsterUI/AsterUI.log`:
  - a normal start logs `present hook installed` (or `config: presentHook=shv`), `input hook installed`, and `shader pipeline ready`;
  - `browser N requested (shared-texture): ...` means the page is being created.

## Display or performance issues

- `switching to software rendering` in the log: the shared texture was unavailable and the page automatically switched to software frames. The UI stays visible (typical on hybrid laptops where CEF and the game run on different adapters, or when the driver rejects cross-device sharing).
- `self present hook unavailable`: the self-installed hook failed to install and the ScriptHookV present callback is used instead. You can also set `"presentHook": "shv"` in `AsterUI.json` explicitly.
- `no accelerated paint frame after 4 s`: no GPU accelerated frame arrived within 4 seconds; the page fell back to software frames.
- UI frames follow the game Present: when the game hitches, the UI pauses with it. This is expected.
- For measurements, enable `latencyProbe` and read the 2-second summary lines; see [Configuration](/en/configuration).
- On multi-GPU systems the active adapter is logged at startup: `renderer: game device adapter='...'`.

## Game hangs or crashes on startup (LSPDFR)

With LSPDFR, its Discord Rich Presence crashes during startup when CEF runs in-process, which shows up as a stuck loading screen or a crash. Set in `lspdfr/lspdfr.ini`:

```ini
Networking.DisableDiscordRichPresence = true
```

This only disables the "Playing LSPDFR" Discord status; other LSPDFR features are unaffected.

## UI receives no state

- Emit a request event after `asterui:ready`.
- Confirm both sides use exactly the same event name.
- Check the payload is valid JSON.
- The plugin, not AsterUI, defines what the event means and whether it sends a response.

## Layout or input problems

- Test at the browser dimensions supplied by the plugin.
- Keep interactive controls inside the viewport.
- Provide hover, focus, active, and disabled states.
- Rapid repeated clicks are treated as normal presses; the second click is not dropped.
- Use pointer and keyboard events rather than desktop-only assumptions.
