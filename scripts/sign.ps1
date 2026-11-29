param(
  [string[]]$Files = @(),
  [string]$Dist = 'dist'
)

# Signs built binaries when a certificate is configured. Unsigned builds are the default;
# this script is the only place that decides otherwise.
#
#   $env:F4_SIGN_PFX      = path to a .pfx
#   $env:F4_SIGN_PASSWORD = its password (optional)
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot

if (-not $env:F4_SIGN_PFX) {
  Write-Host 'F4_SIGN_PFX is not set: binaries stay unsigned.'
  return
}
if (-not (Test-Path $env:F4_SIGN_PFX)) { throw "PFX not found: $($env:F4_SIGN_PFX)" }

$signtool = (Get-Command signtool.exe -ErrorAction SilentlyContinue).Source
if (-not $signtool) {
  $kitsRoot = "${env:ProgramFiles(x86)}\Windows Kits\10\bin"
  foreach ($kit in (Get-ChildItem $kitsRoot -Directory -ErrorAction SilentlyContinue | Sort-Object Name -Descending)) {
    $candidate = Join-Path $kit.FullName 'x64\signtool.exe'
    if (Test-Path $candidate) { $signtool = $candidate; break }
  }
}
if (-not $signtool) { throw 'signtool.exe not found; install the Windows SDK' }

$targets = @()
if ($Files.Count -gt 0) {
  foreach ($file in $Files) {
    if (Test-Path $file) { $targets += (Resolve-Path $file).Path }
  }
} else {
  $distPath = Join-Path $root $Dist
  if (Test-Path $distPath) {
    $targets += Get-ChildItem $distPath -Filter *.exe | ForEach-Object { $_.FullName }
  }
}
if ($targets.Count -eq 0) { throw 'Nothing to sign' }

foreach ($target in $targets) {
  $arguments = @('sign', '/fd', 'sha256', '/f', $env:F4_SIGN_PFX,
                 '/tr', 'http://timestamp.digicert.com', '/td', 'sha256')
  if ($env:F4_SIGN_PASSWORD) { $arguments += @('/p', $env:F4_SIGN_PASSWORD) }
  $arguments += $target
  & $signtool @arguments
  if ($LASTEXITCODE -ne 0) { throw "signtool failed for $target" }
  Write-Host "signed $target"
}
