$ErrorActionPreference = "Stop"

Set-Location -LiteralPath $PSScriptRoot

$bin = "C:\msys64\mingw64\bin"
$gcc = Join-Path $bin "gcc.exe"
if (Test-Path -LiteralPath $gcc) {
    $env:PATH = "$bin;$env:PATH"
} else {
    $gcc = "gcc"
}

Write-Host "Compilando con: $gcc"
& $gcc -std=c11 -O2 -Wall -Wextra -o prestamos.exe main.c model.c storage.c json.c tui.c -static -lm

if ($LASTEXITCODE -eq 0) {
    Write-Host "OK: prestamos.exe generado"
} else {
    Write-Host "Fallo la compilacion (codigo $LASTEXITCODE)"
    exit $LASTEXITCODE
}
