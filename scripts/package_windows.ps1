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
  # Bundle the VC++ runtime explicitly: several SDK DLLs import
  # msvcp140_atomic_wait.dll etc., which a clean Windows install without
  # the VC++ redistributable does not have (caught by audit_windows).
  $RuntimeDlls = @("msvcp140.dll", "msvcp140_1.dll", "msvcp140_2.dll",
    "msvcp140_atomic_wait.dll", "vcruntime140.dll", "vcruntime140_1.dll",
    "vcruntime140_threads.dll", "concrt140.dll")
  $RedistDir = Get-ChildItem "C:\Program Files\Microsoft Visual Studio\*\*\VC\Redist\MSVC\*\x64\Microsoft.VC143.CRT" -ErrorAction SilentlyContinue |
    Sort-Object FullName -Descending | Select-Object -First 1
  foreach ($dll in $RuntimeDlls) {
    $src = $null
    if ($RedistDir -and (Test-Path "$($RedistDir.FullName)\$dll")) { $src = "$($RedistDir.FullName)\$dll" }
    elseif (Test-Path "$env:WINDIR\System32\$dll") { $src = "$env:WINDIR\System32\$dll" }
    if ($src) { Copy-Item $src $Stage -Force }
    else { Write-Host "WARNING: runtime DLL not found anywhere: $dll" }
  }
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
