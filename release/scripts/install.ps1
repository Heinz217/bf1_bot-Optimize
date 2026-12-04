# BF1BOT AI 补丁 v3.5-r3 一键安装脚本
param(
    [string]$GameDir = "",
    [switch]$NonInteractive,
    [switch]$DetectOnly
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
$VersionFile = Join-Path $PackageRoot "VERSION.txt"
$PkgVersion  = "3.6.15"
$PkgPatches  = 113
$PkgTotal    = 119
if (Test-Path -LiteralPath $VersionFile -PathType Leaf) {
    foreach ($ln in Get-Content -LiteralPath $VersionFile -Encoding UTF8) {
        if ($ln -match '^\s*version\s*=\s*(\S+)')  { $PkgVersion = $Matches[1] }
        elseif ($ln -match '^\s*patches\s*=\s*(\d+)') { $PkgPatches = [int]$Matches[1] }
        elseif ($ln -match '^\s*default_total\s*=\s*(\d+)') { $PkgTotal = [int]$Matches[1] }
        elseif ($ln -match '^\s*total\s*=\s*(\d+)')   { $PkgTotal   = [int]$Matches[1] }
    }
}

function Write-Info([string]$Msg) { Write-Host $Msg -ForegroundColor Cyan }
function Write-Ok([string]$Msg)   { Write-Host $Msg -ForegroundColor Green }
function Write-Warn([string]$Msg) { Write-Host $Msg -ForegroundColor Yellow }
function Write-Err([string]$Msg)  { Write-Host $Msg -ForegroundColor Red }

$ProxySidecar = Join-Path $FilesDir "dinput8.dll.sha256"

function Assert-PackageFiles {
    $problems = New-Object System.Collections.ArrayList
    if (-not (Test-Path -LiteralPath $SrcProxy -PathType Leaf)) {
        [void]$problems.Add("files\dinput8.dll（热补丁代理，约 178 KB）缺失")
    } elseif ((Get-Item -LiteralPath $SrcProxy).Length -lt 150000) {
        [void]$problems.Add("files\dinput8.dll 大小异常（" + (Get-Item -LiteralPath $SrcProxy).Length + " B，应约 182 KB）")
    }
    if (-not (Test-Path -LiteralPath $SrcPatches -PathType Leaf)) { [void]$problems.Add("files\bf1bot_patches.txt 缺失") }
    if (-not (Test-Path -LiteralPath $SrcSpotIni -PathType Leaf)) { [void]$problems.Add("files\bf1bot_spot.ini 缺失") }
    if (-not (Test-Path -LiteralPath $SrcTweaks -PathType Leaf))  { [void]$problems.Add("files\bf1bot_tweaks.ini 缺失") }
    if ($problems.Count -eq 0 -and (Test-Path -LiteralPath $ProxySidecar -PathType Leaf)) {
        $expected = ((Get-Content -LiteralPath $ProxySidecar -Encoding UTF8 | Select-Object -First 1) + "").Trim().ToUpperInvariant()
        if ($expected.Length -ge 32) {
            $actual = (Get-FileHash -LiteralPath $SrcProxy -Algorithm SHA256).Hash
            if ($actual -ne $expected) { [void]$problems.Add("files\dinput8.dll 校验失败（包内文件被改动或损坏）") }
        }
    }
    if ($problems.Count -gt 0) {
        Write-Err ""
        Write-Err "[错误] 安装包不完整，缺少或损坏以下文件："
        foreach ($p in $problems) { Write-Err ("  - " + $p) }
        Write-Err ""
        Write-Err "常见原因（按可能性排序）："
        Write-Err "  1. 解压不完整：请把整个压缩包重新解压到一个新文件夹，不要在压缩包预览窗口里直接双击运行；"
        Write-Err "  2. 被杀毒软件误删：把解压目录和游戏目录加入白名单后再重新解压（360 / 腾讯管家 / Defender 都拦截过 dinput8.dll）；"
        Write-Err "  3. 下载不完整：重新下载（正式版包约 12.6 MB，可在发布页核对 SHA-256）。"
        Write-Err ""
        Write-Err ("当前包目录：" + $PackageRoot)
        exit 1
    }
}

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

    # 2. EA / Origin 注册表（EA App 与 Origin 两套键名都试）
    foreach ($regPath in @(
        "HKLM:\SOFTWARE\EA Games\Battlefield 1",
        "HKLM:\SOFTWARE\WOW6432Node\EA Games\Battlefield 1",
        "HKCU:\SOFTWARE\EA Games\Battlefield 1",
        "HKLM:\SOFTWARE\Origin Games\Battlefield 1",
        "HKLM:\SOFTWARE\WOW6432Node\Origin Games\Battlefield 1",
        "HKCU:\SOFTWARE\Origin Games\Battlefield 1"
    )) {
        try {
            $props = Get-ItemProperty -LiteralPath $regPath -ErrorAction Stop
            foreach ($key in @("Install Dir", "InstallDir", "InstallLocation")) {
                if ($props.$key) { Add-CandidateDir $candidates $props.$key }
            }
        } catch {}
    }

    # 2b. 卸载记录里的安装位置：大部分非标准安装（含绿色版解压后注册过卸载项的）都能在这里找到
    foreach ($un in @(
        "HKLM:\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\*",
        "HKLM:\SOFTWARE\WOW6432Node\Microsoft\Windows\CurrentVersion\Uninstall\*",
        "HKCU:\SOFTWARE\Microsoft\Windows\CurrentVersion\Uninstall\*"
    )) {
        try {
            foreach ($entry in Get-ItemProperty -Path $un -ErrorAction SilentlyContinue) {
                if ($entry.DisplayName -match "Battlefield\s*1" -and $entry.InstallLocation) {
                    Add-CandidateDir $candidates $entry.InstallLocation
                }
            }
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

    # 4. 每个固定/移动磁盘的常见位置（不再只限 C-H）
    $drives = @()
    try {
        foreach ($d in [System.IO.DriveInfo]::GetDrives()) {
            if ($d.IsReady -and ($d.DriveType -eq [System.IO.DriveType]::Fixed -or $d.DriveType -eq [System.IO.DriveType]::Removable)) {
                $drives += $d.Name.TrimEnd("\")
            }
        }
    } catch {}
    $subDirs = @(
        "SteamLibrary\steamapps\common\Battlefield 1",
        "Steam\steamapps\common\Battlefield 1",
        "Program Files (x86)\Steam\steamapps\common\Battlefield 1",
        "Program Files\Steam\steamapps\common\Battlefield 1",
        "Program Files\EA Games\Battlefield 1",
        "Program Files (x86)\EA Games\Battlefield 1",
        "Program Files (x86)\Origin Games\Battlefield 1",
        "Program Files\Origin Games\Battlefield 1",
        "Origin Games\Battlefield 1",
        "EA Games\Battlefield 1",
        "Games\Battlefield 1",
        "Games\BF1",
        "Battlefield 1",
        "BF1"
    )
    foreach ($drv in $drives) {
        foreach ($sub in $subDirs) { Add-CandidateDir $candidates (Join-Path $drv $sub) }
    }

    # 只要求是战地1离线目录（含 BF1OFFLINE.exe）。原版模组是否已装由后面的安装步骤判断，
    # 这样「全新安装」和「配置台自动探测」都能先找到游戏目录。
    foreach ($dir in $candidates) {
        if (Test-Path -LiteralPath (Join-Path $dir "BF1OFFLINE.exe") -PathType Leaf) { return $dir }
    }

    # 5. 兜底：在磁盘根目录浅层搜 BF1OFFLINE.exe（最多 3 层，跳过系统目录）
    foreach ($drv in $drives) {
        try {
            $hit = Get-ChildItem -LiteralPath $drv -Filter "BF1OFFLINE.exe" -File -Recurse -Depth 3 -ErrorAction SilentlyContinue |
                   Where-Object { $_.FullName -notmatch "\\(Windows|ProgramData|\$Recycle)" } |
                   Select-Object -First 1
            if ($hit) { return (Split-Path -Parent $hit.FullName) }
        } catch {}
    }
    return $null
}

if ($DetectOnly) {
    Find-BF1GameDir -RootHint $PackageRoot
    return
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
Write-Host "  BF1BOT AI 补丁 $PkgVersion 一键安装程序" -ForegroundColor Cyan
Write-Host "  ($PkgTotal 条 AI 行为补丁（基线 $PkgPatches + 可选规则包）+ 原生自动标记 + $PkgVersion 兼容代理)" -ForegroundColor Cyan
Write-Host "======================================================" -ForegroundColor Cyan
Write-Host ""

Assert-PackageFiles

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
        Write-Warn "未自动检测到战地1游戏目录（已扫描注册表、Steam 库和所有磁盘的常见位置）。"
        Write-Warn "请在接下来的弹窗里选择游戏根目录下的 BF1OFFLINE.exe；取消则退出。"
        $targetDir = Select-GameDirManually
    }
}

if ([string]::IsNullOrWhiteSpace($targetDir) -or -not (Test-Path -LiteralPath $targetDir -PathType Container)) {
    Write-Err "[取消] 未指定有效的战地1游戏目录。"
    Write-Err ""
    Write-Err "常见原因与处理办法："
    Write-Err "  1. 还没安装原版离线模组：游戏根目录里必须有 BF1OFFLINE.exe（不是 bf1.exe）。"
    Write-Err "  2. 游戏装在非常规位置：自动检测只扫常见路径与磁盘根目录三层以内，"
    Write-Err "     这种情况请重新运行本程序，在弹窗里手动选中游戏根目录下的 BF1OFFLINE.exe。"
    Write-Err "  3. 想跳过检测：把本补丁包整个解压到游戏根目录里再运行「一键安装.bat」。"
    Write-Err "  4. 也可以直接在命令行指定目录："
    Write-Err '     一键安装.bat -GameDir "D:\Games\Battlefield 1"'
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

$VersionMarker = Join-Path $targetDir "bf1bot_patch_version.txt"
$InstalledVersion = ""
if (Test-Path -LiteralPath $VersionMarker -PathType Leaf) {
    foreach ($ln in Get-Content -LiteralPath $VersionMarker -Encoding UTF8) {
        if ($ln -match '^\s*version\s*=\s*(\S+)') { $InstalledVersion = $Matches[1]; break }
    }
}
if (-not $InstalledVersion -and (Test-Path -LiteralPath (Join-Path $targetDir "bf1bot_patches.txt") -PathType Leaf)) {
    $InstalledVersion = "旧版（未记录版本号）"
}
if ($InstalledVersion) {
    if ($InstalledVersion -eq $PkgVersion) { Write-Info "[重装] 已安装 $InstalledVersion，将按相同版本重新部署。" }
    else { Write-Info "[升级] 已安装 $InstalledVersion -> 本次升级到 $PkgVersion。" }
}
  Assert-PackageFiles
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
$dstProxyHash = (Get-FileHash -LiteralPath $dstProxy -Algorithm SHA256).Hash
if ($dstProxyHash -ne $proxyHash) {
    Write-Err ""
    Write-Err "[错误] dinput8.dll 写入游戏目录后校验失败：文件被改动或被删除。"
    Write-Err "  多半是杀毒软件拦截。请把游戏目录加入白名单后重新运行「一键安装.bat」。"
    Write-Err ("  游戏目录：" + $targetDir)
    exit 1
}
$extRows = New-Object "System.Collections.Generic.List[string]"
$extDir = Join-Path $FilesDir "extensions"
if (Test-Path -LiteralPath $extDir -PathType Container) {
    foreach ($f in Get-ChildItem -LiteralPath $extDir -Filter "*.json") {
        try {
            $spec = (Get-Content -LiteralPath $f.FullName -Raw -Encoding UTF8) | ConvertFrom-Json
            if ($spec.PSObject.Properties.Name -contains "default" -and $spec.default -eq $false) { continue }
            foreach ($p in @($spec.patches)) {
                $why = ("" + $p.why) -replace "\s+", " "
                $extRows.Add(("{0} | {1} | {2} | {3}" -f $p.rva, $p.expect, $p.bytes, $why))
            }
        } catch { Write-Warn "可选规则包解析失败（已跳过）：$($f.Name)" }
    }
}
$dstPatchCount = 0
if (Test-Path -LiteralPath $dstPatches -PathType Leaf) {
    $oldRows = @(Get-Content -LiteralPath $dstPatches -Encoding UTF8 | Where-Object { $_ -match '^\s*0x[0-9A-Fa-f]' })
    $dstPatchCount = $oldRows.Count
    if ($oldRows.Count -lt $PkgTotal) {
        Write-Warn "现有补丁表 $($oldRows.Count) 行，少于本包默认 $PkgTotal 行，建议同步。"
        Write-Warn "仍已保留现有补丁表；如需恢复默认：删除游戏目录的 bf1bot_patches.txt 后重装。"
    } else {
        Write-Info "保留你现有的补丁表（$($oldRows.Count) 行，与包内一致）。"
    }
} else {
    Copy-Item -LiteralPath $SrcPatches -Destination $dstPatches -Force
    if ($extRows.Count -gt 0) {
        $all = [System.IO.File]::ReadAllText($dstPatches)
        if (-not $all.EndsWith([Environment]::NewLine)) { $all += [Environment]::NewLine }
        $all += [Environment]::NewLine + "# ---- 可选规则包（默认启用，可用控制台取消勾选）----" + [Environment]::NewLine + (($extRows -join [Environment]::NewLine)) + [Environment]::NewLine
        [System.IO.File]::WriteAllText($dstPatches, $all, (New-Object System.Text.UTF8Encoding($false)))
    }
    $dstPatchCount = @(Get-Content -LiteralPath $dstPatches -Encoding UTF8 | Where-Object { $_ -match '^\s*0x[0-9A-Fa-f]' }).Count
    Write-Info "已写入补丁表：$dstPatchCount 行（含规则包 $($extRows.Count) 条）。"
}
if (Test-Path -LiteralPath $dstSpotIni -PathType Leaf) {
    Write-Info "保留你原有的自动标记配置文件：bf1bot_spot.ini"
} else {
    Copy-Item -LiteralPath $SrcSpotIni -Destination $dstSpotIni -Force
}

if (Test-Path -LiteralPath $dstTweaks -PathType Leaf) {
    Write-Info "保留你原有的玩法配置文件：bf1bot_tweaks.ini"
    $tw = [System.IO.File]::ReadAllText($dstTweaks)
    if ($tw -notmatch '(?im)^\s*\[aircraft\]') {
        $tw = $tw.TrimEnd() + [Environment]::NewLine + "[aircraft]" + [Environment]::NewLine + "fixed_aa_pause_ticks=24" + [Environment]::NewLine
        [System.IO.File]::WriteAllText($dstTweaks, $tw, (New-Object System.Text.UTF8Encoding($false)))
        Write-Info "已为现有 bf1bot_tweaks.ini 补充 [aircraft] 防空炮强度（默认 24）。"
    }
    # 修复旧版默认包误加的禁用项：banned_gadgets=FlareGun,Mortar
    $tw2 = [System.IO.File]::ReadAllText($dstTweaks)
    if ($tw2 -match "(?im)^\s*banned_gadgets\s*=\s*FlareGun\s*,\s*Mortar\s*$") {
        $tw2 = [regex]::Replace($tw2, "(?im)^(\s*banned_gadgets\s*=\s*)FlareGun\s*,\s*Mortar\s*$", '$1')
        [System.IO.File]::WriteAllText($dstTweaks, $tw2, (New-Object System.Text.UTF8Encoding($false)))
        Write-Warn "检测到旧版默认包误把「迫击炮 / 信号枪」加进了禁用道具，已自动清除（人机会重新携带迫击炮）。"
    }
} else {
    Copy-Item -LiteralPath $SrcTweaks -Destination $dstTweaks -Force
}

foreach ($f in @($dstProxy, $dstPatches, $dstSpotIni, $dstTweaks)) {
    Unblock-File -LiteralPath $f -ErrorAction SilentlyContinue
}

# 安装后完整性核验
$okBot     = Test-OriginalBf1BotDll -Path $dstBot -ProxySha256 $proxyHash
$okProxy   = (Test-Path -LiteralPath $dstProxy -PathType Leaf) -and ((Get-FileHash -LiteralPath $dstProxy -Algorithm SHA256).Hash -eq $proxyHash)
$dstRowCount = 0
if (Test-Path -LiteralPath $dstPatches -PathType Leaf) {
    $dstRowCount = @(Get-Content -LiteralPath $dstPatches -Encoding UTF8 | Where-Object { $_ -match '^\s*0x[0-9A-Fa-f]' }).Count
}
$okPatches = ($dstRowCount -eq $dstPatchCount) -and ($dstRowCount -ge $PkgPatches)
$okSpotIni = Test-Path -LiteralPath $dstSpotIni -PathType Leaf
$okTweaks  = Test-Path -LiteralPath $dstTweaks -PathType Leaf

if (-not ($okBot -and $okProxy -and $okPatches -and $okSpotIni -and $okTweaks)) {
    Write-Err "[错误] 安装后文件核验未通过，请检查杀毒软件拦截或磁盘空间后重试。"
    exit 1
}

$markerText = "version=$PkgVersion" + [Environment]::NewLine + "patches=$dstPatchCount" + [Environment]::NewLine + "installed=" + (Get-Date -Format "yyyy-MM-dd HH:mm:ss") + [Environment]::NewLine
[System.IO.File]::WriteAllText((Join-Path $targetDir "bf1bot_patch_version.txt"), $markerText, (New-Object System.Text.UTF8Encoding($false)))
Write-Host ""
Write-Ok "======================================================"
Write-Ok "  [安装成功] BF1BOT AI 补丁 $PkgVersion 已部署完成！"
Write-Ok "======================================================"
Write-Host "游戏目录：$targetDir"
Write-Host "  - bf1bot.dll         (原版模组本体，已就绪)"
Write-Host "  - dinput8.dll        ($PkgVersion 热补丁代理，SHA-256 校验通过)"
Write-Host "  - bf1bot_patches.txt ($dstPatchCount 条 AI 补丁表)"
Write-Host "  - bf1bot_spot.ini    (自动标记开关)"
Write-Host "  - bf1bot_tweaks.ini  (投掷/载具/防空炮强度)"
if ($backupUsed) {
    Write-Host "  - 旧版备份目录：$backupUsed"
}
Write-Host ""
Write-Host "使用方法：直接运行游戏目录下的 BF1OFFLINE.exe（进局后在聊天栏输入 !setbot 数量）。"
Write-Host "验证生效：启动后可查看游戏目录 bf1bot_patch.log，正常应包含："
Write-Host "          patch summary: ok=$dstPatchCount fail=0 skipped=0"
Write-Host "          spot_hooks installed=3"
Write-Host "          vehicle_hooks installed=2 / v35_hooks installed=17"
Write-Host "          spot_engine ready native_active=0x153DC00"
exit 0
