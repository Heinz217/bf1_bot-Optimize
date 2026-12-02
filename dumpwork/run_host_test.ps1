param([string]$Harness = "$env:TEMP\bf1bot-harness")
$ErrorActionPreference = "Stop"
$repo = Split-Path -Parent $PSScriptRoot
$gcc = "C:\msys64\ucrt64\bin\gcc.exe"
$dir = Join-Path $Harness ("host-" + (Get-Date -Format "yyyyMMdd-HHmmss"))
New-Item -ItemType Directory -Path $dir -Force | Out-Null
Write-Host ("stage: " + (Resolve-Path $dir).Path)

& $gcc -O2 -o (Join-Path $dir "host_live.exe") (Join-Path $PSScriptRoot "host_live.c")
if ($LASTEXITCODE -ne 0) { throw "host build failed" }
Copy-Item (Join-Path $repo "proxy\dinput8.dll") $dir
Copy-Item (Join-Path $Harness "bf1bot.dll") $dir
Copy-Item (Join-Path $repo "patches\bf1bot_patches.txt") $dir
Copy-Item (Join-Path $repo "patches\bf1bot_spot.ini") $dir
Copy-Item (Join-Path $repo "patches\bf1bot_tweaks.ini") $dir

# Clean environment: no MSYS2, no repo path, no user PATH.
$env:PATH = (Join-Path $env:SystemRoot "System32")
$env:PSModulePath = (Join-Path $env:SystemRoot "System32\WindowsPowerShell\v1.0\Modules")
& (Join-Path $dir "host_live.exe") (Join-Path $dir "dinput8.dll") | Out-Null

$log = Get-Content -LiteralPath (Join-Path $dir "bf1bot_patch.log")
Write-Host "--- key log lines ---"
$log | Where-Object { $_ -match "patch summary:|spot_config |spot_hooks installed|vehicle_hooks installed|v35_hooks installed|watchdog end:|watchdog intact|REVERTED|MISMATCH" } | ForEach-Object { $_ }

$rows = (Get-Content -Encoding UTF8 -LiteralPath (Join-Path $repo "patches\bf1bot_patches.txt") | Where-Object { $_ -match "^0x" }).Count
$text = ($log -join "`n")
$checks = [ordered]@{
  "patch_summary_$rows/0" = $text.Contains("patch summary: ok=$rows fail=0 skipped=0")
  "motion and weapon log sampling" = $text.Contains("patch 0x1347C9: OK (sample bots_motion and bots_weapon every 120 bot ticks)")
  "spot_hooks 3/3"        = $text.Contains("spot_hooks installed=3")
  "vehicle_hooks 2/2"     = $text.Contains("vehicle_hooks installed=2")
  "v35_hooks installed"   = $text.Contains("v35_hooks installed=11 mask=7")
  "P1 hooks installed"    = $text.Contains("p1_hooks installed=12 mask=7")
  "watchdog applied=$rows"= $text.Contains("watchdog end: applied=$rows failed=0 total=$rows")
  "spot watchdog 3/3"     = $text.Contains("spot_hooks watchdog intact=3 total=3")
  "vehicle watchdog 2/2"  = $text.Contains("vehicle_hooks watchdog intact=2 total=2")
  "v35 watchdog"          = $text.Contains("v35_hooks watchdog intact=11 total=11")
  "P1 watchdog"           = $text.Contains("p1_hooks watchdog intact=12 total=12")
  "player supply 2/2"     = $text.Contains("player_supply watchdog intact=2 total=2")
  "fixed AA 1/1"          = $text.Contains("fixed_aa watchdog intact=1 total=1")
  "no REVERTED"           = -not $text.Contains("REVERTED")
  "no MISMATCH"           = -not $text.Contains("MISMATCH")
}
$fail = 0
foreach ($k in $checks.Keys) { if (-not $checks[$k]) { $fail++; Write-Host ("FAIL " + $k) } else { Write-Host ("PASS " + $k) } }
Write-Host ("host-test dir: " + $dir)
if ($fail) { exit 1 } else { Write-Host "HOST TEST OK"; exit 0 }
