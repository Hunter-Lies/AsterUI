# Preview and Debugging

[Chinese](../development.md) | [English](development.md)

## Static preview

Open a page's `index.html` in Chrome with the mock included:

```html
<script src="../../sdk/js/mock.js"></script>
```

Inspect emitted events:

```js
window.asterui.__mock.sent()
```

`examples/vite-starter` can also be used for browser-side development (`npm install && npm run dev`, then open `http://127.0.0.1:5173`). In-game only loads local pages under `AsterUI/ui`; loading localhost pages in the game is not supported in this version.

## In-game debugging

- Page URLs are relative to `AsterUI/ui`, for example `ui/my-ui/index.html`.
- Startup and runtime logs are in `AsterUI/AsterUI.log`; CEF's own log is `AsterUI/cef.log`.
- Page `console` output is forwarded to the plugin log through `HostLog`.

## Latency testing

Temporarily enable in `AsterUI/AsterUI.json`:

```json
{
  "latencyProbe": true,
  "latencyPage": true,
  "latencyPageSeconds": 60
}
```

The `ui/latency-test/index.html` page opens automatically: hold the left mouse button to turn the screen white, move the mouse to move the red dot, hold Space to turn it yellow. Every 2 seconds the log prints:

```text
latency: paints/s=... uploads/s=... paint->present avg=... max=... ms | input n=...: input->cef=... cef->paint=... paint->present=... total avg=... max=... ms
```

Set `latencyProbe` / `latencyPage` back to `false` afterwards.

## Preview matrix

Check at minimum:

- 1280×720
- 1920×1080
- 2560×1440
- mouse hover and click
- keyboard focus and navigation
- long labels and missing optional fields
- no external network dependencies
