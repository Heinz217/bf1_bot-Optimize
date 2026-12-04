# BF1BOT AI 优化版 - 检查更新（仅正式版；直连失败自动走镜像）
param(
    [switch]$CheckOnly,
    [switch]$NonInteractive,
    [switch]$NoMirror,
    [switch]$ForceMirror,
    [switch]$DryRun,
    [string]$Tag
)

$ErrorActionPreference = "Stop"
if ([Console]::IsOutputRedirected) {
    try { [Console]::OutputEncoding = [System.Text.Encoding]::UTF8 } catch {}
}

$PackageRoot  = Split-Path -Parent $PSScriptRoot
$RepoOwner    = "moom1zzziii-glitch"
$RepoName     = "bf1_bot-Optimize"
$AssetPattern = "^BF1BOT-AI-.*[.]zip$"
$ApiUrl       = "https://api.github.com/repos/" + $RepoOwner + "/" + $RepoName + "/releases?per_page=100"
$ReleasesPage = "https://github.com/" + $RepoOwner + "/" + $RepoName + "/releases"
$MirrorFile   = Join-Path $PSScriptRoot "update_mirrors.txt"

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

function Read-Mirrors([string]$Section) {
    $list = New-Object System.Collections.ArrayList
    if (-not (Test-Path -LiteralPath $MirrorFile -PathType Leaf)) { return @() }
    $inSection = $false
    foreach ($line in Get-Content -LiteralPath $MirrorFile -Encoding UTF8) {
        $t = $line.Trim()
        if ($t -eq "" -or $t.StartsWith("#")) { continue }
        if ($t -match '^\[(.+)\]$') {
            $inSection = ($Matches[1].Trim().ToLower() -eq $Section.ToLower())
            continue
        }
        if ($inSection -and $t.Contains("{url}")) { [void]$list.Add($t) }
    }
    return $list.ToArray()
}

function Get-MirrorLabel([string]$Template) {
    try { return "镜像 " + ([Uri]($Template.Replace("{url}", "https://github.com/"))).Host } catch { return "镜像" }
}

function Show-ManualHelp([string]$Reason) {
    Write-Err ""
    Write-Err ("[网络受限] " + $Reason)
    Write-Err "自动更新连不上，可以手动更新（不需要 VPN）："
    Write-Host ""
    Write-Host "  1) 浏览器打开发布页（打不开就用第 2 条的镜像）：" -ForegroundColor White
    Write-Host ("     " + $ReleasesPage) -ForegroundColor White
    Write-Host "  2) 镜像发布页（复制到浏览器）：" -ForegroundColor White
    Write-Host ("     https://ghfast.top/" + $ReleasesPage) -ForegroundColor White
    Write-Host ("     https://gh-proxy.com/" + $ReleasesPage) -ForegroundColor White
    Write-Host "  3) 下载最新正式版的 BF1BOT-AI-*.zip" -ForegroundColor White
    Write-Host "  4) 解压后双击里面的「一键安装.bat」覆盖安装（会保留你的配置）" -ForegroundColor White
    Write-Host ""
    Write-Host "  更省事：把别人下好的 zip 放到本文件夹，双击「一键更新-本地包.bat」。" -ForegroundColor White
    Write-Host ""
}

function Test-PackageZip([string]$Path, [string]$ExpectVersion) {
    try {
        Add-Type -AssemblyName System.IO.Compression.FileSystem -ErrorAction SilentlyContinue
        $zip = [System.IO.Compression.ZipFile]::OpenRead($Path)
        try {
            $versionEntry = $zip.Entries | Where-Object { $_.FullName -match '(^|[\\/])VERSION\.txt$' } | Select-Object -First 1
            $installerEntry = $zip.Entries | Where-Object { $_.FullName -match '一键安装\.bat$' } | Select-Object -First 1
            if (-not $versionEntry -or -not $installerEntry) { return $false }
            $reader = New-Object System.IO.StreamReader($versionEntry.Open())
            $text = $reader.ReadToEnd()
            $reader.Close()
            if ($text -notmatch ('(?m)^\s*version\s*=\s*' + [regex]::Escape($ExpectVersion) + '\s*$')) { return $false }
            return $true
        } finally { $zip.Dispose() }
    } catch { return $false }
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
    try { [Net.ServicePointManager]::DefaultConnectionLimit = 8 } catch {}
} catch {}

$attempts = New-Object System.Collections.ArrayList
if (-not $ForceMirror) { [void]$attempts.Add(@{ Name = "直连"; Url = $ApiUrl }) }
if (-not $NoMirror) {
    foreach ($m in (Read-Mirrors "api")) {
        [void]$attempts.Add(@{ Name = (Get-MirrorLabel $m); Url = $m.Replace("{url}", $ApiUrl) })
    }
}
if ($attempts.Count -eq 0) { [void]$attempts.Add(@{ Name = "直连"; Url = $ApiUrl }) }

$releases = $null
$usedSource = $null
foreach ($a in $attempts) {
    Write-Info ("正在检查更新（" + $a.Name + "）...")
    try {
        $headers = @{ "User-Agent" = "bf1bot-updater"; Accept = "application/vnd.github+json"; "Cache-Control" = "no-cache" }
        $result = Invoke-RestMethod -Uri $a.Url -Headers $headers -Method Get -TimeoutSec 25
        if ($result) { $releases = @($result); $usedSource = $a.Name; break }
    } catch {
        Write-Warn ("  " + $a.Name + " 失败：" + $_.Exception.Message)
    }
}

