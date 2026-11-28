param(
  [switch]$Clean,
  [switch]$Test,
  [ValidateSet('Debug', 'Release')]
  [string]$Config = 'Release'
)

# Configures and builds For4er with the LLVM-MinGW toolchain.
# No MSVC is required (or supported) for this project.
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
Set-Location $root

function Resolve-Clang {
  if ($env:F4_CXX -and (Test-Path $env:F4_CXX)) { return (Resolve-Path $env:F4_CXX).Path }
  $cmd = Get-Command clang++.exe -ErrorAction SilentlyContinue
  if ($cmd) { return $cmd.Source }
  throw "clang++ not found. Install LLVM-MinGW (winget install MartinStorsjo.LLVM-MinGW.UCRT) or set F4_CXX."
}

function Get-AsciiToolchain([string]$exe) {
  # mingw32-make fails to launch a compiler whose path contains non-ASCII characters
  # (common when the Windows profile name is not Latin). Mirror it through a junction.
  if ($exe -notmatch '[^\x20-\x7E]') { return $exe }
  $real = Split-Path -Parent $exe
  foreach ($base in @('C:\tools', (Join-Path $env:PUBLIC 'for4er-tools'))) {
    $link = Join-Path $base 'llvm-mingw'
    if (-not (Test-Path (Join-Path $link 'clang++.exe'))) {
      New-Item -ItemType Directory -Force -Path $base | Out-Null
      if (Test-Path $link) { Remove-Item $link -Recurse -Force -ErrorAction SilentlyContinue }
      try { New-Item -ItemType Junction -Path $link -Target $real | Out-Null } catch { continue }
    }
    if (Test-Path (Join-Path $link 'clang++.exe')) { return (Join-Path $link 'clang++.exe') }
  }
  throw "Toolchain path contains non-ASCII characters and no ASCII junction could be created. Set F4_CXX to an ASCII path."
}

& (Join-Path $PSScriptRoot 'fetch-webview2.ps1')
$sdkHeader = Join-Path $root 'vendor\webview2\include\WebView2.h'
if (-not (Test-Path $sdkHeader)) { throw "WebView2 SDK fetch failed (missing vendor/webview2)." }

$cxx = Get-AsciiToolchain (Resolve-Clang)
$bin = Split-Path -Parent $cxx
$make = Join-Path $bin 'mingw32-make.exe'
if (-not (Test-Path $make)) { throw "mingw32-make.exe not found next to $cxx" }
$env:PATH = "$bin;$env:PATH"

if ($Clean) { Remove-Item (Join-Path $root 'build') -Recurse -Force -ErrorAction SilentlyContinue }

cmake -S . -B build -G "MinGW Makefiles" `
  "-DCMAKE_CXX_COMPILER=$cxx" `
  "-DCMAKE_MAKE_PROGRAM=$make" `
  "-DCMAKE_BUILD_TYPE=$Config"
if ($LASTEXITCODE -ne 0) { throw "CMake configure failed." }

cmake --build build -j 8
if ($LASTEXITCODE -ne 0) { throw "Build failed." }

if ($Test) {
  ctest --test-dir build --output-on-failure
  if ($LASTEXITCODE -ne 0) { throw "Tests failed." }
}

Write-Host ""
Write-Host "Binary: $(Join-Path $root 'build\for4er.exe')"
exit 0
