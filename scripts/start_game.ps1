# Start mmo_server (if needed) and launch native game client
param(
    [string]$HostAddr = "127.0.0.1",
    [int]$Port = 5000,
    [string]$Account = "test",
    [string]$Password = "123456"
)

$ErrorActionPreference = "Stop"
$Root = Split-Path -Parent $PSScriptRoot
$Exe = Join-Path $Root "build\Release\mmo_game.exe"

if (-not (Test-Path $Exe)) {
    Write-Host "mmo_game.exe not found, building..."
    & (Join-Path $PSScriptRoot "build_game_windows.ps1")
}

$server = Get-Process -Name "mmo_server" -ErrorAction SilentlyContinue
if (-not $server) {
    Write-Host "Starting mmo_server..."
    Start-Process -FilePath (Join-Path $Root "build\Release\mmo_server.exe") -WorkingDirectory $Root
    Start-Sleep -Seconds 2
}

$env:MMO_SKIP_MONGO = "1"
Write-Host "Launching game -> ${HostAddr}:${Port} account=$Account"
& $Exe $HostAddr $Port $Account $Password
