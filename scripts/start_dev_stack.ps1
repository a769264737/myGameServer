# Start mmo_server (TCP 5000) + ws_gateway (WS/HTTP 5001) for local H5 / Cocos editor testing.
param(
    [int]$ServerPort = 5000,
    [int]$WsPort = 5001
)

$ErrorActionPreference = "Stop"
$Root = Split-Path -Parent $PSScriptRoot
$LogDir = Join-Path $Root "run_logs"
$PidDir = Join-Path $Root "run_pids"
New-Item -ItemType Directory -Force -Path $LogDir, $PidDir | Out-Null

$serverExe = Join-Path $Root "build\Release\mmo_server.exe"
if (-not (Test-Path $serverExe)) {
    $serverExe = Join-Path $Root "build\mmo_server.exe"
}
if (-not (Test-Path $serverExe)) {
    Write-Host "[ERR] mmo_server.exe not found." -ForegroundColor Red
    Write-Host "      Double-click: scripts\build_windows.bat" -ForegroundColor Yellow
    exit 1
}

$gatewayDir = Join-Path $Root "web\ws_gateway"
if (-not (Test-Path (Join-Path $gatewayDir "node_modules"))) {
    Write-Host "[INFO] npm install in web\ws_gateway ..."
    Push-Location $gatewayDir
    npm install
    if ($LASTEXITCODE -ne 0) {
        Write-Host "[ERR] npm install failed. Install Node.js first." -ForegroundColor Red
        exit 1
    }
    Pop-Location
}

if (-not $env:MMO_SKIP_MONGO) {
    $env:MMO_SKIP_MONGO = "1"
}

function Test-PortListening([int]$Port) {
    $c = Get-NetTCPConnection -LocalPort $Port -State Listen -ErrorAction SilentlyContinue
    return $null -ne $c
}

function Start-BackgroundApp(
    [string]$Name,
    [string]$Exe,
    [string[]]$ProcessArgs,
    [string]$WorkDir,
    [string]$OutLog,
    [string]$ErrLog
) {
    if (-not $ProcessArgs) {
        $ProcessArgs = @()
    }
    $ProcessArgs = @($ProcessArgs | Where-Object { $null -ne $_ -and $_ -ne '' })
    $sp = Start-Process -FilePath $Exe -ArgumentList $ProcessArgs `
        -WorkingDirectory $WorkDir -WindowStyle Minimized `
        -RedirectStandardOutput $OutLog -RedirectStandardError $ErrLog -PassThru
    $sp.Id | Out-File (Join-Path $PidDir "$Name.pid") -Encoding ascii
    return $sp
}

# --- mmo_server ---
if (Test-PortListening $ServerPort) {
    Write-Host "[OK] mmo_server already on port $ServerPort" -ForegroundColor Green
} else {
    Write-Host "[START] mmo_server :$ServerPort"
    # 勿重定向 stdin/stdout，否则 Windows 下进程可能被管道关闭而退出
    $sp = Start-Process -FilePath $serverExe -ArgumentList @([string]$ServerPort) `
        -WorkingDirectory $Root -WindowStyle Minimized -PassThru
    $sp.Id | Out-File (Join-Path $PidDir "mmo_server.pid") -Encoding ascii
    Start-Sleep -Seconds 2
    if (-not (Test-PortListening $ServerPort)) {
        Write-Host "[ERR] mmo_server failed to start. See:" -ForegroundColor Red
        Write-Host "      $serverLog"
        Write-Host "      $serverErr"
        exit 1
    }
    Write-Host "[OK] mmo_server listening on $ServerPort" -ForegroundColor Green
}

# --- ws_gateway ---
$env:WS_PORT = "$WsPort"
$env:TCP_PORT = "$ServerPort"
if (Test-PortListening $WsPort) {
    Write-Host "[OK] ws_gateway already on port $WsPort" -ForegroundColor Green
} else {
    $gwLog = Join-Path $LogDir "ws_gateway.log"
    $gwErr = Join-Path $LogDir "ws_gateway.err.log"
    Write-Host "[START] ws_gateway :$WsPort"
    $node = (Get-Command node -ErrorAction SilentlyContinue).Source
    if (-not $node) {
        Write-Host "[ERR] node not found. Install Node.js: https://nodejs.org/" -ForegroundColor Red
        exit 1
    }
    $null = Start-BackgroundApp "ws_gateway" $node @("server.js") $gatewayDir $gwLog $gwErr
    Start-Sleep -Seconds 2
    if (-not (Test-PortListening $WsPort)) {
        Write-Host "[ERR] ws_gateway failed. See:" -ForegroundColor Red
        Write-Host "      $gwLog"
        Write-Host "      $gwErr"
        exit 1
    }
    Write-Host "[OK] ws_gateway listening on $WsPort" -ForegroundColor Green
}

Write-Host ""
Write-Host "=== OK ===" -ForegroundColor Cyan
Write-Host "  H5:     http://127.0.0.1:${WsPort}/"
Write-Host "  Cocos:  ws://127.0.0.1:${WsPort}  (JSON, no /ws)"
Write-Host "  Logs:   $LogDir"
exit 0
