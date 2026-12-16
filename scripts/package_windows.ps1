# Assemble and audit the flat Windows release bundle.
param(
  [Parameter(Mandatory=$true)][string]$BuildDir,
  [Parameter(Mandatory=$true)][string]$SdkBin,
  [Parameter(Mandatory=$true)][string]$Out
)
$ErrorActionPreference = "Stop"
$RepoRoot = Split-Path $PSScriptRoot -Parent
$Stage = Join-Path $env:TEMP ("cc-stage-" + [guid]::NewGuid().ToString("N"))
New-Item -ItemType Directory -Force $Stage | Out-Null
try {
  $exe = Join-Path $BuildDir "castle_crashers.exe"
  if (!(Test-Path $exe)) { throw "Missing game executable: $exe" }
  Copy-Item $exe $Stage
  Get-ChildItem $BuildDir -Filter *.dll -File -ErrorAction SilentlyContinue | Copy-Item -Destination $Stage
  $runtimeDlls = @("msvcp140.dll","msvcp140_1.dll","msvcp140_2.dll","msvcp140_atomic_wait.dll","vcruntime140.dll","vcruntime140_1.dll","vcruntime140_threads.dll","concrt140.dll")
  $roots = @()
  if ($env:VCToolsRedistDir -and (Test-Path $env:VCToolsRedistDir)) { $roots += $env:VCToolsRedistDir }
  $vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
  if (Test-Path $vswhere) {
    $vs = & $vswhere -latest -products * -property installationPath
    if ($vs) { $roots += (Join-Path $vs "VC/Redist/MSVC") }
  }
  $redist = $null
  foreach ($root in ($roots | Select-Object -Unique)) {
    if (Test-Path $root) {
      # Newest redist first: enumeration order is arbitrary and picking an
      # older MSVC redist than the build headers breaks the std::mutex ABI
      # (mtx_do_lock AV). Sort version dirs descending (14.52 > 14.44 ...).
      $redist = Get-ChildItem $root -Recurse -Directory -ErrorAction SilentlyContinue |
        Where-Object { $_.Name -like "Microsoft.VC*.CRT" -and $_.FullName -match "[\\/]x64[\\/]" } |
        Where-Object { (Test-Path (Join-Path $_.FullName "vcruntime140.dll")) -and (Test-Path (Join-Path $_.FullName "msvcp140.dll")) } |
        Sort-Object FullName -Descending |
        Select-Object -First 1
      if ($redist) { break }
    }
  }
  foreach ($dll in $runtimeDlls) {
    $src = if ($redist -and (Test-Path (Join-Path $redist.FullName $dll))) { Join-Path $redist.FullName $dll } else { Join-Path "$env:WINDIR\System32" $dll }
    if (Test-Path $src) { Copy-Item $src $Stage -Force }
    elseif ($dll -in @("msvcp140.dll","vcruntime140.dll","vcruntime140_1.dll")) { throw "Required MSVC runtime DLL not found: $dll" }
  }
  if (Test-Path "$BuildDir\vulkan") { Copy-Item "$BuildDir\vulkan" $Stage -Recurse }
  New-Item -ItemType File -Force "$Stage\gamecontrollerdb.txt" | Out-Null
  Copy-Item "$RepoRoot\recomplauncher.json" "$Stage"
  # No settings.toml in bundle root: it would replace the player's on every
  # update. Defaults are written on first start / by config.new instead.
  Copy-Item "$RepoRoot\README.md" "$Stage"
  New-Item -ItemType Directory -Force "$Stage\tools", "$Stage\docs" | Out-Null
  Copy-Item "$RepoRoot\scripts\extract_game.py" "$Stage\tools"
  Copy-Item "$RepoRoot\scripts\verify_input.py" "$Stage\tools"
  Copy-Item -Path @("$RepoRoot\docs\ONLINE.md","$RepoRoot\docs\FEATURES.md","$RepoRoot\docs\BUILDING.md","$RepoRoot\docs\DLC-UPDATE.md") -Destination "$Stage\docs"
  # rexglue.exe can import SDK-owned DLLs; ship the SDK bin runtime beside it.
  if (Test-Path $SdkBin) {
    Get-ChildItem $SdkBin -Filter *.dll -File -ErrorAction SilentlyContinue | Copy-Item -Destination $Stage -Force
  }
  if (Test-Path "$SdkBin\rexglue.exe") { Copy-Item "$SdkBin\rexglue.exe" "$Stage" -Force }
  & "$RepoRoot\scripts\audit_windows.ps1" -Dir $Stage
  if ($LASTEXITCODE -ne 0) { throw "audit_windows failed" }
  if (Test-Path $Out) { Remove-Item $Out }
  Compress-Archive -Path "$Stage\*" -DestinationPath $Out
  Write-Host "packaged: $Out"
} finally { Remove-Item $Stage -Recurse -Force -ErrorAction SilentlyContinue }