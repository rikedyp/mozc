# Copyright 2026, Dyalog Ltd.
# SPDX-License-Identifier: BSD-3-Clause

# Builds the APL IME's Windows installer, aplime-<version>-windows-x64-setup.exe,
# in $env:APLIME_PACKAGE_DIR (default: ..\out\packages, beside src\). See
# docs/build_aplime.md.
#
# Needs what check_windows.ps1 needs, plus Inno Setup 7 (ISCC.exe on PATH, in
# $env:APLIME_ISCC, or in its default folder). Builds the 64-bit and 32-bit
# text service DLLs, the settings program and the register tool with
# "-c opt", then compiles win32\installer\aplime.iss.
#
# Unsigned by default. To sign the binaries, the setup program and its
# uninstaller, set $env:APLIME_WIN_SIGN_ARGS to the arguments for
# "signtool sign" before the file name, e.g.
#   /fd sha256 /tr http://timestamp.example /td sha256 /sha1 <thumbprint>
# signtool.exe must then be on PATH (it comes with the Windows SDK).
#
# Set $env:APLIME_BAZEL_STARTUP for Bazel startup options; arguments go to
# "bazelisk build".
$ErrorActionPreference = 'Stop'

# Runs bazelisk and returns its standard output. Its log goes to stderr,
# which Windows PowerShell would turn into errors under 'Stop'. The wrapper
# in bazel\bazel_wrapper also prints BAZEL_* settings to stdout first.
function Get-BazelOutput([string[]]$BazelArgs) {
  $saved = $ErrorActionPreference
  $ErrorActionPreference = 'Continue'
  try {
    $output = & bazelisk @BazelArgs 2>$null
    if ($LASTEXITCODE -ne 0) { throw "bazelisk $BazelArgs failed" }
    return $output
  } finally {
    $ErrorActionPreference = $saved
  }
}

$src = Resolve-Path (Join-Path $PSScriptRoot '..\..')
Set-Location $src

if (-not (Test-Path 'third_party\llvm\bin\clang-cl.exe')) {
  Write-Error ('third_party\llvm\bin\clang-cl.exe is missing. Run: ' +
    'python build_tools\update_deps.py --noqt --noninja --nowix')
}

$iscc = $env:APLIME_ISCC
if (-not $iscc) {
  $cmd = Get-Command ISCC.exe -ErrorAction SilentlyContinue
  if ($cmd) { $iscc = $cmd.Source }
}
if (-not $iscc) {
  $iscc = @("$env:ProgramFiles\Inno Setup 7\ISCC.exe",
            "${env:ProgramFiles(x86)}\Inno Setup 7\ISCC.exe") |
    Where-Object { Test-Path $_ } | Select-Object -First 1
}
if (-not $iscc) {
  Write-Error 'ISCC.exe (Inno Setup 7) not found; set APLIME_ISCC.'
}

$version = (& python build_tools\aplime\aplime_version.py).Trim()
$out = $env:APLIME_PACKAGE_DIR
if (-not $out) { $out = Join-Path $src '..\out\packages' }
New-Item -ItemType Directory -Force $out | Out-Null
$out = (Resolve-Path $out).Path

$targets = @(
  '//win32/aplime:aplime_tip64'
  '//win32/aplime:aplime_tip32'
  '//win32/aplime:aplime_settings'
  '//win32/aplime:aplime_register'
)
$startup = @()
if ($env:APLIME_BAZEL_STARTUP) {
  $startup = @($env:APLIME_BAZEL_STARTUP -split '\s+' | Where-Object { $_ })
}
$flags = @('--config', 'oss_windows', '-c', 'opt') + $args
$ErrorActionPreference = 'Continue'
$buildArgs = $startup + @('build') + $flags + @('--') + $targets
& bazelisk @buildArgs
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
$ErrorActionPreference = 'Stop'

# Each target builds in its own configuration (the 32-bit DLL for
# windows-x86_32), so ask Bazel where each file is.
$execRoot = (Get-BazelOutput ($startup + @('info') + $flags +
  @('execution_root')) | Select-Object -Last 1).Trim()
$stage = Join-Path ([IO.Path]::GetTempPath()) "aplime-stage-$PID"
if (Test-Path $stage) { Remove-Item -Recurse -Force $stage }
New-Item -ItemType Directory $stage | Out-Null
try {
  foreach ($target in $targets) {
    $files = Get-BazelOutput ($startup + @('cquery') + $flags +
      @('--output=files', $target))
    foreach ($f in $files) {
      if ($f -match '^bazel-out/.*\.(dll|exe)$') {
        Copy-Item (Join-Path $execRoot $f) $stage
      }
    }
  }
  Copy-Item ..\LICENSE (Join-Path $stage 'LICENSE')
  Copy-Item data\installer\credits_en.html $stage
  foreach ($name in 'aplime_tip64.dll', 'aplime_tip32.dll',
                    'aplime_settings.exe', 'aplime_register.exe') {
    if (-not (Test-Path (Join-Path $stage $name))) {
      Write-Error "$name was not built"
    }
  }

  $isccArgs = @("/DAppVersion=$version", "/DStageDir=$stage",
                "/DOutputDir=$out", '/Q')
  if ($env:APLIME_WIN_SIGN_ARGS) {
    $signArgs = $env:APLIME_WIN_SIGN_ARGS -split '\s+' | Where-Object { $_ }
    foreach ($name in 'aplime_tip64.dll', 'aplime_tip32.dll',
                      'aplime_settings.exe', 'aplime_register.exe') {
      & signtool.exe sign @signArgs (Join-Path $stage $name)
      if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    }
    $isccArgs += @('/DSign', "/Saplime=signtool.exe sign $($env:APLIME_WIN_SIGN_ARGS) `$f")
  }
  & $iscc @isccArgs win32\installer\aplime.iss
  if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
} finally {
  Remove-Item -Recurse -Force $stage -ErrorAction SilentlyContinue
}
Write-Output "Package: $out\aplime-$version-windows-x64-setup.exe"
