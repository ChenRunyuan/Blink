# One-click build: sync libraries, then compile with arduino-cli.
# Usage: powershell -ExecutionPolicy Bypass -File tools\build.ps1 [-Profile]
param([switch]$Profile)

$ErrorActionPreference = "Stop"

$root = Split-Path -Parent $PSScriptRoot
& (Join-Path $PSScriptRoot "sync_libs.ps1")

# Prefer a standalone arduino-cli on PATH; fall back to the one bundled with Arduino IDE 2.
$cli = (Get-Command arduino-cli -ErrorAction SilentlyContinue).Source
if (-not $cli) {
    $cli = "D:\Program Files\Arduino IDE\resources\app\lib\backend\resources\arduino-cli.exe"
}
if (-not (Test-Path $cli)) {
    throw "arduino-cli not found; install Arduino CLI or update the path in this script"
}

# Pin the verified toolchain: Blinker 0.3.x is known to misbehave on ESP32 core 3.x/4.x.
$coreList = (& $cli core list) -join "`n"
if ($coreList -notmatch "esp32:esp32\s+2\.0\.9") {
    throw "ESP32 core 2.0.9 is required (see docs/MODULES.md section 7)"
}

$extra = @()
if ($Profile) {
    $extra += @("--build-property", "compiler.cpp.extra_flags=-DLOOP_SCHED_PROFILE=1")
}

& $cli compile --fqbn esp32:esp32:esp32da --build-path (Join-Path $env:TEMP "blink_build") @extra $root
if ($LASTEXITCODE -ne 0) {
    throw "Build failed"
}
