# BF1BOT AI 优化版 - 检查更新（仅正式版）
param(
    [switch]$CheckOnly,
    [switch]$NonInteractive
)

$ErrorActionPreference = "Stop"
if ([Console]::IsOutputRedirected) {
    try { [Console]::OutputEncoding = [System.Text.Encoding]::UTF8 } catch {}
}

$PackageRoot = Split-Path -Parent $PSScriptRoot
$RepoOwner   = "moom1zzziii-glitch"
$RepoName    = "bf1_bot-Optimize"
$AssetPattern = "^BF1BOT-AI-.*[.]zip$"

function Write-Info([string]$Msg) { Write-Host $Msg -ForegroundColor Cyan }
function Write-Ok([string]$Msg)   { Write-Host $Msg -ForegroundColor Green }
function Write-Warn([string]$Msg) { Write-Host $Msg -ForegroundColor Yellow }
function Write-Err([string]$Msg)  { Write-Host $Msg -ForegroundColor Red }

function Convert-ToVersion([string]$Tag) {
    if ($Tag -match '^v?(\d+)\.(\d+)\.(\d+)$') {
        return [version]($Matches[1] + "." + $Matches[2] + "." + $Matches[3])
    }
    return $null
}

$LocalVersion = "0.0.0"
$VersionFile = Join-Path $PackageRoot "VERSION.txt"
if (Test-Path -LiteralPath $VersionFile -PathType Leaf) {
    foreach ($ln in Get-Content -LiteralPath $VersionFile -Encoding UTF8) {
        if ($ln -match '^\s*version\s*=\s*(\S+)') { $LocalVersion = $Matches[1] }
    }
}

Write-Host "======================================================" -ForegroundColor Cyan
Write-Host "  BF1BOT AI 优化版 - 检查更新（仅正式版）" -ForegroundColor Cyan
Write-Host "  当前版本：$LocalVersion" -ForegroundColor Cyan
Write-Host "======================================================" -ForegroundColor Cyan
Write-Host ""

try {
    [Net.ServicePointManager]::SecurityProtocol = [Net.SecurityProtocolType]::Tls12
    $headers = @{ "User-Agent" = "bf1bot-updater"; Accept = "application/vnd.github+json"; "Cache-Control" = "no-cache" }
    $url = "https://api.github.com/repos/$RepoOwner/$RepoName/releases?per_page=100"
    $releases = Invoke-RestMethod -Uri $url -Headers $headers -Method Get -TimeoutSec 30
} catch {
    Write-Err "[错误] 无法连接 GitHub 检查更新：$($_.Exception.Message)"
    Write-Err ""
    Write-Err "请检查网络，或稍后重试。本功能只读取项目 Release 列表，不会上传任何信息。"
    exit 1
}

# 只认正式版：排除 draft 与 prerelease（Preview 预览版永不参与更新）
$stable = @($releases | Where-Object {
    (-not $_.draft) -and (-not $_.prerelease) -and ($_.tag_name -match '^v?\d+\.\d+\.\d+$')
})

if ($stable.Count -eq 0) {
    Write-Warn "线上暂时没有正式版（当前发布均为 Preview 预览版）。"
    Write-Warn ""
    Write-Warn "当前版本 $LocalVersion 保持不变。"
    Write-Warn "等作者把某个版本标记为正式版后，再运行本程序即可更新。"
    exit 0
}

$best = $null
$bestVersion = $null
foreach ($r in $stable) {
    $v = Convert-ToVersion $r.tag_name
    if ($null -eq $v) { continue }
    if (($null -eq $bestVersion) -or ($v -gt $bestVersion)) {
        $best = $r
        $bestVersion = $v
    }
}

$localV = Convert-ToVersion $LocalVersion
if ($null -eq $localV) { $localV = [version]"0.0.0" }

if ($bestVersion -le $localV) {
    Write-Ok "[已是最新] 当前 $LocalVersion 已是最新正式版（线上最高正式版：$($best.tag_name)）。"
    exit 0
}

Write-Info "[发现新版本] $($best.tag_name)（当前 $LocalVersion）"
if ($best.name) { Write-Host ("  版本说明：" + $best.name) }

$asset = @($best.assets | Where-Object { $_.name -match $AssetPattern })
if ($asset.Count -eq 0) { $asset = @($best.assets | Where-Object { $_.name -like "*.zip" }) }
if ($asset.Count -eq 0) {
    Write-Err "[错误] 该正式版没有附带安装包（.zip），请联系作者。"
    exit 1
}
$asset = $asset[0]

if ($CheckOnly) {
    Write-Ok "[仅检查] 有新正式版 $($best.tag_name)，安装包约 $([Math]::Round($asset.size/1MB,1)) MB。"
    Write-Host "去掉 -CheckOnly 即可自动下载并安装。"
    exit 0
}

$tempRoot = Join-Path $env:TEMP ("bf1bot-update-" + $best.tag_name)
$zipPath = Join-Path $tempRoot $asset.name
Remove-Item -LiteralPath $tempRoot -Recurse -Force -ErrorAction SilentlyContinue
New-Item -ItemType Directory -Force -Path $tempRoot | Out-Null

Write-Info "正在下载安装包（约 $([Math]::Round($asset.size/1MB,1)) MB）..."
try {
    Invoke-WebRequest -Uri $asset.browser_download_url -OutFile $zipPath -UseBasicParsing -TimeoutSec 600
} catch {
    Write-Err "[错误] 下载失败：$($_.Exception.Message)"
    exit 1
}
if (-not (Test-Path -LiteralPath $zipPath -PathType Leaf)) {
    Write-Err "[错误] 下载后未找到安装包，请重试。"
    exit 1
}
if ($asset.size -gt 0) {
    $got = (Get-Item -LiteralPath $zipPath).Length
    if ($got -ne $asset.size) {
        Write-Err "[错误] 下载文件大小不符（期望 $($asset.size)，实际 $got），请重试。"
        exit 1
    }
}

Write-Info "正在解压..."
$extract = Join-Path $tempRoot "pkg"
New-Item -ItemType Directory -Force -Path $extract | Out-Null
try {
    Expand-Archive -LiteralPath $zipPath -DestinationPath $extract -Force
} catch {
    Write-Err "[错误] 解压失败：$($_.Exception.Message)"
    exit 1
}

$installer = Get-ChildItem -LiteralPath $extract -Recurse -Filter "一键安装.bat" -ErrorAction SilentlyContinue | Select-Object -First 1
if (-not $installer) {
    Write-Err "[错误] 解压后未找到「一键安装.bat」，安装包可能不完整。"
    exit 1
}

Write-Info "正在运行新版安装程序（会自动识别游戏目录并保留你的配置）..."
Write-Host ""
& $installer.FullName -NonInteractive
$rc = $LASTEXITCODE
Write-Host ""
if ($rc -ne 0) {
    Write-Err "[失败] 新版安装未成功（返回码 $rc），当前游戏目录保持原样。"
    Write-Err "可手动进入该目录重新运行：$($installer.DirectoryName)"
    exit $rc
}

Write-Ok "[更新完成] 已更新到 $($best.tag_name)。直接运行游戏目录的 BF1OFFLINE.exe 即可。"
Write-Host "本次更新包保留在：$tempRoot（可删除）"
exit 0
