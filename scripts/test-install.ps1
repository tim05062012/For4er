param(
  [Parameter(Mandatory = $true)][string]$Setup
)

# Round-trips the installer in silent mode against a throwaway directory.
# Shortcuts and registry entries are skipped so this is safe to run in CI.
$ErrorActionPreference = 'Stop'
$dir = Join-Path $env:TEMP ('f4-setup-test-' + [guid]::NewGuid().ToString('N').Substring(0, 8))

function Invoke-Setup([string[]]$arguments) {
  $p = Start-Process -FilePath $Setup -ArgumentList $arguments -Wait -PassThru
  return $p.ExitCode
}

try {
  $code = Invoke-Setup @('--silent', '--dir', $dir, '--no-shortcuts', '--no-registry')
  if ($code -ne 0) { throw "install failed with exit code $code" }

  foreach ($file in 'for4er.exe', 'WebView2Loader.dll', 'For4erSetup.exe') {
    if (-not (Test-Path (Join-Path $dir $file))) { throw "install did not produce $file" }
  }

  $verFile = Join-Path $dir 'version.txt'
  $p = Start-Process -FilePath (Join-Path $dir 'for4er.exe') -ArgumentList '--version' `
    -Wait -PassThru -NoNewWindow -RedirectStandardOutput $verFile
  if ($p.ExitCode -ne 0) { throw "installed binary failed with $($p.ExitCode)" }
  $version = Get-Content $verFile -Raw
  if ($version -notmatch 'For4er \d+\.\d+\.\d+') {
    throw "installed binary did not report a version: $version"
  }

  $code = Invoke-Setup @('--silent', '--uninstall', '--dir', $dir, '--no-shortcuts', '--no-registry')
  if ($code -ne 0) { throw "uninstall failed with exit code $code" }
  if (Test-Path (Join-Path $dir 'for4er.exe')) { throw 'uninstall left for4er.exe behind' }
  if (Test-Path (Join-Path $dir 'WebView2Loader.dll')) { throw 'uninstall left the loader behind' }

  Write-Host "setup roundtrip ok ($version)"
}
finally {
  Remove-Item $dir -Recurse -Force -ErrorAction SilentlyContinue
}
