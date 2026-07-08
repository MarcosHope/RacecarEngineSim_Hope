# Builds engine_sim. Uses the portable toolchain in C:\Users\hopem\devtools if
# cmake isn't already on PATH (see README "Toolchain" section).
$ErrorActionPreference = "Stop"

$devtools = "C:\Users\hopem\devtools"
if (-not (Get-Command cmake -ErrorAction SilentlyContinue)) {
    if (Test-Path "$devtools\cmake\bin\cmake.exe") {
        $env:PATH = "$devtools\cmake\bin;$devtools\ninja;$devtools\mingw64\bin;$env:PATH"
    } else {
        Write-Error "cmake not found. Install CMake + a C++ compiler, or restore $devtools."
    }
}

$src = $PSScriptRoot
cmake -S $src -B "$src\build" -G Ninja -DCMAKE_BUILD_TYPE=Release
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
cmake --build "$src\build"
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

Write-Host ""
Write-Host "Build OK -> $src\build\engine_sim.exe"
