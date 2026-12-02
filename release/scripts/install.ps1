# BF1BOT AI 补丁 v3.5-r2-test 一键安装脚本
param(
    [string]$GameDir = "",
    [switch]$NonInteractive
)

$ErrorActionPreference = "Stop"
if ([Console]::IsOutputRedirected) {
    try { [Console]::OutputEncoding = [System.Text.Encoding]::UTF8 } catch {}
}

$PackageRoot = Split-Path -Parent $PSScriptRoot
$FilesDir    = Join-Path $PackageRoot "files"
$SrcProxy    = Join-Path $FilesDir "dinput8.dll"
$SrcPatches  = Join-Path $FilesDir "bf1bot_patches.txt"
$SrcSpotIni  = Join-Path $FilesDir "bf1bot_spot.ini"
$SrcTweaks   = Join-Path $FilesDir "bf1bot_tweaks.ini"

function Write-Info([string]$Msg) { Write-Host $Msg -ForegroundColor Cyan }
function Write-Ok([string]$Msg)   { Write-Host $Msg -ForegroundColor Green }
function Write-Warn([string]$Msg) { Write-Host $Msg -ForegroundColor Yellow }
function Write-Err([string]$Msg)  { Write-Host $Msg -ForegroundColor Red }

function Test-OriginalBf1BotDll {
    param(
        [string]$Path,
        [string]$ProxySha256 = ""
    )
    if (-not (Test-Path -LiteralPath $Path -PathType Leaf)) { return $false }
    try {
        $item = Get-Item -LiteralPath $Path -ErrorAction Stop
        if ($item.Length -lt 1000000) { return $false }
        if ($ProxySha256) {
            $h = (Get-FileHash -LiteralPath $Path -Algorithm SHA256 -ErrorAction Stop).Hash
            if ($h -eq $ProxySha256) { return $false }
        }
        $fs = [System.IO.File]::OpenRead($Path)
        try {
            $br = New-Object System.IO.BinaryReader($fs)
            if ($fs.Length -lt 0x40) { return $false }
            $mz = $br.ReadUInt16()
            if ($mz -ne 0x5A4D) { return $false }
            $fs.Position = 0x3C
            $lfanew = $br.ReadInt32()
            if ($lfanew -lt 0x40 -or $lfanew -gt 0x10000) { return $false }
            if ($fs.Length -lt ($lfanew + 24 + 60)) { return $false }
            $fs.Position = $lfanew
            $peSig = $br.ReadUInt32()
            if ($peSig -ne 0x00004550) { return $false }
            $machine = $br.ReadUInt16()
            if ($machine -ne 0x8664) { return $false }
            $fs.Position = $lfanew + 22
            $chars = $br.ReadUInt16()
            if (($chars -band 0x2000) -eq 0) { return $false }
            $optMagic = $br.ReadUInt16()
            if ($optMagic -ne 0x020B) { return $false }
            $fs.Position = $lfanew + 24 + 56
            $sizeOfImage = $br.ReadUInt32()
            if ($sizeOfImage -le 0xECA368) { return $false }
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

    # 1. 解压包自身与上级目录（适配直接解压在游戏目录内的场景）
    Add-CandidateDir $candidates $RootHint
    Add-CandidateDir $candidates (Split-Path -Parent $RootHint)

    # 2. EA / Origin 注册表
    foreach ($regPath in @(
        "HKLM:\SOFTWARE\EA Games\Battlefield 1",
        "HKLM:\SOFTWARE\WOW6432Node\EA Games\Battlefield 1"
    )) {
        try {
            $props = Get-ItemProperty -LiteralPath $regPath -ErrorAction Stop
            if ($props."Install Dir") { Add-CandidateDir $candidates $props."Install Dir" }
        } catch {}
    }

    # 3. Steam 注册表与 libraryfolders.vdf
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

    # 4. 常见盘符默认目录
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

function Ensure-BackupDir([string]$GameRoot, [string]$Stamp) {
    $bk = Join-Path $GameRoot ("bf1bot_patch_backup_" + $Stamp)
    if (-not (Test-Path -LiteralPath $bk -PathType Container)) {
        [System.IO.Directory]::CreateDirectory($bk) | Out-Null
    }
    return $bk
}

Write-Host "======================================================" -ForegroundColor Cyan
Write-Host "  BF1BOT AI 补丁 v3.5-r2-test 一键安装程序" -ForegroundColor Cyan
Write-Host "  (113 条 AI 行为补丁 + 原生自动标记 + v3.5-r2-test 兼容代理)" -ForegroundColor Cyan
Write-Host "======================================================" -ForegroundColor Cyan
Write-Host ""

foreach ($req in @($SrcProxy, $SrcPatches, $SrcSpotIni, $SrcTweaks)) {
    if (-not (Test-Path -LiteralPath $req -PathType Leaf)) {
        Write-Err "[错误] 补丁包文件不完整，缺少：$req"
        Write-Err "请完整解压压缩包后再运行一键安装.bat。"
        exit 1
    }
}

$targetDir = $null
if (-not [string]::IsNullOrWhiteSpace($GameDir)) {
    $targetDir = $GameDir.Trim().Trim('"').TrimEnd('\')
} else {
    $detected = Find-BF1GameDir -RootHint $PackageRoot
    if ($NonInteractive) {
        $targetDir = $detected
    } elseif ($detected) {
        Write-Info "检测到战地1离线目录：$detected"
        $ans = Read-Host "按回车确认安装到此目录，或输入 N 手动选择目录"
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

$exePath = Join-Path $targetDir "BF1OFFLINE.exe"
if (-not (Test-Path -LiteralPath $exePath -PathType Leaf)) {
    Write-Err "[错误] 所选目录中未找到 BF1OFFLINE.exe：$targetDir"
    Write-Err "请确认你选择的是已安装原版 BF1BOT v0.3 的战地1根目录。"
    exit 1
}

$running = Get-Process -Name "BF1OFFLINE" -ErrorAction SilentlyContinue
if ($running) {
    Write-Err "[错误] 检测到 BF1OFFLINE.exe 正在运行！"
    Write-Err "请先完全退出游戏及其控制台窗口后，再重新运行安装程序。"
    exit 1
}

if (-not (Test-DirWritable $targetDir)) {
    Write-Err "[错误] 当前没有权限写入游戏目录：$targetDir"
    Write-Err "请右键点击「一键安装.bat」-> 选择「以管理员身份运行」后重试。"
    exit 1
}

$proxyHash  = (Get-FileHash -LiteralPath $SrcProxy -Algorithm SHA256).Hash
$patchHash  = (Get-FileHash -LiteralPath $SrcPatches -Algorithm SHA256).Hash
$dstBot     = Join-Path $targetDir "bf1bot.dll"
$dstProxy   = Join-Path $targetDir "dinput8.dll"
$dstPatches = Join-Path $targetDir "bf1bot_patches.txt"
$dstSpotIni = Join-Path $targetDir "bf1bot_spot.ini"
$dstTweaks  = Join-Path $targetDir "bf1bot_tweaks.ini"

$botExists  = Test-Path -LiteralPath $dstBot -PathType Leaf
$botValid   = $botExists -and (Test-OriginalBf1BotDll -Path $dstBot -ProxySha256 $proxyHash)
$dinExists  = Test-Path -LiteralPath $dstProxy -PathType Leaf
$dinValid   = $dinExists -and (Test-OriginalBf1BotDll -Path $dstProxy -ProxySha256 $proxyHash)
$stamp      = Get-Date -Format "yyyyMMdd-HHmmss"
$backupUsed = $null

if (-not $botExists -and $dinValid) {
    Write-Info "[首次安装] 检测到原版 7.5 MB dinput8.dll，正在安全改名为 bf1bot.dll..."
    Move-Item -LiteralPath $dstProxy -Destination $dstBot
} elseif ($botValid) {
    Write-Info "[升级安装] 检测到已存在的原版 bf1bot.dll（保持原模组文件不变）..."
    if ($dinExists -or (Test-Path -LiteralPath $dstPatches -PathType Leaf) -or
        (Test-Path -LiteralPath $dstSpotIni -PathType Leaf) -or (Test-Path -LiteralPath $dstTweaks -PathType Leaf)) {
        $backupUsed = Ensure-BackupDir $targetDir $stamp
        if ($dinExists) {
            if ($dinValid) {
                Move-Item -LiteralPath $dstProxy -Destination (Join-Path $backupUsed "dinput8.dll.orig_dup")
            } else {
                Copy-Item -LiteralPath $dstProxy -Destination (Join-Path $backupUsed "dinput8.dll") -Force
            }
        }
        if (Test-Path -LiteralPath $dstPatches -PathType Leaf) {
            Copy-Item -LiteralPath $dstPatches -Destination (Join-Path $backupUsed "bf1bot_patches.txt") -Force
        }
        if (Test-Path -LiteralPath $dstSpotIni -PathType Leaf) {
            Copy-Item -LiteralPath $dstSpotIni -Destination (Join-Path $backupUsed "bf1bot_spot.ini") -Force
        }
        if (Test-Path -LiteralPath $dstTweaks -PathType Leaf) {
            Copy-Item -LiteralPath $dstTweaks -Destination (Join-Path $backupUsed "bf1bot_tweaks.ini") -Force
        }
        Write-Info "已将旧版补丁文件备份至：$backupUsed"
    }
} elseif ($botExists -and -not $botValid -and $dinValid) {
    Write-Warn "[自修复] 检测到 bf1bot.dll 被误放为轻量文件，而 dinput8.dll 为原版模组，正在自动修正..."
    $backupUsed = Ensure-BackupDir $targetDir $stamp
    Move-Item -LiteralPath $dstBot -Destination (Join-Path $backupUsed "bf1bot.dll.invalid_replaced")
    Move-Item -LiteralPath $dstProxy -Destination $dstBot
} else {
    Write-Err "[错误] 未在目录中检测到原版 BF1BOT v0.3 模组（约 7.5 MB 的原版 dinput8.dll 或 bf1bot.dll）："
    Write-Err "       $targetDir"
    Write-Err ""
    Write-Err "请先按以下步骤准备前置环境，再运行本安装程序："
    Write-Err "  1. 下载并安装原版 BF1BOT_3779779 Pre-Alpha v0.3 模组到游戏根目录；"
    Write-Err "  2. 确认目录内存在原版约 7.5 MB 的 dinput8.dll（或已改名的 bf1bot.dll）；"
    Write-Err "  3. 重新运行「一键安装.bat」（本修改版补丁不含原版闭源 DLL）。"
    exit 1
}

Copy-Item -LiteralPath $SrcProxy -Destination $dstProxy -Force
Copy-Item -LiteralPath $SrcPatches -Destination $dstPatches -Force
if (Test-Path -LiteralPath $dstSpotIni -PathType Leaf) {
    Write-Info "保留你原有的自动标记配置文件：bf1bot_spot.ini"
} else {
    Copy-Item -LiteralPath $SrcSpotIni -Destination $dstSpotIni -Force
}

if (Test-Path -LiteralPath $dstTweaks -PathType Leaf) {
    Write-Info "保留你原有的玩法配置文件：bf1bot_tweaks.ini"
} else {
    Copy-Item -LiteralPath $SrcTweaks -Destination $dstTweaks -Force
}

foreach ($f in @($dstProxy, $dstPatches, $dstSpotIni, $dstTweaks)) {
    Unblock-File -LiteralPath $f -ErrorAction SilentlyContinue
}

# 安装后完整性核验
$okBot     = Test-OriginalBf1BotDll -Path $dstBot -ProxySha256 $proxyHash
$okProxy   = (Test-Path -LiteralPath $dstProxy -PathType Leaf) -and ((Get-FileHash -LiteralPath $dstProxy -Algorithm SHA256).Hash -eq $proxyHash)
$okPatches = (Test-Path -LiteralPath $dstPatches -PathType Leaf) -and ((Get-FileHash -LiteralPath $dstPatches -Algorithm SHA256).Hash -eq $patchHash)
$okSpotIni = Test-Path -LiteralPath $dstSpotIni -PathType Leaf
$okTweaks  = Test-Path -LiteralPath $dstTweaks -PathType Leaf

if (-not ($okBot -and $okProxy -and $okPatches -and $okSpotIni -and $okTweaks)) {
    Write-Err "[错误] 安装后文件核验未通过，请检查杀毒软件拦截或磁盘空间后重试。"
    exit 1
}

Write-Host ""
Write-Ok "======================================================"
Write-Ok "  [安装成功] BF1BOT AI 补丁 v3.5-r2-test 已部署完成！"
Write-Ok "======================================================"
Write-Host "游戏目录：$targetDir"
Write-Host "  - bf1bot.dll         (原版模组本体，已就绪)"
Write-Host "  - dinput8.dll        (v3.5-r2-test 热补丁代理，SHA-256 校验通过)"
Write-Host "  - bf1bot_patches.txt (113 条 AI 补丁表，SHA-256 校验通过)"
Write-Host "  - bf1bot_spot.ini    (自动标记开关)"
Write-Host "  - bf1bot_tweaks.ini  (投掷与载具接近设置)"
if ($backupUsed) {
    Write-Host "  - 旧版备份目录：$backupUsed"
}
Write-Host ""
Write-Host "使用方法：直接运行游戏目录下的 BF1OFFLINE.exe（进局后在聊天栏输入 !setbot 数量）。"
Write-Host "验证生效：启动后可查看游戏目录 bf1bot_patch.log，正常应包含："
Write-Host "          patch summary: ok=113 fail=0 skipped=0"
Write-Host "          spot_hooks installed=3"
Write-Host "          vehicle_hooks installed=2 / v35_hooks installed=11"
Write-Host "          spot_engine ready native_active=0x153DC00"
exit 0
