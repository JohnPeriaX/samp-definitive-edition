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
$version4 = (@($version -split '\.') + @('0', '0', '0'))[0..3] -join '.'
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

# The pictures of its pages, in the sizes Windows shows them at on displays of 100, 125, 150 and 200 %.
Add-Type -AssemblyName System.Drawing
$art = Join-Path $outDir 'art'
New-Item -ItemType Directory -Force -Path $art | Out-Null
foreach ($picture in @(@('page', 164, 314), @('head', 150, 57))) {
    $from = [System.Drawing.Image]::FromFile((Join-Path $PSScriptRoot ($picture[0] + '.png')))
    foreach ($percent in 100, 125, 150, 200) {
        $w = [int][Math]::Round($picture[1] * $percent / 100); $h = [int][Math]::Round($picture[2] * $percent / 100)
        $to = New-Object System.Drawing.Bitmap($w, $h, [System.Drawing.Imaging.PixelFormat]::Format24bppRgb)
        $g = [System.Drawing.Graphics]::FromImage($to)
        $g.InterpolationMode = [System.Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
        $g.PixelOffsetMode = [System.Drawing.Drawing2D.PixelOffsetMode]::HighQuality
        $edges = New-Object System.Drawing.Imaging.ImageAttributes
        $edges.SetWrapMode([System.Drawing.Drawing2D.WrapMode]::TileFlipXY)
        $g.DrawImage($from, (New-Object System.Drawing.Rectangle(0, 0, $w, $h)), 0, 0, $from.Width, $from.Height,
            [System.Drawing.GraphicsUnit]::Pixel, $edges)
        $to.Save((Join-Path $art ('{0}-{1}.bmp' -f $picture[0], $percent)), [System.Drawing.Imaging.ImageFormat]::Bmp)
        $g.Dispose(); $to.Dispose(); $edges.Dispose()
    }
    $from.Dispose()
}

$arguments = @('/V2', '/INPUTCHARSET', 'UTF8', "/DVERSION=$version", "/DVERSION4=$version4", "/DCLIENT_DLL=$dll", "/DCLIENT_SHA256=$sha",
    "/DCLIENT_SIZE=$size", "/DOUTFILE=$out", "/DART=$art")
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
