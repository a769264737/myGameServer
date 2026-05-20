# Re-save mmo-godot-client text files as UTF-8 (no BOM).
# Run after "Invalid data" / Unicode parsing errors if files were saved as GBK.
$ErrorActionPreference = "Stop"
$Root = Join-Path (Split-Path -Parent $PSScriptRoot) "mmo-godot-client"
if (-not (Test-Path $Root)) {
    Write-Host "[ERR] Not found: $Root" -ForegroundColor Red
    exit 1
}
$gbk = [System.Text.Encoding]::GetEncoding(936)
$utf8 = New-Object System.Text.UTF8Encoding $false

function Test-ValidUtf8([byte[]]$bytes) {
    $i = 0
    while ($i -lt $bytes.Length) {
        if ($bytes[$i] -lt 0x80) { $i++; continue }
        if (($bytes[$i] -band 0xE0) -eq 0xC0 -and $i + 1 -lt $bytes.Length -and ($bytes[$i + 1] -band 0xC0) -eq 0x80) { $i += 2; continue }
        if (($bytes[$i] -band 0xF0) -eq 0xE0 -and $i + 2 -lt $bytes.Length -and ($bytes[$i + 1] -band 0xC0) -eq 0x80 -and ($bytes[$i + 2] -band 0xC0) -eq 0x80) { $i += 3; continue }
        if (($bytes[$i] -band 0xF8) -eq 0xF0 -and $i + 3 -lt $bytes.Length) { $i += 4; continue }
        return $false
    }
    return $true
}

$n = 0
Get-ChildItem $Root -Recurse -Include *.gd, *.tscn, *.md, project.godot | ForEach-Object {
    $bytes = [System.IO.File]::ReadAllBytes($_.FullName)
    if (Test-ValidUtf8 $bytes) { return }
    $text = $gbk.GetString($bytes)
    [System.IO.File]::WriteAllText($_.FullName, $text, $utf8)
    Write-Host "UTF-8: $($_.FullName.Replace($Root + '\', ''))"
    $n++
}
if ($n -eq 0) {
    Write-Host "[OK] All files already valid UTF-8." -ForegroundColor Green
} else {
    Write-Host "[OK] Converted $n file(s). Delete mmo-godot-client\.godot and reopen Godot." -ForegroundColor Green
}
