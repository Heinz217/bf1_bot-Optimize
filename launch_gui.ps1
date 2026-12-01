# Launch BF1BOT AI Web Configurator (localhost-only, zero third-party deps)
param(
    [int]$Port = 18765,
    [string]$GameDir = "",
    [switch]$NoBrowser
)

$repo = $PSScriptRoot
$argsList = @((Join-Path $repo "gui\server.py"), "--port", $Port)
if ($GameDir) { $argsList += @("--game-dir", $GameDir) }
if ($NoBrowser) { $argsList += "--no-browser" }

python @argsList
