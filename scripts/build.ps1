<#
.SYNOPSIS
  Builds Blackjack.exe (native window), blackjack-cli.exe (console) and the engine tests with g++.
.EXAMPLE
  .\scripts\build.ps1            # build into .\build
  .\scripts\build.ps1 -Test      # build and run tests
  .\scripts\build.ps1 -Run       # build and start the game
#>
param(
    [switch]$Test,
    [switch]$Run
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$out = Join-Path $root 'build'

# Pick up a freshly installed compiler without needing a new terminal.
$env:Path = [Environment]::GetEnvironmentVariable('Path', 'Machine') + ';' + [Environment]::GetEnvironmentVariable('Path', 'User')
if (-not (Get-Command g++ -ErrorAction SilentlyContinue)) {
    throw 'g++ was not found. Install a C++17 compiler (e.g. winget install BrechtSanders.WinLibs.POSIX.UCRT).'
}

New-Item -ItemType Directory -Force -Path $out | Out-Null
Remove-Item (Join-Path $out 'blackjack.exe') -ErrorAction SilentlyContinue

function Invoke-Native([string]$what, [scriptblock]$cmd) {
    & $cmd
    if ($LASTEXITCODE -ne 0) { throw "$what failed" }
}

$flags = @('-std=c++17', '-O2', '-Wall', '-Wextra', '-Wno-unknown-pragmas', '-pthread', "-I$root\third_party\WebView2")
$engine = 'card', 'hand', 'strategy', 'game', 'simulator', 'roulette', 'poker_eval', 'poker' | ForEach-Object { Join-Path $root "src\$_.cpp" }
$server = 'main', 'api', 'api_games', 'http_server', 'window_win' | ForEach-Object { Join-Path $root "src\$_.cpp" }
$libs = @('-lws2_32', '-lole32', '-lgdi32', '-luser32', '-ldwmapi', '-luuid', '-static')

Write-Host 'Compiling icon resource ...'
$res = Join-Path $out 'app_res.o'
Invoke-Native 'windres' { windres -I (Join-Path $root 'assets') (Join-Path $root 'assets\app.rc') -O coff -o $res }

Write-Host 'Building Blackjack.exe (window) ...'
Invoke-Native 'Blackjack.exe build' { g++ @flags -mwindows -DBJ_WINDOWED @engine @server $res -o (Join-Path $out 'Blackjack.exe') @libs }

Write-Host 'Building blackjack-cli.exe (console) ...'
Invoke-Native 'blackjack-cli.exe build' { g++ @flags @engine @server $res -o (Join-Path $out 'blackjack-cli.exe') @libs }

Write-Host 'Building test_engine.exe ...'
Invoke-Native 'test build' { g++ @flags @engine (Join-Path $root 'tests\test_engine.cpp') -o (Join-Path $out 'test_engine.exe') -static }

if (Test-Path (Join-Path $out 'web')) { Remove-Item (Join-Path $out 'web') -Recurse -Force }
Copy-Item (Join-Path $root 'web') (Join-Path $out 'web') -Recurse
Copy-Item (Join-Path $root 'third_party\WebView2\WebView2Loader.dll') $out -Force
Write-Host "Done: $out\Blackjack.exe"

if ($Test) { & (Join-Path $out 'test_engine.exe'); if ($LASTEXITCODE -ne 0) { exit 1 } }
if ($Run) { & (Join-Path $out 'Blackjack.exe') }
