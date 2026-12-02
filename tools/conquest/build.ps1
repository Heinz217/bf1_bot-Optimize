param(
    [Parameter(Mandatory=$true)][string]$FrostyDirectory,
    [Parameter(Mandatory=$true)][string]$OutputDirectory
)
$ErrorActionPreference = 'Stop'
$editor = (Resolve-Path -LiteralPath $FrostyDirectory).Path
$framework = Join-Path $env:WINDIR 'Microsoft.NET\Framework64\v4.0.30319'
$references = @(
    "$editor\FrostyCore.dll", "$editor\FrostySdk.dll", "$editor\FrostyControls.dll",
    "$framework\WPF\WindowsBase.dll", "$framework\WPF\PresentationCore.dll",
    "$framework\WPF\PresentationFramework.dll", "$framework\System.Xaml.dll",
    "$framework\System.Windows.Forms.dll", "$framework\System.Drawing.dll", "$framework\Microsoft.CSharp.dll"
) | ForEach-Object { '/reference:' + (Resolve-Path -LiteralPath $_).Path }
$destination = [IO.Directory]::CreateDirectory($OutputDirectory).FullName
$output = Join-Path $destination 'BF1ConquestScore.dll'
& "$framework\csc.exe" /nologo /target:library /platform:x64 "/out:$output" @references (Join-Path $PSScriptRoot 'BF1ConquestScore.cs')
if ($LASTEXITCODE -ne 0) { throw "C# compiler failed ($LASTEXITCODE)" }
Get-Item -LiteralPath $output
