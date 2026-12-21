# Builds the samp-de setup from build\client\version.dll: build\installer\samp-de-<version>-setup.exe.
#
#   powershell -NoProfile -File installer\build.ps1 [-Launcher <the open.mp launcher's setup.exe>] [-Test]
#                                                   [-SignCommand '<signs "%1">']
#
# -Test builds samp-de-<version>-test-setup.exe for automated tests: no administrator rights, HKCU, no launcher.
# NSIS 3 is needed: the one Tauri downloads (%LOCALAPPDATA%\tauri\NSIS), an installed one, or makensis on the PATH.
param(
    [string]$Launcher = "",
    [switch]$Test,
    [string]$SignCommand = ""
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$dll = Join-Path $root 'build\client\version.dll'
if (-not (Test-Path $dll)) { throw "build the client first: $dll is missing" }

$version = (Select-String -Path (Join-Path $root 'client\src\version.h') -Pattern '#define SAMPDE_VERSION "([^"]+)"').Matches[0].Groups[1].Value
$sha = (Get-FileHash -Algorithm SHA256 -LiteralPath $dll).Hash.ToLowerInvariant()
$size = (Get-Item -LiteralPath $dll).Length

$makensis = @(
    (Join-Path $env:LOCALAPPDATA 'tauri\NSIS\makensis.exe'),
    (Join-Path ${env:ProgramFiles(x86)} 'NSIS\makensis.exe'),
    (Join-Path $env:ProgramFiles 'NSIS\makensis.exe')
) | Where-Object { Test-Path $_ } | Select-Object -First 1
if (-not $makensis) { $makensis = (Get-Command makensis -ErrorAction SilentlyContinue).Source }
if (-not $makensis) { throw 'NSIS 3 (makensis.exe) is needed' }

$outDir = Join-Path $root 'build\installer'
New-Item -ItemType Directory -Force -Path $outDir | Out-Null
$name = if ($Test) { "samp-de-$version-test-setup.exe" } else { "samp-de-$version-setup.exe" }
$out = Join-Path $outDir $name

$arguments = @('/V2', '/INPUTCHARSET', 'UTF8', "/DVERSION=$version", "/DCLIENT_DLL=$dll", "/DCLIENT_SHA256=$sha",
    "/DCLIENT_SIZE=$size", "/DOUTFILE=$out")
if ($Launcher) {
    if (-not (Test-Path -LiteralPath $Launcher)) { throw "no launcher setup at $Launcher" }
    $arguments += "/DLAUNCHER_SETUP=$((Resolve-Path -LiteralPath $Launcher).Path)"
}
if ($Test) { $arguments += '/DTEST' }
if ($SignCommand) { $arguments += "/DSIGN_COMMAND=$SignCommand" }
$arguments += (Join-Path $PSScriptRoot 'samp-de.nsi')

& $makensis @arguments
if ($LASTEXITCODE -ne 0) { throw "makensis failed ($LASTEXITCODE)" }
Write-Output "Built: $out"
Write-Output "SHA-256 of the client in it: $sha"
