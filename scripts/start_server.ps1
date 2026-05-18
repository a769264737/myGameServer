$ErrorActionPreference = "Stop"
$Root = Split-Path -Parent $PSScriptRoot
Set-Location $Root

$exe = Join-Path $Root "build\Release\mmo_server.exe"
if (-not (Test-Path $exe)) {
    $exe = Join-Path $Root "build\mmo_server.exe"
}
if (-not (Test-Path $exe)) {
    Write-Error "mmo_server.exe not found. Run scripts\build_windows.ps1 first."
}

$port = 5000
if ($args.Count -gt 0) { $port = [int]$args[0] }

if (-not $env:MMO_SKIP_MONGO) {
    $env:MMO_SKIP_MONGO = "1"
    Write-Host "MMO_SKIP_MONGO=1 (in-memory auth). Set MMO_SKIP_MONGO=0 to use MongoDB."
}

Write-Host "Starting $exe on port $port ..."
& $exe $port