if ($null -eq $releases) {
    Show-ManualHelp "所有更新地址都连不上。"
    exit 3
}

Write-Ok ("连接成功（" + $usedSource + "）。")

if ($Tag) {
    $best = $releases | Where-Object { $_.tag_name -eq $Tag } | Select-Object -First 1
    if (-not $best) {
        Write-Err ("[错误] 线上找不到版本 " + $Tag + "。")
        exit 1
    }
    $bestVersion = Convert-ToVersion $best.tag_name
} else {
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
        if (($null -eq $bestVersion) -or ($v -gt $bestVersion)) { $best = $r; $bestVersion = $v }
    }
}

$localV = Convert-ToVersion $LocalVersion
if ($null -eq $localV) { $localV = [version]"0.0.0" }

if (-not $Tag -and $bestVersion -le $localV) {
    Write-Ok ("[已是最新] 当前 " + $LocalVersion + " 已是最新正式版（线上最高正式版：" + $best.tag_name + "）。")
    exit 0
}

Write-Info ("[发现新版本] " + $best.tag_name + "（当前 " + $LocalVersion + "）")
if ($best.name) { Write-Host ("  版本说明：" + $best.name) }

$asset = @($best.assets | Where-Object { $_.name -match $AssetPattern })
if ($asset.Count -eq 0) { $asset = @($best.assets | Where-Object { $_.name -like "*.zip" }) }
if ($asset.Count -eq 0) {
    Write-Err "[错误] 该版本没有附带安装包（.zip），请联系作者。"
    exit 1
}
$asset = $asset[0]

if ($CheckOnly) {
    Write-Ok ("[仅检查] 有新正式版 " + $best.tag_name + "，安装包约 " + [Math]::Round($asset.size/1MB,1) + " MB。")
    Write-Host "去掉 -CheckOnly 即可自动下载并安装。"
    exit 0
}

$tempRoot = Join-Path $env:TEMP ("bf1bot-update-" + $best.tag_name)
$zipPath = Join-Path $tempRoot $asset.name
Remove-Item -LiteralPath $tempRoot -Recurse -Force -ErrorAction SilentlyContinue
New-Item -ItemType Directory -Force -Path $tempRoot | Out-Null

$sources = New-Object System.Collections.ArrayList
if (-not $ForceMirror) { [void]$sources.Add(@{ Name = "直连"; Url = $asset.browser_download_url }) }
if (-not $NoMirror) {
    foreach ($m in (Read-Mirrors "download")) {
        [void]$sources.Add(@{ Name = (Get-MirrorLabel $m); Url = $m.Replace("{url}", $asset.browser_download_url) })
    }
}
if ($sources.Count -eq 0) { [void]$sources.Add(@{ Name = "直连"; Url = $asset.browser_download_url }) }

$expectVersion = $asset.name -replace '^BF1BOT-AI-', '' -replace '\.zip$', ''
$downloaded = $false
foreach ($s in $sources) {
    $part = $zipPath + ".part"
    Remove-Item -LiteralPath $part -Force -ErrorAction SilentlyContinue
    try {
        Write-Info ("正在下载安装包（" + $s.Name + "，约 " + [Math]::Round($asset.size/1MB,1) + " MB）...")
        Invoke-WebRequest -Uri $s.Url -OutFile $part -UseBasicParsing -TimeoutSec 900
        if ($asset.size -gt 0) {
            $got = (Get-Item -LiteralPath $part).Length
            if ($got -ne $asset.size) { throw ("文件大小不符（期望 " + $asset.size + "，实际 " + $got + "）") }
        }
        if (-not (Test-PackageZip $part $expectVersion)) { throw "下载到的压缩包校验失败（VERSION 或安装脚本缺失）" }
        Move-Item -LiteralPath $part -Destination $zipPath -Force
        $downloaded = $true
        Write-Ok ("下载完成（来源：" + $s.Name + "）。")
        break
    } catch {
        Write-Warn ("  " + $s.Name + " 下载失败：" + $_.Exception.Message)
        Remove-Item -LiteralPath $part -Force -ErrorAction SilentlyContinue
    }
}
if (-not $downloaded) {
    Show-ManualHelp "下载安装包失败。"
    exit 3
}

if ($DryRun) {
    Write-Ok ("[试运行] 安装包已下载并通过校验：" + $zipPath)
    Write-Host "去掉 -DryRun 才会真正解压并安装。"
    exit 0
}

Write-Info "正在解压..."
$extract = Join-Path $tempRoot "pkg"
New-Item -ItemType Directory -Force -Path $extract | Out-Null
try {
    Expand-Archive -LiteralPath $zipPath -DestinationPath $extract -Force
} catch {
    Write-Err ("[错误] 解压失败：" + $_.Exception.Message)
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
    Write-Err ("[失败] 新版安装未成功（返回码 " + $rc + "），当前游戏目录保持原样。")
    Write-Err ("可手动进入该目录重新运行：" + $installer.DirectoryName)
    exit $rc
}

Write-Ok ("[更新完成] 已更新到 " + $best.tag_name + "。直接运行游戏目录的 BF1OFFLINE.exe 即可。")
Write-Host ("本次更新包保留在：" + $tempRoot + "（可删除）")
exit 0
