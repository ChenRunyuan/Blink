# Host-side unit tests: compile pure logic with local g++ and run it (no board needed).
# Usage: powershell -ExecutionPolicy Bypass -File tools\test.ps1
$ErrorActionPreference = "Stop"

$root = Split-Path -Parent $PSScriptRoot
$gxx = (Get-Command g++ -ErrorAction Stop).Source
$build = Join-Path $root "tests\host\test_pure.exe"

$argsList = @(
    "-std=c++11", "-Wall", "-Wextra",
    "-I$root\tests\host\stubs",
    "-I$root\libs\BlinkConfig\src",
    "-I$root\libs\BlinkCmd\src",
    "-I$root\libs\BlinkTimeFmt\src",
    "$root\tests\host\test_pure.cpp",
    "$root\tests\host\stubs\stub.cpp",
    "$root\libs\BlinkCmd\src\cmd.cpp",
    "$root\libs\BlinkTimeFmt\src\time_fmt.cpp",
    "-o", $build
)

& $gxx @argsList
if ($LASTEXITCODE -ne 0) {
    throw "Test compilation failed"
}

& $build
if ($LASTEXITCODE -ne 0) {
    throw "Unit tests failed"
}
