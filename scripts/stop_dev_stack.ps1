# Stop processes started by start_dev_stack.ps1 (ports 5000 / 5001).
param(
    [int]$ServerPort = 5000,
    [int]$WsPort = 5001
)

$Root = Split-Path -Parent $PSScriptRoot
$PidDir = Join-Path $Root "run_pids"

function Stop-ByPidFile([string]$Name) {
    $file = Join-Path $PidDir "$Name.pid"
    if (-not (Test-Path $file)) { return }
    $pid = [int](Get-Content $file -Raw)
    $p = Get-Process -Id $pid -ErrorAction SilentlyContinue
    if ($p) {
        Write-Host "[STOP] $Name pid=$pid"
        Stop-Process -Id $pid -Force -ErrorAction SilentlyContinue
    }
    Remove-Item $file -Force -ErrorAction SilentlyContinue
}

Stop-ByPidFile "ws_gateway"
Stop-ByPidFile "mmo_server"

foreach ($port in @($WsPort, $ServerPort)) {
    Get-NetTCPConnection -LocalPort $port -ErrorAction SilentlyContinue |
        ForEach-Object {
            $procId = $_.OwningProcess
            if ($procId -gt 0) {
                Write-Host "[STOP] port $port pid=$procId"
                Stop-Process -Id $procId -Force -ErrorAction SilentlyContinue
            }
        }
}

Write-Host "[OK] dev stack stopped"
