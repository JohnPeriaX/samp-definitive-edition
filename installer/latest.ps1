# Writes build\installer\latest.json: the names, sizes and SHA-256 of a release's files, which the launcher reads to
# update the client and itself (launcher\src\utils\release.ts). Every release has to carry it.
#
#   powershell -NoProfile -File installer\latest.ps1 -Launcher <omp-launcher-<version>-setup.exe> [-Tag v0.70]
#                                                    [-Client <version.dll>]
param(
    [Parameter(Mandatory = $true)][string]$Launcher,
    [string]$Tag = "",
    [string]$Client = ""
)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
if (-not $Client) { $Client = Join-Path $root 'build\client\version.dll' }
if (-not $Tag) {
    $Tag = 'v' + (Select-String -Path (Join-Path $root 'client\src\version.h') -Pattern '#define SAMPDE_VERSION "([^"]+)"').Matches[0].Groups[1].Value
}
if ((Split-Path -Leaf $Launcher) -notmatch '^omp-launcher-[0-9A-Za-z.-]+-setup\.exe$') { throw "not a launcher's setup: $Launcher" }

$files = foreach ($file in @(@('version.dll', $Client), @((Split-Path -Leaf $Launcher), $Launcher))) {
    [ordered]@{
        name   = $file[0]
        size   = (Get-Item -LiteralPath $file[1]).Length
        sha256 = (Get-FileHash -Algorithm SHA256 -LiteralPath $file[1]).Hash.ToLowerInvariant()
    }
}
$out = Join-Path $root 'build\installer\latest.json'
$text = [ordered]@{ tag = $Tag; files = @($files) } | ConvertTo-Json -Depth 4
[IO.File]::WriteAllText($out, $text + "`n", (New-Object Text.UTF8Encoding $false))
Write-Output "Built: $out ($Tag)"
