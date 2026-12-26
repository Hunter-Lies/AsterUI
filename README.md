<p align="center">
  <img src="assets/logo.png" width="96" alt="AsterUI">
</p>

<h1 align="center">AsterUI</h1>

<p align="center">GTA V 传承版 · 进程内 CEF + GPU 共享纹理本地 HTML UI 运行时</p>

<p align="center">
  <img src="https://img.shields.io/badge/License-MIT-6fae94?style=flat-square" alt="License: MIT">
  <img src="https://img.shields.io/badge/Version-1.2.0-6fae94?style=flat-square" alt="Version 1.2.0">
  <img src="https://img.shields.io/badge/Platform-Windows%20%7C%20GTA%20V%20Legacy-6fae94?style=flat-square" alt="Platform: Windows / GTA V Legacy">
  <img src="https://img.shields.io/badge/Docs-GitHub%20Pages-6fae94?style=flat-square" alt="Documentation">
</p>

<p align="center">
  <a href="README.md">简体中文</a> | <a href="README.en.md">English</a> | <a href="https://hunter-lies.github.io/AsterUI/">文档站</a>
</p>

<table>
<tr>
<td width="230" valign="top"><img src="assets/demo-console.png" width="210" alt="Demo 控制台"></td>
<td valign="top">

面向 **GTA V PC 传承版单机剧情模式（Windows）** 的本地 HTML/CSS/JavaScript UI 运行时。AsterUI 负责页面、CEF 渲染、输入和 JSON 通讯；ASI/RPH 插件负责显示页面和执行游戏功能。

1.2.0 起界面引擎运行在游戏进程内，通过 GPU 共享纹理直接把页面绘制到游戏画面：点击到显示的平均延迟约 14-16ms，画面清晰、操作跟手，并针对多显卡/混合显卡笔记本做了兼容与自动回退。

Demo 支持独占全屏、无边框全屏和窗口模式。

</td>
</tr>
</table>

## 特性

- **进程内 CEF**：`AsterUI.asi` 在游戏进程内启动 CEF，`AsterUI.Host.exe` 仅作为 CEF 子进程入口。
- **GPU 共享纹理**：CEF 合成结果经共享纹理交给游戏 D3D11 设备绘制；不可用时自动回退软件帧。
- **自建 Present 钩子**：支持 `presentHook: "shv"` 兼容模式。
- **低延迟跟手**：界面刷新跟随游戏 Present（最高 240 FPS），快速连续点击不丢失。
- **本地优先**：页面从 `AsterUI/ui` 加载本地相对路径资源。

## 快速开始

1. 将 `AsterUI.asi` 与整个 `AsterUI/` 目录放到游戏根目录（需已安装 ScriptHookV 与 ASI Loader）。
2. 复制 `examples/hello-overlay` 到 `AsterUI/ui/my-ui/`，入口使用 `index.html`。
3. 等待桥接就绪：

```js
window.addEventListener("asterui:ready", () => {
  window.asterui.on("myui:state", (state) => {
    console.log(state);
  });

  window.asterui.emit("myui:request", {});
});
```

4. 普通浏览器预览时引入 `sdk/js/mock.js`。

## 页面模型

```text
HTML 交互
  -> window.asterui.emit("myui:action", 数据)
  -> 游戏插件
  -> 插件发送 myui:state
  -> window.asterui.on 接收 JSON
  -> HTML 更新
```

AsterUI 只负责页面生命周期、渲染、鼠标键盘输入和 JSON 事件传输。事件名称、页面启动策略、热键和游戏功能由插件定义。

## 文档

- [快速开始](https://hunter-lies.github.io/AsterUI/getting-started)
- [完整 UI 教程](https://hunter-lies.github.io/AsterUI/ui-guide)
- [JavaScript 通讯](https://hunter-lies.github.io/AsterUI/js-api)
- [配置说明](https://hunter-lies.github.io/AsterUI/configuration)
- [预览与调试](https://hunter-lies.github.io/AsterUI/development)
- [架构与边界](https://hunter-lies.github.io/AsterUI/architecture)
- [故障排查](https://hunter-lies.github.io/AsterUI/troubleshooting)
- [更新日志](https://hunter-lies.github.io/AsterUI/changelog)

## 示例

- `demo-ui`：玩家状态与操作、车辆操作、GTA 地图路点与地点传送、时间天气控制和中英文切换。
- `hello-overlay`：最小通讯示例。
- `interactive-menu`：标签页、开关和输入。
- `notification`：事件驱动通知。
- `vite-starter`：浏览器端本地开发（Vite）。

`AsterUI.Demo.asi` 只是公开 Demo 插件，不属于 UI 开发教程。

## 贡献者

<p align="center">
  <a href="https://github.com/Hunter-Lies/AsterUI/graphs/contributors">
    <img src="https://contrib.rocks/image?repo=Hunter-Lies/AsterUI" alt="AsterUI contributors">
  </a>
</p>

贡献者头像根据已合并提交自动生成。维护者和贡献者规则见 [CONTRIBUTORS.md](CONTRIBUTORS.md)。

## 引擎维护

```powershell
.\scripts\bootstrap.ps1 -ScriptHookVSdk C:\SDK\ScriptHookV
.\scripts\build.ps1
.\scripts\package.ps1
.\scripts\test.ps1
```

文档开发：

```powershell
npm install
npm run docs:dev
```

## 许可证

MIT，详见 [LICENSE](LICENSE) 和 [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md)。
