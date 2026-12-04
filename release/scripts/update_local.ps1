# 校验官方 ZIP 以及同目录的 SHA256SUMS.txt 后执行本地更新。
param(
    [string]$ZipPath,
    [switch]$NonInteractive,
    [switch]$DryRun,
    [ValidateSet("auto", "stable", "alpha", "beta", "rc")][string]$Channel = "auto",
    [string]$GameDir
)
$ErrorActionPreference = "Stop"
if ([Console]::IsOutputRedirected) { [Console]::OutputEncoding = [Text.UTF8Encoding]::new($false) }
$python = Join-Path (Split-Path -Parent $PSScriptRoot) "gui\runtime\python.exe"
if (-not (Test-Path -LiteralPath $python -PathType Leaf)) {
    Write-Host "[错误] 缺少随包 Python。请完整解压发行包。" -ForegroundColor Red
    exit 1
}
$arguments = @("-I", "-B", "-X", "utf8", (Join-Path $PSScriptRoot "update_release.py"), "local", "--channel", $Channel.ToLowerInvariant())
$desktop = [Environment]::GetFolderPath([Environment+SpecialFolder]::DesktopDirectory)
if ($desktop) { $arguments += @("--desktop", $desktop) }
if ($ZipPath) { $arguments += @("--zip", [IO.Path]::GetFullPath($ZipPath)) }
if ($NonInteractive) { $arguments += "--non-interactive" }
if ($DryRun) { $arguments += "--dry-run" }
if ($GameDir) { $arguments += @("--game-dir", [IO.Path]::GetFullPath($GameDir)) }
& $python @arguments
exit $LASTEXITCODE
