# AsterUI UI 开发教程

[中文](ui-guide.md) | [English](en/ui-guide.md)

本教程只说明如何为 AsterUI 开发页面，不包含插件、Native 或钩子开发。

## 1. 理解模型

AsterUI 为页面提供一个全局桥接对象：

```js
window.asterui
```

页面通过 `emit` 发送 JSON 事件，通过 `on` 接收 JSON 状态。页面不直接执行游戏功能。事件由插件接收和处理。

和 RageUI 的角色类似：AsterUI 负责 UI 层，插件负责业务逻辑。

## 2. 页面结构

```text
AsterUI/ui/my-ui/
  index.html
  style.css
  app.js
  images/
```

资源必须使用相对路径：

```html
<link rel="stylesheet" href="style.css">
<img src="images/icon.png" alt="">
<script src="app.js"></script>
```

生产环境禁止 CDN、远程字体、远程图片、外部 `fetch` 和外部 WebSocket。

## 3. 生命周期

HTML 刚开始执行时桥接可能尚未安装，必须等待 `asterui:ready`：

```js
window.addEventListener("asterui:ready", () => {
  window.asterui.on("myui:state", render);
  window.asterui.emit("myui:ready", {
    page: "my-ui",
    version: 1
  });
});
```

推荐事件：

- `myui:ready`：页面已准备好。
- `myui:request`：请求最新状态。
- `myui:action`：发送用户操作。
- `myui:state`：插件回传页面状态。

## 4. 通讯

订阅：

```js
const unsubscribe = window.asterui.on("myui:state", (payload) => {
  console.log(payload);
});

unsubscribe();
```

发送：

```js
window.asterui.emit("myui:action", {
  action: "set_value",
  value: 42
});
```

规则：

- 事件名匹配 `^[A-Za-z0-9_.:\-]{1,64}$`。
- 数据必须可以 JSON 序列化。
- 使用页面自己的命名空间。
- 不要传递 DOM、函数、Blob 或循环对象。
- 事件名称本身不定义游戏功能，功能含义由插件决定。

推荐请求/响应模式：

```js
window.asterui.emit("inventory:request", {});
window.asterui.on("inventory:state", renderInventory);
window.asterui.emit("inventory:use", { id: 12 });
```

## 5. 页面设计

- 页面运行在透明全屏浏览器中。
- 1280×720、1920×1080、2560×1440 下都必须可用。
- 使用相对布局、`rem` 或 `clamp`。
- 给按钮提供 hover、focus、active、disabled 状态。
- 支持鼠标和键盘操作。
- 不依赖远程字体或图标 CDN。

## 6. 浏览器预览

```html
<script src="../../sdk/js/mock.js"></script>
<script src="app.js"></script>
```

Mock 提供相同的 `on`、`off`、`emit`，并触发 `asterui:ready`。

查看已发送事件：

```js
window.asterui.__mock.sent()
```

## 7. 本地预览

可以使用 `examples/vite-starter` 在浏览器中做本地开发：

```powershell
cd examples/vite-starter
npm install
npm run dev
```

访问 `http://127.0.0.1:5173` 预览页面。游戏内只加载 `AsterUI/ui` 下的本地页面，当前版本不支持在游戏内直接加载 localhost 页面。

## 8. 调试

- `window.asterui` 不存在：等待 `asterui:ready`。
- Chrome 正常、游戏空白：检查相对路径、`index.html` 入口，以及 `AsterUI/AsterUI.log` 中的初始化日志。
- 页面脚本的 `console` 输出可通过插件日志查看。
- 收不到状态：确认请求事件、响应事件和名称完全一致。
- 页面接收不到点击：检查页面是否获得焦点，以及控件是否在可视区域内。
- 延迟或刷新异常：开启 `latencyProbe` 查看日志统计，详见[配置说明](/configuration)。

## 9. 发布页面

页面目录放在：

```text
AsterUI/ui/<page-name>/
```

必须包含全部本地资源，不包含 localhost 地址、远程 CDN、机器绝对路径、缓存和日志。

AsterUI 不自动发现页面，也不定义菜单入口。页面何时加载由插件决定。

## 10. 范围边界

AsterUI UI 教程包含：

- HTML/CSS/JavaScript
- 页面生命周期
- `on/off/emit` 通讯
- 资源路径
- 预览、性能测试和调试
- 渲染、输入和调试行为

不包含：

- ASI/RPH 插件创建
- Native 调用
- 热键注册
- 页面启动策略
- 插件业务逻辑
