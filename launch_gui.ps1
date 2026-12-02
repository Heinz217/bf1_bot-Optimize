# Launch BF1BOT AI Web Configurator (localhost-only, zero third-party deps)
param(
    [int]$Port = 18765,
    [string]$GameDir = "",
    [string]$ProxyDll = "",
    [switch]$NoBrowser
)

$repo = $PSScriptRoot
$argsList = @((Join-Path $repo "gui\server.py"), "--port", $Port)
if ($GameDir) { $argsList += @("--game-dir", $GameDir) }
if ($ProxyDll) { $argsList += @("--proxy-dll", $ProxyDll) }
if ($NoBrowser) { $argsList += "--no-browser" }

python @argsList
