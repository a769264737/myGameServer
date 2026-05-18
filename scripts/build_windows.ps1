$ErrorActionPreference = "Stop"
$Root = Split-Path -Parent $PSScriptRoot
Set-Location $Root

$VcpkgToolchain = "C:\vcpkg\scripts\buildsystems\vcpkg.cmake"
if (-not (Test-Path $VcpkgToolchain)) {
    Write-Warning "vcpkg toolchain not found at $VcpkgToolchain; using default CMake search paths."
    $VcpkgToolchain = $null
}

$Protoc = $env:PROTOC
if (-not $Protoc) {
    $candidate = "C:\vcpkg\installed\x64-windows\tools\protobuf\protoc.exe"
    if (Test-Path $candidate) { $Protoc = $candidate }
}

$cmakeArgs = @("-B", "build", "-DCMAKE_BUILD_TYPE=Release")
if ($VcpkgToolchain) {
    $cmakeArgs += @("-DCMAKE_TOOLCHAIN_FILE=$VcpkgToolchain", "-DVCPKG_TARGET_TRIPLET=x64-windows")
}
if ($Protoc) {
    $cmakeArgs += @("-DProtobuf_PROTOC_EXECUTABLE=$Protoc")
}

Write-Host "Configuring..."
& cmake @cmakeArgs
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

Write-Host "Building..."
& cmake --build build --config Release -j
exit $LASTEXITCODE
