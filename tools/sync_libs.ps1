# Sync BlinkLibs sources into the Arduino global libraries folder and verify by SHA-256.
# Usage: powershell -ExecutionPolicy Bypass -File tools\sync_libs.ps1
param(
    [string]$SourceRoot = (Join-Path (Split-Path -Parent $PSScriptRoot) "..\BlinkLibs"),
    [string]$TargetRoot = (Join-Path $env:USERPROFILE "Documents\Arduino\libraries")
)

$ErrorActionPreference = "Stop"
$SourceRoot = (Resolve-Path $SourceRoot).Path

$libs = @(
    "BlinkBuzzer", "BlinkCmd", "BlinkConfig", "BlinkKey", "BlinkLed", "BlinkLog",
    "BlinkLoopSched", "BlinkTimeFmt", "BlinkUart", "BlinkWiFi", "BlinkWiFiStore"
)

if (-not (Test-Path $TargetRoot)) {
    throw "Arduino libraries directory not found: $TargetRoot"
}

foreach ($lib in $libs) {
    $src = Join-Path $SourceRoot "$lib\src"
    if (-not (Test-Path $src)) {
        throw "Missing library source: $src"
    }
    $dst = Join-Path $TargetRoot "$lib\src"
    New-Item -ItemType Directory -Path $dst -Force | Out-Null
    Copy-Item (Join-Path $src "*") -Destination $dst -Recurse -Force
}

$bad = @()
foreach ($lib in $libs) {
    $srcDir = Join-Path $SourceRoot "$lib\src"
    $files = @(Get-ChildItem $srcDir -File | Where-Object { $_.Extension -in ".h", ".cpp" })
    foreach ($f in $files) {
        $installed = Join-Path $TargetRoot "$lib\src\$($f.Name)"
        if (-not (Test-Path $installed)) {
            $bad += "$lib\$($f.Name) missing"
        }
        elseif ((Get-FileHash $f.FullName).Hash -ne (Get-FileHash $installed).Hash) {
            $bad += "$lib\$($f.Name) hash mismatch"
        }
    }
}

if ($bad.Count -gt 0) {
    $bad | ForEach-Object { Write-Error $_ }
    throw "Library sync verification failed"
}

Write-Host "Library sync OK: $($libs.Count) libraries verified"
