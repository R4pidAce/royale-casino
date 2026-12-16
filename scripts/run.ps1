<#
.SYNOPSIS
  Starts the Blackjack server and opens the game in your browser (builds first if needed).
.EXAMPLE
  .\scripts\run.ps1 -Port 9000
#>
param([int]$Port = 0)

$root = Split-Path -Parent $PSScriptRoot
$exe = Join-Path $root 'build\Blackjack.exe'
if (-not (Test-Path $exe)) { & (Join-Path $PSScriptRoot 'build.ps1') }
if ($Port) { & $exe --port $Port } else { & $exe }
