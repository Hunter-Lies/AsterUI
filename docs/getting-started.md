# AsterUI 快速开始

[中文](getting-started.md) | [English](en/getting-started.md)

目标平台：**Grand Theft Auto V PC 传承版（Legacy），Windows，单机剧情模式**。不支持增强版（Enhanced）、FiveM、RedM 或 GTA Online。

## 安装引擎

1. 将 `AsterUI.asi` 放到游戏根目录（与 `ScriptHookV.dll`、ASI Loader 同目录）。
2. 将整个 `AsterUI/` 目录放到游戏根目录；其中 `AsterUI.Host.exe`、`libcef.dll` 等 CEF 运行时文件必须完整保留。
3. 可选：放入 `AsterUI.Demo.asi` 体验 F5 Demo 控制台。
4. 需要已安装 ScriptHookV 与 ASI Loader。
5. 启动游戏后，初始化信息写入 `AsterUI/AsterUI.log`。

默认配置见 [配置说明](/configuration)，一般无需修改。

## 创建页面

本教程面向 UI 作者，不需要 Visual Studio 或 ScriptHookV SDK。

复制：

```text
examples/hello-overlay
```

放到：

```text
AsterUI/ui/my-ui/
```

入口必须是 `index.html`。

## 第一条桥接脚本

```js
window.addEventListener("asterui:ready", () => {
  window.asterui.on("myui:state", (state) => {
    document.getElementById("value").textContent = state.value;
  });

  window.asterui.emit("myui:request", {});
});
```

## 浏览器预览

```html
<script src="../../sdk/js/mock.js"></script>
<script src="app.js"></script>
```

Mock 实现 `on`、`off`、`emit`，并触发 `asterui:ready`。

## 下一步

- [JavaScript 通讯接口](/js-api)
- [完整 UI 教程](/ui-guide)
- [配置说明](/configuration)
- [故障排查](/troubleshooting)
