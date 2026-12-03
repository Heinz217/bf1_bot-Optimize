# Launch BF1BOT AI Web Configurator (localhost-only, zero third-party deps)
param(
    [int]$Port = 18765,
    [string]$GameDir = "",
    [string]$ProxyDll = "",
    [switch]$NoBrowser
)

$argsList = @((Join-Path $PSScriptRoot "server.py"), "--port", $Port, "--app")
if ($GameDir) { $argsList += @("--game-dir", $GameDir) }
if ($ProxyDll) { $argsList += @("--proxy-dll", $ProxyDll) }
if ($NoBrowser) { $argsList += "--no-browser" }

& (Join-Path $PSScriptRoot "runtime\python.exe") -B @argsList
exit $LASTEXITCODE
