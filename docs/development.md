# 预览与调试

[中文](development.md) | [English](en/development.md)

## 静态预览

直接用 Chrome 打开页面，并引入：

```html
<script src="../../sdk/js/mock.js"></script>
```

查看页面发送的事件：

```js
window.asterui.__mock.sent()
```

也可以使用 `examples/vite-starter` 在浏览器里做本地开发（`npm install && npm run dev`，访问 `http://127.0.0.1:5173`）。游戏内只加载 `AsterUI/ui` 下的本地页面，当前版本不支持在游戏内直接加载 localhost 页面。

## 游戏内调试

- 页面相对路径以 `AsterUI/ui` 为根，例如 `ui/my-ui/index.html`。
- 启动与运行时日志位于 `AsterUI/AsterUI.log`；CEF 自身的日志位于 `AsterUI/cef.log`。
- 页面脚本的 `console` 输出可通过插件日志查看（插件调用 `HostLog`）。

## 延迟测试

在 `AsterUI/AsterUI.json` 中临时开启：

```json
{
  "latencyProbe": true,
  "latencyPage": true,
  "latencyPageSeconds": 60
}
```

启动后会自动打开 `ui/latency-test/index.html` 测试页：按住鼠标左键整屏变白、移动鼠标红点跟随、按住空格变黄。日志每 2 秒输出一次：

```text
latency: paints/s=... uploads/s=... paint->present avg=... max=... ms | input n=...: input->cef=... cef->paint=... paint->present=... total avg=... max=... ms
```

测试完成后还原 `latencyProbe` / `latencyPage` 为 `false`。

## 测试尺寸

- 1280×720
- 1920×1080
- 2560×1440
- 鼠标、键盘、焦点、禁用状态
- 长文本和缺失字段
- 断网环境
