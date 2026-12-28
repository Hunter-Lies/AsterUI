---
layout: home

hero:
  name: AsterUI
  text: 用 HTML 构建游戏 UI
  tagline: 仅支持 Grand Theft Auto V PC 传承版（Legacy）单机剧情的本地 HTML/CSS/JavaScript UI 运行时。CEF 运行在游戏进程内，界面通过显卡共享纹理直接绘制在游戏画面上。
  actions:
    - theme: brand
      text: 快速开始
      link: /getting-started
    - theme: alt
      text: 配置说明
      link: /configuration
    - theme: alt
      text: 更新日志
      link: /changelog
    - theme: alt
      text: GitHub
      link: https://github.com/Hunter-Lies/AsterUI
  image:
    src: /logo.svg
    alt: AsterUI
features:
  - title: 进程内渲染
    details: CEF 浏览器进程运行在 AsterUI.asi 内，界面直接绘制到游戏交换链，不需要独立的 UI 进程和跨进程画面传输。
  - title: GPU 共享纹理
    details: CEF 的合成结果通过共享纹理交给游戏 D3D11 设备绘制，省去每帧 CPU 像素拷贝；不可用时自动回退软件帧。
  - title: 低延迟跟手
    details: 游戏 Present 驱动界面刷新（最高 240），输入在游戏消息循环内直接转发给页面，点击到显示约 14-16ms。
  - title: 多显卡兼容
    details: 渲染始终使用游戏自己的设备与显卡适配器；自动忽略辅助临时窗口，共享纹理失败时自动回退，不黑屏。
  - title: JSON 通讯
    details: 使用 window.asterui 的 on、off、emit 在页面和插件之间传递结构化事件，业务逻辑留在插件中。
  - title: 可预览 · 全屏运行
    details: 使用 sdk/js/mock.js 在普通浏览器中开发；支持独占全屏、无边框全屏和窗口模式。
---

<p class="aui-chips">
  <span>CEF 进程内</span>
  <span>GPU 共享纹理</span>
  <span>低延迟</span>
  <span>多显卡兼容</span>
  <span>自动软件回退</span>
  <span>全屏支持</span>
</p>

## 最小通讯示例

```js
window.addEventListener("asterui:ready", () => {
  window.asterui.on("myui:state", (state) => {
    document.getElementById("value").textContent = state.value;
  });

  window.asterui.emit("myui:request", {});
});
```

## 1.2.2 新特性

- 修复软件帧回退竞态，Intel Arc 等共享纹理不可用的显卡上 HUD 也能正常显示。
- 绘制固定由 ScriptHookV 的 present 回调驱动，移除自建 DXGI Present 钩子，修复与 ReShade 6.8（`d3d12.dll`）+ QuantV 的启动崩溃。

- 绘制固定由 ScriptHookV 的 present 回调驱动，移除自建 DXGI Present 钩子，修复与 ReShade 6.8（`d3d12.dll`）+ QuantV 的启动崩溃。
- 界面引擎进程内运行，直通显卡共享纹理渲染：画面更清晰、操作更跟手。
- 界面点击到显示的延迟由约 18-26ms 降至约 14-16ms，刷新跟随游戏画面（上限 240）。
- 修复快速连续点击丢失、连续点击后界面变慢、关闭页面后资源残留。
- 多显卡 / 混合显卡笔记本兼容加固，渲染异常时自动切换软件帧模式。
- 新增 `latencyProbe` / `latencyPage` 延迟诊断开关（默认关闭）。

[查看完整更新日志 →](/changelog)

## 开发路径

1. 复制 `examples/hello-overlay` 到 `AsterUI/ui/my-ui/`。
2. 在 Chrome 中引入 `sdk/js/mock.js` 预览页面。
3. 在游戏内加载页面，等待 `asterui:ready` 后通讯。
4. 将全部本地资源随页面一起发布。

[开始构建第一个页面 →](/getting-started)

## 贡献者

<p align="center">
  <a href="https://github.com/Hunter-Lies/AsterUI/graphs/contributors">
    <img src="https://contrib.rocks/image?repo=Hunter-Lies/AsterUI" alt="AsterUI contributors">
  </a>
</p>

头像根据已合并提交自动生成。详细规则见 [贡献者说明](https://github.com/Hunter-Lies/AsterUI/blob/main/CONTRIBUTORS.md)。
