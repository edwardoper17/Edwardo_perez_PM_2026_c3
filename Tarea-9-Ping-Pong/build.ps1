$ErrorActionPreference = "Stop"

$mingw = "C:\msys64\mingw64"
$gcc = Join-Path $mingw "bin\gcc.exe"

if (-not (Test-Path $gcc)) {
    throw "No se encontro gcc en $gcc. Instala MSYS2 con mingw-w64-gcc y mingw-w64-ncurses."
}

$env:PATH = (Join-Path $mingw "bin") + ";" + $env:PATH

$root = $PSScriptRoot
$out = Join-Path $root "pingpong.exe"

& $gcc -std=c11 -O2 -DNCURSES_STATIC -static-libgcc `
    -I"$mingw\include" `
    (Join-Path $root "pingpong.c") `
    "-Wl,-Bstatic" "-lncursesw" "-Wl,-Bdynamic" `
    -o $out

if ($LASTEXITCODE -ne 0) {
    throw "Fallo la compilacion."
}

Write-Host "Compilado: $out" -ForegroundColor Green
Write-Host "Ejecuta:  .\pingpong.exe" -ForegroundColor Green
