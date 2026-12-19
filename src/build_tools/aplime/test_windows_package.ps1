# Copyright 2026, Dyalog Ltd.
# SPDX-License-Identifier: BSD-3-Clause

# Tests the APL IME's Windows installer: installs it silently, checks what
# it registered, installs it again over itself (an upgrade), then uninstalls
# it and checks that it is gone. Run as administrator, on a machine where
# the APL IME is not installed:
#
#   test_windows_package.ps1 <aplime-...-setup.exe>
#
# It checks the COM server in both registry views (the 64-bit DLL for
# 64-bit apps, the 32-bit DLL for 32-bit apps), the TSF profile, the Active
# Setup entry that switches the IME on for each person at sign-in, and the
# Start menu entry.
param([Parameter(Mandatory = $true)][string]$Setup)
$ErrorActionPreference = 'Stop'

$clsid = '{DBD48670-8B9A-42BF-9726-CB6C1433F8B7}'
$appGuid = '{A0BA796C-3453-4157-9CE6-129AB478DBC4}'
$app = Join-Path $env:ProgramFiles 'APL IME'
$activeSetup = "HKLM:\Software\Microsoft\Active Setup\Installed Components\$appGuid"
$startMenu = Join-Path $env:ProgramData 'Microsoft\Windows\Start Menu\Programs\APL IME Settings.lnk'
$script:failures = 0

function Check([string]$what, [bool]$ok) {
  if ($ok) { Write-Output "ok   $what" }
  else { Write-Output "FAIL $what"; $script:failures++ }
}

# The InprocServer32 path of our CLSID in one registry view.
function Get-ComServer([Microsoft.Win32.RegistryView]$view) {
  $base = [Microsoft.Win32.RegistryKey]::OpenBaseKey('ClassesRoot', $view)
  $key = $base.OpenSubKey("CLSID\$clsid\InprocServer32")
  if (-not $key) { return $null }
  return $key.GetValue('')
}

function Invoke-Setup([string]$exe, [string[]]$arguments) {
  $p = Start-Process -FilePath $exe -ArgumentList $arguments -Wait -PassThru
  return $p.ExitCode
}

$log = Join-Path $env:TEMP 'aplime-setup-test.log'
foreach ($round in 'install', 'upgrade') {
  $code = Invoke-Setup $Setup @('/VERYSILENT', '/SUPPRESSMSGBOXES',
                                '/NORESTART', "/LOG=$log")
  Check "$round exit code 0 (got $code)" ($code -eq 0)
  Check "${round}: files in $app" ((Test-Path "$app\aplime_tip64.dll") -and
    (Test-Path "$app\aplime_tip32.dll") -and
    (Test-Path "$app\aplime_settings.exe") -and
    (Test-Path "$app\aplime_register.exe"))
  Check "${round}: 64-bit COM server is the 64-bit DLL" (
    (Get-ComServer 'Registry64') -eq "$app\aplime_tip64.dll")
  Check "${round}: 32-bit COM server is the 32-bit DLL" (
    (Get-ComServer 'Registry32') -eq "$app\aplime_tip32.dll")
  Check "${round}: TSF profile registered" (
    Test-Path "HKLM:\Software\Microsoft\CTF\TIP\$clsid\LanguageProfile")
  $stub = (Get-ItemProperty $activeSetup -ErrorAction SilentlyContinue).StubPath
  Check "${round}: Active Setup runs the repair" (
    $stub -eq "`"$app\aplime_settings.exe`" --repair")
  Check "${round}: Start menu entry" (Test-Path $startMenu)
  Check "${round}: needs no restart" (Select-String -Path $log -SimpleMatch -Quiet `
    -Pattern 'Need to restart Windows? No')
}

$uninstaller = Join-Path $app 'unins000.exe'
$code = Invoke-Setup $uninstaller @('/VERYSILENT', '/SUPPRESSMSGBOXES',
                                    '/NORESTART')
Check "uninstall exit code 0 (got $code)" ($code -eq 0)
# The uninstaller finishes in a copy of itself; give it a moment.
for ($i = 0; $i -lt 30 -and (Test-Path "$app\aplime_settings.exe"); $i++) {
  Start-Sleep -Seconds 1
}
Check 'uninstall: programs removed' (-not (Test-Path "$app\aplime_settings.exe"))
Check 'uninstall: 64-bit COM server removed' ($null -eq (Get-ComServer 'Registry64'))
Check 'uninstall: 32-bit COM server removed' ($null -eq (Get-ComServer 'Registry32'))
Check 'uninstall: TSF profile removed' (
  -not (Test-Path "HKLM:\Software\Microsoft\CTF\TIP\$clsid"))
Check 'uninstall: Active Setup entry removed' (-not (Test-Path $activeSetup))
Check 'uninstall: Start menu entry removed' (-not (Test-Path $startMenu))

if ($script:failures) {
  Write-Output "$($script:failures) check(s) failed"
  exit 1
}
Write-Output 'All checks passed'
