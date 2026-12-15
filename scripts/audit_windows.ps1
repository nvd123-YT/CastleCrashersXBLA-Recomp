# Windows bundle audit: every DLL the exe transitively needs must be bundled
# or a known Windows system DLL. Finds dumpbin in VS installs (it is not on
# PATH outside a developer shell), falling back to LLVM's llvm-objdump.
param([Parameter(Mandatory=$true)][string]$Dir)
$ErrorActionPreference = "Stop"

function Find-Tool {
  $cmd = Get-Command dumpbin -ErrorAction SilentlyContinue
  if ($cmd) { return @{ Exe = $cmd.Source; Mode = "dumpbin" } }
  $found = Get-ChildItem "C:\Program Files\Microsoft Visual Studio\*\*\VC\Tools\MSVC\*\bin\Hostx64\x64\dumpbin.exe" -ErrorAction SilentlyContinue | Sort-Object FullName -Descending | Select-Object -First 1
  if ($found) { return @{ Exe = $found.FullName; Mode = "dumpbin" } }
  foreach ($candidate in @("C:\Program Files\LLVM\bin\llvm-objdump.exe", "C:\Program Files\LLVM\bin\llvm-readobj.exe")) {
    if (Test-Path $candidate) { return @{ Exe = $candidate; Mode = "llvm" } }
  }
  throw "audit_windows: no dumpbin or llvm-objdump found"
}

function Get-Dependents([string]$File, $Tool) {
  if ($Tool.Mode -eq "dumpbin") {
    $out = & $Tool.Exe /dependents $File 2>$null
    return @($out | ForEach-Object { if ($_ -match '^\s+(\S+\.dll)\s*$') { $Matches[1].ToLower() } })
  }
  $out = & $Tool.Exe -p $File 2>$null
  return @($out | ForEach-Object { if ($_ -match 'DLL Name:\s*(\S+\.dll)') { $Matches[1].ToLower() } })
}

$system = @("kernel32.dll","user32.dll","gdi32.dll","advapi32.dll","shell32.dll",
  "ole32.dll","oleaut32.dll","uuid.dll","ws2_32.dll","winmm.dll","version.dll",
  "bcrypt.dll","crypt32.dll","setupapi.dll","dwmapi.dll","imm32.dll","shlwapi.dll",
  "psapi.dll","ntdll.dll","msvcp140.dll","msvcp140_1.dll","msvcp140_2.dll",
  "vcruntime140.dll","vcruntime140_1.dll","vcruntime140_threads.dll",
  "api-ms-win-crt-runtime-l1-1-0.dll","api-ms-win-crt-heap-l1-1-0.dll",
  "api-ms-win-crt-stdio-l1-1-0.dll","api-ms-win-crt-string-l1-1-0.dll",
  "api-ms-win-crt-math-l1-1-0.dll","api-ms-win-crt-locale-l1-1-0.dll",
  "api-ms-win-crt-convert-l1-1-0.dll","api-ms-win-crt-utility-l1-1-0.dll",
  "api-ms-win-crt-time-l1-1-0.dll","api-ms-win-crt-filesystem-l1-1-0.dll",
  "api-ms-win-crt-environment-l1-1-0.dll","api-ms-win-crt-conio-l1-1-0.dll",
  "api-ms-win-crt-process-l1-1-0.dll","api-ms-win-crt-multibyte-l1-1-0.dll",
  "api-ms-win-crt-synch-l1-1-0.dll","api-ms-win-core-libraryloader-l1-1-0.dll",
  "api-ms-win-core-synch-l1-1-0.dll","api-ms-win-core-processthreads-l1-1-0.dll",
  "api-ms-win-core-memory-l1-1-0.dll","api-ms-win-core-string-l1-1-0.dll",
  "api-ms-win-core-file-l1-1-0.dll","api-ms-win-core-errorhandling-l1-1-0.dll",
  "api-ms-win-core-handle-l1-1-0.dll","api-ms-win-core-heap-l1-1-0.dll",
  "api-ms-win-core-sysinfo-l1-1-0.dll","api-ms-win-core-timezone-l1-1-0.dll",
  "api-ms-win-core-console-l1-1-0.dll","api-ms-win-core-localization-l1-2-0.dll",
  "api-ms-win-core-processtopology-l1-1-0.dll","api-ms-win-core-profile-l1-1-0.dll",
  "bcryptprimitives.dll","normaliz.dll","secur32.dll","wintrust.dll",
  "dxgi.dll","d3d11.dll","d3d12.dll","dxguid.dll","hid.dll","xinput1_4.dll",
  "xinput1_3.dll","xinput9_1_0.dll","mf.dll","mfplat.dll","mfreadwrite.dll",
  "mfuuid.dll","avrt.dll","msacm32.dll","timeapi.dll","winmm.dll")

$tool = Find-Tool
Write-Host "audit_windows: using $($tool.Exe)"
$fail = $false
$queue = @("$Dir\castle_crashers.exe")
if (Test-Path "$Dir\rexglue.exe") { $queue += "$Dir\rexglue.exe" }
$seen = @{}
while ($queue.Count -gt 0) {
  $file = $queue[0]
  if ($queue.Count -gt 1) { $queue = $queue[1..($queue.Count-1)] } else { $queue = @() }
  if ($seen.ContainsKey($file)) { continue }
  $seen[$file] = $true
  foreach ($dep in (Get-Dependents $file $tool)) {
    $bundled = Get-ChildItem "$Dir\*.dll" -ErrorAction SilentlyContinue |
      Where-Object { $_.Name.ToLower() -eq $dep } | Select-Object -First 1
    if ($bundled) { $queue += $bundled.FullName }
    elseif ($system -contains $dep) { }
    else { Write-Host "AUDIT FAIL: $file needs $dep (not bundled, not system)"; $fail = $true }
  }
}
if (-not $fail) { Write-Host "audit_windows: OK ($Dir)" }
if ($fail) { exit 1 }
