# Local rehearsal of .github/workflows/ci.yml (Windows).
# Usage: powershell -ExecutionPolicy Bypass -File tools\ci-local.ps1
$ErrorActionPreference = "Stop"

$root = Split-Path -Parent $PSScriptRoot

# 1) Keep installed libraries identical to the vendored sources
& (Join-Path $PSScriptRoot "sync_libs.ps1")

# 2) Host-side unit tests (same command as the CI test.sh)
& (Join-Path $PSScriptRoot "test.ps1")
if ($LASTEXITCODE -ne 0) {
    throw "Host tests failed"
}

# 3) Firmware compile using the vendored libraries, exactly like CI
$cli = (Get-Command arduino-cli -ErrorAction SilentlyContinue).Source
if (-not $cli) {
    $cli = "D:\Program Files\Arduino IDE\resources\app\lib\backend\resources\arduino-cli.exe"
}
if (-not (Test-Path $cli)) {
    throw "arduino-cli not found"
}

$coreList = (& $cli core list) -join "`n"
if ($coreList -notmatch "esp32:esp32\s+2\.0\.9") {
    throw "ESP32 core 2.0.9 is required"
}

& $cli compile `
    --fqbn esp32:esp32:esp32da `
    --libraries (Join-Path $root "libs") `
    --build-path (Join-Path $env:TEMP "blink_ci_local") `
    $root
if ($LASTEXITCODE -ne 0) {
    throw "Firmware build failed"
}

Write-Host "CI local rehearsal passed"
