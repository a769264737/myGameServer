# Regenerate messages.json + pb-global.js (IIFE on globalThis.__MMO_PB__)
$ErrorActionPreference = "Stop"
$Root = Split-Path -Parent $PSScriptRoot
$Proto = Join-Path $Root "..\myGameServer\proto\messages.proto"
$OutGlobal = Join-Path $Root "assets\scripts\proto\lib\pb-global.js"
$OutCjs = Join-Path $Root "assets\scripts\proto\lib\pb.js"
$Entry = Join-Path $PSScriptRoot "pb-entry.js"

Push-Location $PSScriptRoot
if (-not (Test-Path node_modules)) { npm install }

npx pbjs -t json -o "$Root\assets\scripts\proto\messages.json" $Proto
npx --yes esbuild@0.25.0 $Entry --bundle --format=iife --global-name=__MMO_PB__ --platform=browser --outfile=$OutGlobal
$footer = @"

if (typeof globalThis !== "undefined") {
  globalThis.__MMO_PB__ = typeof __MMO_PB__ !== "undefined" ? __MMO_PB__ : globalThis.__MMO_PB__;
}
"@
Add-Content -Path $OutGlobal -Value $footer -Encoding UTF8
npx --yes esbuild@0.25.0 $Entry --bundle --format=cjs --platform=browser --outfile=$OutCjs
Pop-Location
Write-Host "OK: messages.json + pb-global.js + pb.js"
