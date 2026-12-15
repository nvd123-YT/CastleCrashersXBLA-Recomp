# Windows bundle audit: recursively inspect every bundled PE executable/DLL.
param([Parameter(Mandatory=$true)][string]$Dir)
$ErrorActionPreference = "Stop"
function Find-Tool {
  $cmd = Get-Command dumpbin -ErrorAction SilentlyContinue
  if ($cmd) { return @{ Exe = $cmd.Source; Mode = "dumpbin" } }
  $found = Get-ChildItem "C:\Program Files\Microsoft Visual Studio\*\*\VC\Tools\MSVC\*\bin\Hostx64\x64\dumpbin.exe" -ErrorAction SilentlyContinue | Select-Object -First 1
  if ($found) { return @{ Exe = $found.FullName; Mode = "dumpbin" } }
  $llvm = "C:\Program Files\LLVM\bin\llvm-objdump.exe"
  if (Test-Path $llvm) { return @{ Exe = $llvm; Mode = "llvm" } }
  throw "audit_windows: no dumpbin or llvm-objdump found"
}
function Get-Dependents([string]$File, $Tool) {
  if ($Tool.Mode -eq "dumpbin") {
    $out = & $Tool.Exe /nologo /dependents $File 2>&1
    if ($LASTEXITCODE -ne 0) { throw "dumpbin failed for $File : $out" }
    return @($out | ForEach-Object { if ($_ -match '^\s+([A-Za-z0-9_.-]+\.dll)\s*$') { $Matches[1].ToLowerInvariant() } })
  }
  $out = & $Tool.Exe -p $File 2>&1
  if ($LASTEXITCODE -ne 0) { throw "llvm-objdump failed for $File : $out" }
  return @($out | ForEach-Object { if ($_ -match 'DLL Name:\s*(\S+\.dll)') { $Matches[1].ToLowerInvariant() } })
}
# Deliberately exclude MSVC CRT DLLs: they must be shipped beside the game.
$system = @("kernel32.dll","user32.dll","gdi32.dll","advapi32.dll","shell32.dll","ole32.dll","oleaut32.dll","uuid.dll","ws2_32.dll","winmm.dll","version.dll","bcrypt.dll","crypt32.dll","setupapi.dll","dwmapi.dll","imm32.dll","shlwapi.dll","psapi.dll","ntdll.dll","api-ms-win-crt-runtime-l1-1-0.dll","api-ms-win-crt-heap-l1-1-0.dll","api-ms-win-crt-stdio-l1-1-0.dll","api-ms-win-crt-string-l1-1-0.dll","api-ms-win-crt-math-l1-1-0.dll","api-ms-win-crt-locale-l1-1-0.dll","api-ms-win-crt-convert-l1-1-0.dll","api-ms-win-crt-utility-l1-1-0.dll","api-ms-win-crt-time-l1-1-0.dll","api-ms-win-crt-filesystem-l1-1-0.dll","api-ms-win-crt-environment-l1-1-0.dll","api-ms-win-crt-conio-l1-1-0.dll","api-ms-win-crt-process-l1-1-0.dll","api-ms-win-crt-multibyte-l1-1-0.dll","api-ms-win-crt-synch-l1-1-0.dll","bcryptprimitives.dll","normaliz.dll","secur32.dll","wintrust.dll","dxgi.dll","d3d11.dll","d3d12.dll","dxguid.dll","hid.dll","xinput1_4.dll","xinput1_3.dll","xinput9_1_0.dll","mf.dll","mfplat.dll","mfreadwrite.dll","mfuuid.dll","avrt.dll","msacm32.dll","timeapi.dll")
$tool = Find-Tool
$queue = @()
Get-ChildItem $Dir -Recurse -File | Where-Object { $_.Extension -in @(".exe",".dll") } | ForEach-Object { $queue += $_.FullName }
$seen = @{}
$fail = $false
while ($queue.Count -gt 0) {
  $file = $queue[0]
  if ($queue.Count -gt 1) { $queue = $queue[1..($queue.Count-1)] } else { $queue = @() }
  if ($seen.ContainsKey($file)) { continue }
  $seen[$file] = $true
  foreach ($dep in (Get-Dependents $file $tool)) {
    $bundled = Get-ChildItem $Dir -Recurse -File -Filter *.dll | Where-Object { $_.Name.ToLowerInvariant() -eq $dep } | Select-Object -First 1
    if ($bundled) { $queue += $bundled.FullName }
    elseif (($system -contains $dep -or $dep.StartsWith("api-ms-win-") -or $dep.StartsWith("ext-ms-win-") -or (Test-Path (Join-Path "$env:WINDIR\\System32" $dep))) -and $dep -notmatch "^(msvcp|vcruntime|concrt|vcomp).*\\.dll$") { }
    else { Write-Error "AUDIT FAIL: $file requires $dep (not bundled/system)"; $fail = $true }
  }
}
if ($fail) { exit 1 }
Write-Host "audit_windows: OK ($Dir)"