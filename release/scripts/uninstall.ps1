# BF1BOT AI 补丁 一键卸载还原脚本
param(
    [string]$GameDir = "",
    [switch]$NonInteractive
)

$ErrorActionPreference = "Stop"
if ([Console]::IsOutputRedirected) {
    try { [Console]::OutputEncoding = [System.Text.Encoding]::UTF8 } catch {}
}

$PackageRoot = Split-Path -Parent $PSScriptRoot

function Write-Info([string]$Msg) { Write-Host $Msg -ForegroundColor Cyan }
function Write-Ok([string]$Msg)   { Write-Host $Msg -ForegroundColor Green }
function Write-Warn([string]$Msg) { Write-Host $Msg -ForegroundColor Yellow }
function Write-Err([string]$Msg)  { Write-Host $Msg -ForegroundColor Red }

function Test-OriginalBf1BotDll {
    param([string]$Path)
    if (-not (Test-Path -LiteralPath $Path -PathType Leaf)) { return $false }
    try {
        $item = Get-Item -LiteralPath $Path -ErrorAction Stop
        if ($item.Length -lt 1000000) { return $false }
        $fs = [System.IO.File]::OpenRead($Path)
        try {
            $br = New-Object System.IO.BinaryReader($fs)
            if ($fs.Length -lt 0x40) { return $false }
            if ($br.ReadUInt16() -ne 0x5A4D) { return $false }
            $fs.Position = 0x3C
            $lfanew = $br.ReadInt32()
            if ($lfanew -lt 0x40 -or $lfanew -gt 0x10000) { return $false }
            if ($fs.Length -lt ($lfanew + 24 + 60)) { return $false }
            $fs.Position = $lfanew
            if ($br.ReadUInt32() -ne 0x00004550) { return $false }
            if ($br.ReadUInt16() -ne 0x8664) { return $false }
            $fs.Position = $lfanew + 22
            if (($br.ReadUInt16() -band 0x2000) -eq 0) { return $false }
            if ($br.ReadUInt16() -ne 0x020B) { return $false }
            $fs.Position = $lfanew + 24 + 56
            if ($br.ReadUInt32() -le 0xECA368) { return $false }
            return $true
        } finally {
            $fs.Dispose()
        }
    } catch {
        return $false
    }
}

