# Assemble the flat Windows release bundle (top-level files, no wrapper
# folder), audit DLL resolution, and zip it with Compress-Archive.
# Mirrors scripts/package_release.sh for macOS/Linux.
param(
  [Parameter(Mandatory=$true)][string]$BuildDir,
  [Parameter(Mandatory=$true)][string]$SdkBin,
  [Parameter(Mandatory=$true)][string]$Out
)
$ErrorActionPreference = "Stop"
$Root = Split-Path $PSScriptRoot -Parent
$Stage = Join-Path $env:TEMP ("cc-stage-" + [guid]::NewGuid().ToString("N"))
New-Item -ItemType Directory -Force $Stage | Out-Null
try {
  Copy-Item "$BuildDir\castle_crashers.exe" $Stage
  Copy-Item "$BuildDir\*.dll" $Stage -ErrorAction SilentlyContinue
  if (Test-Path "$BuildDir\vulkan") { Copy-Item "$BuildDir\vulkan" $Stage -Recurse }
  New-Item -ItemType File -Force "$Stage\gamecontrollerdb.txt" | Out-Null
  Copy-Item "$Root\recomplauncher.json" "$Stage"
  Copy-Item "$Root\config\settings.toml" "$Stage"
  Copy-Item "$Root\README.md" "$Stage"
  New-Item -ItemType Directory -Force "$Stage\tools", "$Stage\docs" | Out-Null
  Copy-Item "$Root\scripts\extract_game.py" "$Stage\tools"
  Copy-Item "$Root\scripts\verify_input.py" "$Stage\tools"
  Copy-Item -Path @("$Root\docs\ONLINE.md", "$Root\docs\FEATURES.md", "$Root\docs\BUILDING.md", "$Root\docs\DLC-UPDATE.md") -Destination "$Stage\docs"
  # rexglue CLI at the bundle root, next to the DLLs it loads.
  if (Test-Path "$SdkBin\rexglue.exe") { Copy-Item "$SdkBin\rexglue.exe" "$Stage" }
  & "$Root\scripts\audit_windows.ps1" -Dir $Stage
  if ($LASTEXITCODE -ne 0) { throw "audit_windows failed" }
  if (Test-Path $Out) { Remove-Item $Out }
  Compress-Archive -Path "$Stage\*" -DestinationPath $Out
  Write-Host "packaged: $Out"
} finally {
  Remove-Item $Stage -Recurse -Force -ErrorAction SilentlyContinue
}
