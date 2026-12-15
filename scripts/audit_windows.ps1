# Windows bundle audit: every DLL the exe (transitively, one level via
# dumpbin dependents of bundled DLLs) needs must be bundled or a known
# Windows system DLL. Run from a VS developer shell (dumpbin on PATH).
param([Parameter(Mandatory=$true)][string]$Dir)
$ErrorActionPreference = "Stop"
$system = @("kernel32.dll","user32.dll","gdi32.dll","advapi32.dll","shell32.dll",
  "ole32.dll","oleaut32.dll","uuid.dll","ws2_32.dll","winmm.dll","version.dll",
  "bcrypt.dll","crypt32.dll","setupapi.dll","dwmapi.dll","imm32.dll","shlwapi.dll",
  "psapi.dll","ntdll.dll","msvcp140.dll","vcruntime140.dll","vcruntime140_1.dll",
  "api-ms-win-crt-runtime-l1-1-0.dll","api-ms-win-crt-heap-l1-1-0.dll",
  "api-ms-win-crt-stdio-l1-1-0.dll","api-ms-win-crt-string-l1-1-0.dll",
  "api-ms-win-crt-math-l1-1-0.dll","api-ms-win-crt-locale-l1-1-0.dll",
  "api-ms-win-crt-convert-l1-1-0.dll","api-ms-win-crt-utility-l1-1-0.dll",
  "api-ms-win-crt-time-l1-1-0.dll","api-ms-win-crt-filesystem-l1-1-0.dll",
  "api-ms-win-crt-environment-l1-1-0.dll")
$fail = $false
$queue = @("$Dir\castle_crashers.exe")
$seen = @{}
while ($queue.Count -gt 0) {
  $file = $queue[0]; $queue = $queue[1..($queue.Count-1)]
  if ($seen.ContainsKey($file)) { continue }; $seen[$file] = $true
  $deps = (dumpbin /dependents $file 2>$null | Select-String -Pattern "^\s+(\S+\.dll)\s*$").Matches.Groups[1].Value
  foreach ($dep in $deps) {
    if (Test-Path "$Dir\$dep") { $queue += "$Dir\$dep" }
    elseif ($system -contains $dep.ToLower()) { }
    else { Write-Host "AUDIT FAIL: $file needs $dep (not bundled, not system)"; $fail = $true }
  }
}
if (-not $fail) { Write-Host "audit_windows: OK ($Dir)" }
if ($fail) { exit 1 }
