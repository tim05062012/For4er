param(
  [string]$Version = ''
)

# Produces the release artifacts in dist/:
#   for4er-<ver>-win64.zip      portable build
#   For4erSetup-<ver>.exe       per-user installer
#   release-notes.md            notes + SHA256, used by CI and gh release
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
Set-Location $root

$exe = Join-Path $root 'build\for4er.exe'
$setup = Join-Path $root 'build\For4erSetup.exe'
if (-not (Test-Path $exe)) { throw 'Build first: scripts\build.ps1' }
if (-not (Test-Path $setup)) { throw 'For4erSetup.exe missing; run scripts\build.ps1' }

if (-not $Version) {
  $header = Join-Path $root 'build\generated\version.h'
  if (Test-Path $header) {
    $match = [regex]::Match((Get-Content $header -Raw), 'FOR4ER_VERSION "([0-9]+\.[0-9]+\.[0-9]+)"')
    if ($match.Success) { $Version = $match.Groups[1].Value }
  }
}
if (-not $Version) { throw 'Cannot determine version; pass -Version' }

$dist = Join-Path $root 'dist'
Remove-Item $dist -Recurse -Force -ErrorAction SilentlyContinue
cmake --install build --prefix dist | Out-Null

$zip = Join-Path $dist "for4er-$Version-win64.zip"
Compress-Archive -Path (Join-Path $dist 'for4er.exe'),
  (Join-Path $dist 'WebView2Loader.dll'),
  (Join-Path $dist 'README.md'),
  (Join-Path $dist 'for4er.portable') `
  -DestinationPath $zip -Force

$setupOut = Join-Path $dist "For4erSetup-$Version.exe"
Copy-Item $setup $setupOut -Force

$zipHash = (Get-FileHash $zip -Algorithm SHA256).Hash
$setupHash = (Get-FileHash $setupOut -Algorithm SHA256).Hash

$notesSource = Join-Path $root "docs\releases\v$Version.md"
if (Test-Path $notesSource) {
  $body = (Get-Content $notesSource -Raw -Encoding utf8).TrimEnd()
} else {
  $body = "For4er $Version`n`nPortable build and per-user installer. Windows x64; requires the WebView2 runtime."
}
$body = $body + "`n`nSHA256`n  for4er-$Version-win64.zip  $zipHash`n  For4erSetup-$Version.exe  $setupHash`n"
$utf8 = New-Object System.Text.UTF8Encoding($false)
[System.IO.File]::WriteAllText((Join-Path $dist 'release-notes.md'), $body, $utf8)

Write-Output "version=$Version"
Write-Output "zip=$zip"
Write-Output "setup=$setupOut"
Write-Output "notes=$(Join-Path $dist 'release-notes.md')"
