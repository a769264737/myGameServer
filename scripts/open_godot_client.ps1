$ErrorActionPreference = "Stop"
$Root = Split-Path -Parent $PSScriptRoot
$Project = Join-Path $Root "mmo-godot-client\project.godot"
if (-not (Test-Path $Project)) {
    Write-Host "[ERR] Not found: $Project" -ForegroundColor Red
    exit 1
}
$godot = $env:GODOT_EXE
if (-not $godot) {
    $candidates = @(
        "${env:ProgramFiles}\Godot\Godot_v4.6.2-stable_win64.exe",
        "${env:ProgramFiles}\Godot\Godot_v4.6-stable_win64.exe",
        "${env:LOCALAPPDATA}\Programs\Godot\Godot_v4.6.2-stable_win64.exe",
        "${env:LOCALAPPDATA}\Programs\Godot\Godot_v4.6-stable_win64.exe"
    )
    foreach ($c in $candidates) {
        if (Test-Path $c) { $godot = $c; break }
    }
}
if (-not $godot -or -not (Test-Path $godot)) {
    Write-Host "[INFO] Set GODOT_EXE to your Godot executable, or open manually:" -ForegroundColor Yellow
    Write-Host "       $Project"
    exit 0
}
Start-Process -FilePath $godot -ArgumentList @("--path", (Split-Path $Project -Parent))
