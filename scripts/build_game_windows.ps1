# Build native Windows game client (mmo_game.exe)
param(
    [string]$Config = "Release",
    [switch]$SkipServer
)

$ErrorActionPreference = "Stop"
$Root = Split-Path -Parent $PSScriptRoot
$BuildDir = Join-Path $Root "build"

if (-not $SkipServer) {
    & (Join-Path $PSScriptRoot "build_windows.ps1") -Config $Config
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
}

if (-not (Test-Path $BuildDir)) {
    New-Item -ItemType Directory -Path $BuildDir | Out-Null
    Push-Location $BuildDir
    cmake .. -DMMO_BUILD_GAME=ON
    Pop-Location
} else {
    Push-Location $BuildDir
    cmake .. -DMMO_BUILD_GAME=ON 2>$null
    Pop-Location
}

Push-Location $BuildDir
cmake --build . --config $Config --target mmo_game
$code = $LASTEXITCODE
Pop-Location

if ($code -eq 0) {
    $exe = Join-Path $BuildDir "$Config\mmo_game.exe"
    Write-Host "OK: $exe"
}
exit $code
