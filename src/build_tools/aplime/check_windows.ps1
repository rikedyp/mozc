# Copyright 2026, Dyalog Ltd.
# SPDX-License-Identifier: BSD-3-Clause

# Builds and tests the APL IME for Windows with Bazel, without Qt.
# See docs/build_aplime.md. Extra arguments go to "bazelisk test" before the
# target list, e.g. check_windows.ps1 --jobs=4. $env:APLIME_BAZEL_STARTUP
# holds Bazel startup options, e.g. --output_user_root=C:\ab.

$src = Resolve-Path (Join-Path $PSScriptRoot '..\..')
Set-Location $src

# bazel\bazel_wrapper\bazel.bat uses clang-cl from here; without it Bazel
# looks for a system LLVM and usually fails late with a confusing error.
if (-not (Test-Path 'third_party\llvm\bin\clang-cl.exe')) {
  Write-Error ('third_party\llvm\bin\clang-cl.exe is missing. Run: ' +
    'python build_tools\update_deps.py --noqt --noninja --nowix')
  exit 1
}

$targets = @(
  # The APL core and its tests.
  '//apl/...'
  # The Mozc base and test libraries the frontend still uses, the TSF
  # profile, registrar and text icon in win32/base, and their tests.
  '//base/...'
  '//testing/...'
  '//win32/base/...'
  # The APL IME's Windows frontend: the text service DLL, the settings
  # program, the register tool, and their tests.
  '//win32/aplime:aplime_tip64'
  '//win32/aplime:aplime_settings'
  '//win32/aplime:aplime_register'
  '//win32/aplime:key_translator_test'
  '//win32/aplime:layout_check_test'
  '//win32/aplime:windows_keyboard_test'
  '//win32/aplime:settings_acl_test'
)

$startup = @()
if ($env:APLIME_BAZEL_STARTUP) {
  $startup = @($env:APLIME_BAZEL_STARTUP -split '\s+' | Where-Object { $_ })
}

# -c opt rather than --config release_build: the same optimised code without
# stripping log messages, which tests may look at. The output is about 1.8 GB;
# fastbuild and dbg add debug information and would need more disk.
$bazelArgs = $startup + @('test', '--config', 'oss_windows', '-c', 'opt',
  '--test_output=errors') + $args + @('--') + $targets
& bazelisk @bazelArgs
exit $LASTEXITCODE
