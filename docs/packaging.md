# 打包说明

[中文](packaging.md) | [English](en/packaging.md)

`scripts/package.ps1` 生成仅包含 AsterUI 引擎的发布包：

- `AsterUI.asi`
- `AsterUI.Demo.asi`
- `AsterUI/AsterUI.Host.exe`（CEF 子进程入口）
- 固定版本 CEF 运行时
- `AsterUI/ui`（默认页面、input-smoke、latency-test）
- 默认 `AsterUI.json`
- 公开头文件、SDK、示例、许可证和 `SHA256SUMS.txt`

发布包不能包含：

- `ScriptHookV.dll`
- `dinput8.dll`
- HUNTER 业务插件
- 生产 UI
- 缓存
- 日志

发布前依次运行：

```powershell
.\scripts\build.ps1
.\scripts\package.ps1
.\scripts\test.ps1
```

`scripts/test.ps1` 会检查发布包内容并运行进程内冒烟测试（`tests/inproc_smoke/run_smoke.ps1`：加载 `AsterUI.asi`、创建页面、自建 Present 钩子、共享纹理绘制与像素回读）。
