# Packaging

[中文](../packaging.md) | [English](packaging.md)

`scripts/package.ps1` creates an engine-only package:

- `AsterUI.asi`
- `AsterUI.Demo.asi`
- `AsterUI/AsterUI.Host.exe` (CEF subprocess entry)
- the pinned CEF runtime
- `AsterUI/ui` (default pages, input-smoke, latency-test)
- default `AsterUI.json`
- public headers, SDK, examples, licenses, and `SHA256SUMS.txt`

The package must not contain `ScriptHookV.dll`, `dinput8.dll`, HUNTER plugins,
production UI, cache files, or logs.

Before publishing, run:

```powershell
.\scripts\build.ps1
.\scripts\package.ps1
.\scripts\test.ps1
```

`scripts/test.ps1` validates the package contents and runs the in-process smoke
test (`tests/inproc_smoke/run_smoke.ps1`: loads `AsterUI.asi`, creates a page,
exercises the self-installed Present hook, shared-texture drawing, and pixel
readback).
