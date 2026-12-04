# BF1BOT AI 优化版 - 用本地安装包更新（不需要联网）
param(
    [string]$ZipPath,
    [switch]$NonInteractive
)

$ErrorActionPreference = "Stop"
if ([Console]::IsOutputRedirected) {
    try { [Console]::OutputEncoding = [System.Text.Encoding]::UTF8 } catch {}
}

function Write-Info([string]$Msg) { Write-Host $Msg -ForegroundColor Cyan }
function Write-Ok([string]$Msg)   { Write-Host $Msg -ForegroundColor Green }
function Write-Warn([string]$Msg) { Write-Host $Msg -ForegroundColor Yellow }
function Write-Err([string]$Msg)  { Write-Host $Msg -ForegroundColor Red }

$PackageRoot = Split-Path -Parent $PSScriptRoot
$current = "未知"
$versionFile = Join-Path $PackageRoot "VERSION.txt"
if (Test-Path -LiteralPath $versionFile -PathType Leaf) {
    foreach ($ln in Get-Content -LiteralPath $versionFile -Encoding UTF8) {
        if ($ln -match '^\s*version\s*=\s*(\S+)') { $current = $Matches[1] }
    }
}

Write-Host "======================================================" -ForegroundColor Cyan
Write-Host "  BF1BOT AI 优化版 - 本地安装包更新" -ForegroundColor Cyan
Write-Host "  当前版本：$current" -ForegroundColor Cyan
Write-Host "======================================================" -ForegroundColor Cyan
Write-Host ""

if (-not $ZipPath) {
    $candidates = @()
    foreach ($dir in @($PackageRoot, (Join-Path ([Environment]::GetFolderPath("Desktop")) ""), $PackageRoot)) {
        if (-not $dir -or -not (Test-Path -LiteralPath $dir -PathType Container)) { continue }
        $candidates += Get-ChildItem -LiteralPath $dir -Filter "BF1BOT-AI-*.zip" -File -ErrorAction SilentlyContinue
    }
    $candidates = @($candidates | Sort-Object LastWriteTime -Descending)
    if ($candidates.Count -eq 0) {
        Write-Err "[错误] 没找到安装包。请把 BF1BOT-AI-*.zip 放到本文件夹，或把 zip 直接拖到这个 bat 上。"
        exit 1
    }
    $ZipPath = $candidates[0].FullName
    Write-Info ("使用安装包：" + $ZipPath)
    if ($candidates.Count -gt 1) { Write-Host ("  （同目录还有 " + ($candidates.Count - 1) + " 个更旧的包，默认用最新的）") }
}

if (-not (Test-Path -LiteralPath $ZipPath -PathType Leaf)) {
    Write-Err ("[错误] 找不到文件：" + $ZipPath)
    exit 1
}
$ZipPath = (Resolve-Path -LiteralPath $ZipPath).Path

$tempRoot = Join-Path $env:TEMP ("bf1bot-local-" + [Guid]::NewGuid().ToString("N").Substring(0,8))
$extract = Join-Path $tempRoot "pkg"
New-Item -ItemType Directory -Force -Path $extract | Out-Null

Write-Info "正在解压安装包..."
try {
    Expand-Archive -LiteralPath $ZipPath -DestinationPath $extract -Force
} catch {
    Write-Err ("[错误] 解压失败：" + $_.Exception.Message)
    Write-Err "请确认下载完整（大小应与发布页一致），或换一个压缩包。"
    exit 1
}

$installer = Get-ChildItem -LiteralPath $extract -Recurse -Filter "一键安装.bat" -ErrorAction SilentlyContinue | Select-Object -First 1
if (-not $installer) {
    Write-Err "[错误] 压缩包里没有「一键安装.bat」，可能不是本项目安装包，或下载不完整。"
    exit 1
}

$newVersion = "未知"
$pkgVersion = Join-Path $installer.DirectoryName "VERSION.txt"
if (Test-Path -LiteralPath $pkgVersion -PathType Leaf) {
    foreach ($ln in Get-Content -LiteralPath $pkgVersion -Encoding UTF8) {
        if ($ln -match '^\s*version\s*=\s*(\S+)') { $newVersion = $Matches[1] }
    }
}
Write-Info ("安装包版本：" + $newVersion + "（当前 " + $current + "）")
Write-Host ""
Write-Info "正在运行安装程序（会自动识别游戏目录并保留你的配置）..."
Write-Host ""
& $installer.FullName -NonInteractive
$rc = $LASTEXITCODE
Write-Host ""
if ($rc -ne 0) {
    Write-Err ("[失败] 安装未成功（返回码 " + $rc + "）。可手动进入该目录重新运行：" + $installer.DirectoryName)
    exit $rc
}
Write-Ok ("[更新完成] 已更新到 " + $newVersion + "。直接运行游戏目录的 BF1OFFLINE.exe 即可。")
Write-Host ("解压目录保留在：" + $tempRoot + "（可删除）")
exit 0
