$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$here = $PSScriptRoot
$smoke = Join-Path $root 'smoke'

$cef = $env:ASTERUI_CEF_ROOT
if (-not $cef) {
    $saved = Join-Path $root '.deps\cef-root.txt'
    if (Test-Path -LiteralPath $saved) {
        $cef = (Get-Content -LiteralPath $saved -Raw).Trim()
    } else {
        $cef = Join-Path $root '.deps\cef'
    }
}
if (-not (Test-Path -LiteralPath (Join-Path $cef 'Release\libcef.dll'))) {
    throw "CEF runtime not found: $cef. Run scripts\bootstrap.ps1 first."
}
if (-not (Test-Path -LiteralPath (Join-Path $root 'build\AsterUI.asi'))) {
    throw 'Build first: run scripts\build.ps1'
}

$vswhere = Join-Path ${env:ProgramFiles(x86)} 'Microsoft Visual Studio\Installer\vswhere.exe'
if (-not (Test-Path -LiteralPath $vswhere)) {
    throw 'vswhere.exe not found. Install Visual Studio with Desktop development with C++.'
}
$installation = & $vswhere -latest -products * `
    -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 `
    -property installationPath
if (-not $installation) {
    throw 'No Visual Studio C++ toolchain was found'
}
$vsDevCmd = Join-Path $installation 'Common7\Tools\VsDevCmd.bat'

if (Test-Path -LiteralPath $smoke) { Remove-Item -LiteralPath $smoke -Recurse -Force }
New-Item -ItemType Directory -Path (Join-Path $smoke 'AsterUI\ui') -Force | Out-Null
Copy-Item -LiteralPath (Join-Path $root 'build\AsterUI.asi') -Destination $smoke -Force
Copy-Item -LiteralPath (Join-Path $root 'build\AsterUI.Host.exe') -Destination (Join-Path $smoke 'AsterUI') -Force
Copy-Item -Path (Join-Path $cef 'Release\*') -Destination (Join-Path $smoke 'AsterUI') -Recurse -Force
Copy-Item -Path (Join-Path $cef 'Resources\*') -Destination (Join-Path $smoke 'AsterUI') -Recurse -Force
Copy-Item -LiteralPath (Join-Path $root 'config\AsterUI.json') -Destination (Join-Path $smoke 'AsterUI') -Force
Copy-Item -LiteralPath (Join-Path $cef 'Release\d3dcompiler_47.dll') -Destination $smoke -Force

@'
<!DOCTYPE html>
<html><head><meta charset="utf-8"><style>
html,body{margin:0;height:100%;background:#203050;color:#fff;font:24px sans-serif}
#box{position:absolute;left:40px;top:40px;width:160px;height:100px;background:#e04040}
</style></head><body><div id="box"></div><div id="txt">loading</div><script>
document.addEventListener('mousemove', function (e) {
  window.asterui.emit('mousemove', {x: e.clientX, y: e.clientY});
});
if (window.asterui) {
  window.asterui.on('ping', function (p) {
    document.getElementById('txt').textContent = 'pong ' + JSON.stringify(p);
    window.asterui.emit('pong', {ok: true, got: p});
  });
}
</script></body></html>
'@ | Set-Content -LiteralPath (Join-Path $smoke 'AsterUI\ui\test.html') -Encoding UTF8

Copy-Item -LiteralPath (Join-Path $here 'shv_stub.cpp') -Destination $smoke -Force
Copy-Item -LiteralPath (Join-Path $here 'smoke_main.cpp') -Destination $smoke -Force
$cmd = 'call "{0}" -arch=x64 -host_arch=x64 >nul && cd /d "{1}" && cl /nologo /LD /MT /O2 shv_stub.cpp /Fe:ScriptHookV.dll /link /IMPLIB:shv_stub.lib && cl /nologo /MT /O2 /EHsc /std:c++20 /permissive- /utf-8 /I "{2}\include" /I "{2}\src" smoke_main.cpp /Fe:InProcSmoke.exe /link /DELAYLOAD:libcef.dll delayimp.lib d3d11.lib dxgi.lib user32.lib && .\InProcSmoke.exe' -f $vsDevCmd, $smoke, $root
& cmd.exe /d /s /c $cmd
$code = $LASTEXITCODE
Write-Host "harness exit: $code"
Write-Host '--- AsterUI.log ---'
if (Test-Path -LiteralPath (Join-Path $smoke 'AsterUI\AsterUI.log')) { Get-Content -LiteralPath (Join-Path $smoke 'AsterUI\AsterUI.log') -Tail 60 }
Write-Host '--- cef.log ---'
if (Test-Path -LiteralPath (Join-Path $smoke 'AsterUI\cef.log')) { Get-Content -LiteralPath (Join-Path $smoke 'AsterUI\cef.log') -Tail 10 }
if ($code -eq 0) {
    Remove-Item -LiteralPath $smoke -Recurse -Force -ErrorAction SilentlyContinue
}
exit $code
