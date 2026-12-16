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
  # The text service DLL.
  '//win32/tip:mozc_tip64'
  # Key event handling, which has the APL changes. (tsf_profile, which also
  # has them, is a library without a test.)
  '//win32/base:keyevent_handler_test'
  # The server, which the text service still talks to on master.
  '//server:mozc_server_win'
  '//session:session_test'
)

$startup = @()
if ($env:APLIME_BAZEL_STARTUP) {
  $startup = $env:APLIME_BAZEL_STARTUP -split '\s+' | Where-Object { $_ }
}

# -c opt rather than --config release_build: the same optimised code without
# stripping log messages, which tests may look at. The output is about 1.8 GB;
# fastbuild and dbg add debug information and would need more disk.
$bazelArgs = $startup + @('test', '--config', 'oss_windows', '-c', 'opt',
  '--test_output=errors') + $args + @('--') + $targets
& bazelisk @bazelArgs
exit $LASTEXITCODE
