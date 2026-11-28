param(
  [Parameter(Mandatory = $true)][string]$Binary,
  [Parameter(Mandatory = $true)][string]$Loader
)

# Verifies portable mode: with a `for4er.portable` marker next to the exe, config and
# session must live under <exe>\data instead of AppData.
$ErrorActionPreference = 'Stop'
$dir = Join-Path $env:TEMP ('f4-portable-test-' + [guid]::NewGuid().ToString('N').Substring(0, 8))

try {
  New-Item -ItemType Directory -Force -Path $dir | Out-Null
  Copy-Item $Binary (Join-Path $dir 'for4er.exe')
  Copy-Item $Loader (Join-Path $dir 'WebView2Loader.dll')
  Set-Content -Path (Join-Path $dir 'for4er.portable') -Value 'test' -Encoding ascii

  $out = Join-Path $dir 'paths.txt'
  $p = Start-Process -FilePath (Join-Path $dir 'for4er.exe') -ArgumentList '--paths' `
    -Wait -PassThru -NoNewWindow -RedirectStandardOutput $out
  if ($p.ExitCode -ne 0) { throw "for4er --paths failed with $($p.ExitCode)" }

  $text = Get-Content $out -Raw
  if ($text -notmatch 'mode=portable') { throw "expected portable mode, got: $text" }
  if ($text -notmatch [regex]::Escape((Join-Path $dir 'data'))) { throw "data folder not next to exe: $text" }

  # Installed layout: no marker -> AppData (roaming for config, local for the profile).
  Remove-Item (Join-Path $dir 'for4er.portable') -Force
  $p = Start-Process -FilePath (Join-Path $dir 'for4er.exe') -ArgumentList '--paths' `
    -Wait -PassThru -NoNewWindow -RedirectStandardOutput $out
  if ($p.ExitCode -ne 0) { throw "for4er --paths failed with $($p.ExitCode)" }
  $text = Get-Content $out -Raw
  if ($text -notmatch 'mode=installed') { throw "expected installed mode, got: $text" }
  if ($text -notmatch 'Roaming\\For4er\\for4er\.ini') {
    throw "installed layout should keep config in AppData\Roaming: $text"
  }

  Write-Host 'portable/installed path selection ok'
}
finally {
  Remove-Item $dir -Recurse -Force -ErrorAction SilentlyContinue
}