function Add-CandidateDir([System.Collections.Generic.List[string]]$List, [string]$Candidate) {
    if ([string]::IsNullOrWhiteSpace($Candidate)) { return }
    $clean = $Candidate.Trim().Trim('"').TrimEnd('\', '/')
    if (-not $clean) { return }
    foreach ($existing in $List) {
        if ($existing.Equals($clean, [System.StringComparison]::OrdinalIgnoreCase)) { return }
    }
    $List.Add($clean)
}

function Find-BF1GameDir {
    param([string]$RootHint)
    $candidates = New-Object 'System.Collections.Generic.List[string]'

    Add-CandidateDir $candidates $RootHint
    Add-CandidateDir $candidates (Split-Path -Parent $RootHint)

    foreach ($regPath in @(
        "HKLM:\SOFTWARE\EA Games\Battlefield 1",
        "HKLM:\SOFTWARE\WOW6432Node\EA Games\Battlefield 1"
    )) {
        try {
            $props = Get-ItemProperty -LiteralPath $regPath -ErrorAction Stop
            if ($props."Install Dir") { Add-CandidateDir $candidates $props."Install Dir" }
        } catch {}
    }

    $steamRoots = New-Object 'System.Collections.Generic.List[string]'
    foreach ($regInfo in @(
        @{ Path = "HKCU:\Software\Valve\Steam"; Key = "SteamPath" },
        @{ Path = "HKLM:\SOFTWARE\WOW6432Node\Valve\Steam"; Key = "InstallPath" },
        @{ Path = "HKLM:\SOFTWARE\Valve\Steam"; Key = "InstallPath" }
    )) {
        try {
            $props = Get-ItemProperty -LiteralPath $regInfo.Path -ErrorAction Stop
            $val = $props.($regInfo.Key)
            if ($val) {
                $norm = ($val -replace '/', '\').TrimEnd('\')
                Add-CandidateDir $steamRoots $norm
            }
        } catch {}
    }
    foreach ($sr in $steamRoots) {
        Add-CandidateDir $candidates (Join-Path $sr "steamapps\common\Battlefield 1")
        $vdf = Join-Path $sr "steamapps\libraryfolders.vdf"
        if (Test-Path -LiteralPath $vdf -PathType Leaf) {
            try {
                $content = Get-Content -LiteralPath $vdf -Raw -Encoding UTF8
                $regexMatches = [regex]::Matches($content, '"path"\s+"([^"]+)"')
                foreach ($m in $regexMatches) {
                    $lib = ($m.Groups[1].Value -replace '\\\\', '\').TrimEnd('\')
                    Add-CandidateDir $candidates (Join-Path $lib "steamapps\common\Battlefield 1")
                }
            } catch {}
        }
    }

    foreach ($drv in @("C", "D", "E", "F", "G", "H")) {
        $root = "${drv}:\"
        if (Test-Path -LiteralPath $root) {
            Add-CandidateDir $candidates "${drv}:\SteamLibrary\steamapps\common\Battlefield 1"
            Add-CandidateDir $candidates "${drv}:\Program Files (x86)\Steam\steamapps\common\Battlefield 1"
            Add-CandidateDir $candidates "${drv}:\Program Files\EA Games\Battlefield 1"
            Add-CandidateDir $candidates "${drv}:\Program Files (x86)\Origin Games\Battlefield 1"
            Add-CandidateDir $candidates "${drv}:\Origin Games\Battlefield 1"
            Add-CandidateDir $candidates "${drv}:\EA Games\Battlefield 1"
            Add-CandidateDir $candidates "${drv}:\Games\Battlefield 1"
        }
    }

    foreach ($dir in $candidates) {
        if (Test-Path -LiteralPath (Join-Path $dir "BF1OFFLINE.exe") -PathType Leaf) {
            return $dir
        }
    }
    return $null
}

function Select-GameDirManually {
    $owner = $null
    try {
        Add-Type -AssemblyName System.Windows.Forms -ErrorAction Stop
        $dlg = New-Object System.Windows.Forms.OpenFileDialog
        $dlg.Title = "请选择战地1游戏目录中的 BF1OFFLINE.exe"
        $dlg.Filter = "BF1OFFLINE.exe|BF1OFFLINE.exe|可执行文件 (*.exe)|*.exe"
        $dlg.CheckFileExists = $true
        $dlg.Multiselect = $false
        $owner = New-Object System.Windows.Forms.Form
        $owner.TopMost = $true
        if ($dlg.ShowDialog($owner) -eq [System.Windows.Forms.DialogResult]::OK) {
            return (Split-Path -Parent $dlg.FileName)
        }
    } catch {
    } finally {
        if ($owner) { $owner.Dispose() }
    }

    $typed = Read-Host "请直接粘贴游戏根目录路径（直接回车取消退出）"
    if ([string]::IsNullOrWhiteSpace($typed)) { return $null }
    return $typed.Trim().Trim('"').TrimEnd('\')
}

function Test-DirWritable([string]$Dir) {
    $probe = Join-Path $Dir (".bf1bot_write_test_" + [guid]::NewGuid().ToString("N") + ".tmp")
    try {
        [System.IO.File]::WriteAllBytes($probe, [byte[]]@(0))
        Remove-Item -LiteralPath $probe -Force -ErrorAction SilentlyContinue
        return $true
    } catch {
        return $false
    }
}

Write-Host "======================================================" -ForegroundColor Cyan
Write-Host "  BF1BOT AI 补丁 一键卸载还原程序" -ForegroundColor Cyan
Write-Host "======================================================" -ForegroundColor Cyan
Write-Host ""

$targetDir = $null
if (-not [string]::IsNullOrWhiteSpace($GameDir)) {
    $targetDir = $GameDir.Trim().Trim('"').TrimEnd('\')
} else {
    $detected = Find-BF1GameDir -RootHint $PackageRoot
    if ($NonInteractive) {
        $targetDir = $detected
    } elseif ($detected) {
        Write-Info "检测到战地1离线目录：$detected"
        $ans = Read-Host "按回车确认还原此目录，或输入 N 手动选择目录"
        if ([string]::IsNullOrWhiteSpace($ans) -or $ans.Trim().Equals("Y", [System.StringComparison]::OrdinalIgnoreCase)) {
            $targetDir = $detected
        } else {
            $targetDir = Select-GameDirManually
        }
    } else {
        Write-Warn "未自动检测到战地1游戏目录，请在弹出窗口中选择 BF1OFFLINE.exe..."
        $targetDir = Select-GameDirManually
    }
}

if ([string]::IsNullOrWhiteSpace($targetDir) -or -not (Test-Path -LiteralPath $targetDir -PathType Container)) {
    Write-Err "[取消] 未指定有效的战地1游戏目录。"
    exit 1
}

if (-not (Test-Path -LiteralPath (Join-Path $targetDir "BF1OFFLINE.exe") -PathType Leaf)) {
    Write-Err "[错误] 所选目录中未找到 BF1OFFLINE.exe：$targetDir"
    exit 1
}

$VersionMarker = Join-Path $targetDir "bf1bot_patch_version.txt"
if (Test-Path -LiteralPath $VersionMarker -PathType Leaf) {
    foreach ($ln in Get-Content -LiteralPath $VersionMarker -Encoding UTF8) {
        if ($ln -match '^\s*version\s*=\s*(\S+)') { Write-Info "[卸载] 当前安装版本：$($Matches[1])" }
    }
}
if (Get-Process -Name "BF1OFFLINE" -ErrorAction SilentlyContinue) {
    Write-Err "[错误] 检测到 BF1OFFLINE.exe 正在运行，请先完全退出游戏后再执行还原。"
    exit 1
}

if (-not (Test-DirWritable $targetDir)) {
    Write-Err "[错误] 当前没有权限写入游戏目录：$targetDir"
    Write-Err "请右键点击「一键卸载还原.bat」-> 选择「以管理员身份运行」后重试。"
    exit 1
}

$dstBot     = Join-Path $targetDir "bf1bot.dll"
$dstProxy   = Join-Path $targetDir "dinput8.dll"
$dstPatches = Join-Path $targetDir "bf1bot_patches.txt"
$dstSpotIni = Join-Path $targetDir "bf1bot_spot.ini"
$dstTweaks  = Join-Path $targetDir "bf1bot_tweaks.ini"
$dstLog     = Join-Path $targetDir "bf1bot_patch.log"

$botExists = Test-Path -LiteralPath $dstBot -PathType Leaf
$botValid  = $botExists -and (Test-OriginalBf1BotDll -Path $dstBot)
$dinExists = Test-Path -LiteralPath $dstProxy -PathType Leaf
$dinValid  = $dinExists -and (Test-OriginalBf1BotDll -Path $dstProxy)

if ($botValid) {
    if ($dinExists) {
        if ($dinValid) {
            $dup = Join-Path $targetDir ("dinput8.dll.before_restore_" + (Get-Date -Format "yyyyMMdd-HHmmss"))
            Move-Item -LiteralPath $dstProxy -Destination $dup
            Write-Warn "原 dinput8.dll 也是大体积模组，已先备份至：$dup"
        } else {
            Remove-Item -LiteralPath $dstProxy -Force
        }
    }
    Move-Item -LiteralPath $dstBot -Destination $dstProxy
    foreach ($extra in @($dstPatches, $dstSpotIni, $dstTweaks, $dstLog)) {
        if (Test-Path -LiteralPath $extra -PathType Leaf) {
            Remove-Item -LiteralPath $extra -Force
        }

    }
    if (-not (Test-OriginalBf1BotDll -Path $dstProxy)) {
        Write-Err "[错误] 还原后 dinput8.dll 校验失败，请检查目录状态：$targetDir"
        exit 1
    }
    $versionMarker = Join-Path $targetDir "bf1bot_patch_version.txt"
    if (Test-Path -LiteralPath $versionMarker -PathType Leaf) { Remove-Item -LiteralPath $versionMarker -Force -ErrorAction SilentlyContinue }
    Write-Ok "======================================================"
    Write-Ok "  [还原成功] 已恢复为原版 BF1BOT v0.3 模组！"
    Write-Ok "======================================================"
    Write-Host "游戏目录：$targetDir"
    Write-Host "  - dinput8.dll 已恢复为原版约 7.5 MB 模组"
    Write-Host "  - 已清理 bf1bot_patches.txt / bf1bot_spot.ini / bf1bot_tweaks.ini / bf1bot_patch.log"
    exit 0
} elseif (-not $botExists -and $dinValid) {
    foreach ($extra in @($dstPatches, $dstSpotIni, $dstTweaks, $dstLog)) {
        if (Test-Path -LiteralPath $extra -PathType Leaf) {
            Remove-Item -LiteralPath $extra -Force
        }
    }
    Write-Ok "[提示] 当前目录中的 dinput8.dll 已经是原版约 7.5 MB 模组，已清理残留配置。"
    exit 0
} else {
    Write-Err "[错误] 目录状态异常，无法安全确认原版模组位置，为防止误删已中止操作："
    Write-Err "       $targetDir"
    Write-Err "请人工核对目录内的 bf1bot.dll 与 dinput8.dll 文件大小后处理。"
    exit 1
}
