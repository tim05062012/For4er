param(
  [string]$Version = "1.0.4370.26"
)

# Fetches the pinned WebView2 SDK into vendor/webview2.
# The header is only needed at build time; WebView2Loader.dll ships next to for4er.exe.
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$dest = Join-Path $root 'vendor\webview2'
$header = Join-Path $dest 'include\WebView2.h'
$dll = Join-Path $dest 'x64\WebView2Loader.dll'

if ((Test-Path $header) -and (Test-Path $dll)) {
  Write-Host "WebView2 SDK already vendored ($Version)."
  return
}

$cache = Join-Path $root '.cache'
New-Item -ItemType Directory -Force -Path $cache, (Split-Path $header), (Split-Path $dll) | Out-Null

$nupkg = Join-Path $cache "microsoft.web.webview2.$Version.nupkg"
if (-not (Test-Path $nupkg)) {
  $url = "https://api.nuget.org/v3-flatcontainer/microsoft.web.webview2/$Version/microsoft.web.webview2.$Version.nupkg"
  Write-Host "Downloading $url"
  Invoke-WebRequest -Uri $url -OutFile $nupkg
}

$zip = Join-Path $cache 'webview2.zip'
Copy-Item $nupkg $zip -Force
$extract = Join-Path $cache 'webview2-sdk'
if (Test-Path $extract) { Remove-Item $extract -Recurse -Force }
Expand-Archive -Path $zip -DestinationPath $extract -Force

Copy-Item (Join-Path $extract 'build\native\include\WebView2.h') (Join-Path $dest 'include') -Force
Copy-Item (Join-Path $extract 'build\native\include\WebView2EnvironmentOptions.h') (Join-Path $dest 'include') -Force
Copy-Item (Join-Path $extract 'build\native\x64\WebView2Loader.dll') (Join-Path $dest 'x64') -Force
Copy-Item (Join-Path $extract 'LICENSE.txt') $dest -Force

Write-Host "Vendored WebView2 SDK $Version into vendor/webview2."
