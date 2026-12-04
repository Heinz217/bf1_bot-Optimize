# 使用本包内的 Python、SemVer 规则及 GitHub 官方发行校验值检查更新。
param(
    [switch]$CheckOnly,
    [switch]$NonInteractive,
    [switch]$NoMirror,
    [switch]$ForceMirror,
    [switch]$DryRun,
    [string]$Tag,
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
$arguments = @("-I", "-B", "-X", "utf8", (Join-Path $PSScriptRoot "update_release.py"), "online", "--channel", $Channel.ToLowerInvariant())
if ($CheckOnly) { $arguments += "--check-only" }
if ($NonInteractive) { $arguments += "--non-interactive" }
if ($NoMirror) { $arguments += "--no-mirror" }
if ($ForceMirror) { $arguments += "--force-mirror" }
if ($DryRun) { $arguments += "--dry-run" }
if ($Tag) { $arguments += @("--tag", $Tag) }
if ($GameDir) { $arguments += @("--game-dir", [IO.Path]::GetFullPath($GameDir)) }
& $python @arguments
exit $LASTEXITCODE
