# 编译 proxy/dinput8.dll（MSYS2 ucrt64 gcc）
# 用法（在 proxy/ 目录下）:  powershell -ExecutionPolicy Bypass -File .\build.ps1
param(
    [string]$Gcc = "C:\msys64\ucrt64\bin\gcc.exe",
    [string]$Out = "dinput8.dll"
)
if (-not (Test-Path $Gcc)) {
    $cand = (Get-Command gcc -ErrorAction SilentlyContinue)
    if ($cand) { $Gcc = $cand.Source } else { throw "gcc not found: $Gcc" }
}
Push-Location $PSScriptRoot
try {
    & $Gcc -O2 -shared -o $Out proxy.c dinput8.def -static-libgcc -lole32
    if ($LASTEXITCODE -ne 0) { throw "gcc exited with $LASTEXITCODE" }
    Write-Host ("built " + (Join-Path $PSScriptRoot $Out) + " (" + (Get-Item $Out).Length + " bytes)")
} finally { Pop-Location }
