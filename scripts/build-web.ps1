<#
.SYNOPSIS
  Builds the website version: compiles the C++ engines to WebAssembly and assembles the
  static site in .\dist (ready to upload to any static host).
.EXAMPLE
  .\scripts\build-web.ps1                       # build into .\dist
  .\scripts\build-web.ps1 -Serve                # build, then preview at http://localhost:8200
  .\scripts\build-web.ps1 -Emsdk D:\tools\emsdk # if the Emscripten SDK is somewhere else
#>
param(
    [string]$Emsdk = $(if ($env:EMSDK) { $env:EMSDK } else { Join-Path $HOME 'emsdk' }),
    [switch]$Serve
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$dist = Join-Path $root 'dist'

$envScript = Join-Path $Emsdk 'emsdk_env.ps1'
if (-not (Test-Path $envScript)) {
    throw "Emscripten SDK not found at $Emsdk. See DEPLOY.md, section 'Build the website'."
}
# Make Python and node visible (a fresh install may not be on this session's PATH yet).
$env:Path = [Environment]::GetEnvironmentVariable('Path', 'Machine') + ';' + [Environment]::GetEnvironmentVariable('Path', 'User')
& $envScript | Out-Null
if (-not (Get-Command em++ -ErrorAction SilentlyContinue)) { throw 'em++ is not available after activating the SDK.' }

if (Test-Path $dist) { Remove-Item $dist -Recurse -Force }
New-Item -ItemType Directory -Force (Join-Path $dist 'wasm') | Out-Null

$sources = 'wasm_main', 'api', 'api_games', 'card', 'hand', 'strategy', 'game', 'simulator', 'roulette', 'poker_eval', 'poker' |
    ForEach-Object { Join-Path $root "src\$_.cpp" }

Write-Host 'Compiling C++ to WebAssembly ...'
& em++ -std=c++17 -O2 -fexceptions @sources -I (Join-Path $root 'src') `
    -o (Join-Path $dist 'wasm\royale.js') `
    -s MODULARIZE=1 -s EXPORT_ES6=1 -s EXPORT_NAME=createRoyale `
    -s EXPORTED_FUNCTIONS=_bj_request,_bj_status -s EXPORTED_RUNTIME_METHODS=cwrap `
    -s ALLOW_MEMORY_GROWTH=1 -s ENVIRONMENT=web
if ($LASTEXITCODE -ne 0) { throw 'WebAssembly build failed' }

Write-Host 'Copying the web interface ...'
Copy-Item (Join-Path $root 'web\*') $dist -Recurse -Force
Copy-Item (Join-Path $root 'deploy\*') $dist -Recurse -Force
$index = Join-Path $dist 'index.html'
$html = [IO.File]::ReadAllText($index).Replace('name="royale-backend" content="auto"', 'name="royale-backend" content="wasm"')
[IO.File]::WriteAllText($index, $html, (New-Object Text.UTF8Encoding($false)))
New-Item -ItemType File -Force (Join-Path $dist '.nojekyll') | Out-Null

$size = (Get-ChildItem $dist -Recurse -File | Measure-Object Length -Sum).Sum / 1MB
Write-Host ("Done: {0} ({1:N1} MB). Upload the contents of this folder to any static host." -f $dist, $size)

if ($Serve) { & node (Join-Path $PSScriptRoot 'serve-web.js') $dist 8200 }
