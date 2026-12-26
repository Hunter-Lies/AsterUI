$ErrorActionPreference = 'Stop'

$root = Split-Path -Parent $PSScriptRoot
$app = Join-Path $root 'dist\AsterUI'

if (-not (Test-Path -LiteralPath (Join-Path $app 'AsterUI.Host.exe'))) {
    throw 'Run package.ps1 first'
}
if (-not (Test-Path -LiteralPath (Join-Path $root 'dist\AsterUI.Demo.asi'))) {
    throw 'AsterUI.Demo.asi is missing from the package'
}
if (-not (Test-Path -LiteralPath (Join-Path $root 'dist\SHA256SUMS.txt'))) {
    throw 'SHA256SUMS.txt is missing from the package'
}
foreach ($forbidden in @('ScriptHookV.dll', 'dinput8.dll', 'AsterUI.log', 'cef.log', 'cache')) {
    if (Test-Path -LiteralPath (Join-Path $root "dist\$forbidden")) {
        throw "Forbidden artifact in package: $forbidden"
    }
    if (Test-Path -LiteralPath (Join-Path $app $forbidden)) {
        throw "Forbidden artifact in package: $forbidden"
    }
}

& (Join-Path $root 'tests\inproc_smoke\run_smoke.ps1')
if ($LASTEXITCODE -ne 0) {
    throw "In-process smoke test failed with exit code $LASTEXITCODE"
}

Write-Output 'AsterUI smoke tests passed'
