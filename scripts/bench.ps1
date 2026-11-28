param(
  [int]$Runs = 3,
  [string]$OutFile = ''
)

# Measures the numbers For4er is allowed to claim publicly.
# Everything comes from `for4er --selftest`, which opens real tabs, waits for them to
# render, and samples the OS process tree.
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
$exe = Join-Path $root 'build\for4er.exe'
if (-not (Test-Path $exe)) { throw "Build first: scripts\build.ps1" }

$rows = @()
for ($i = 1; $i -le $Runs; $i++) {
  $out = Join-Path $root ".cache\bench-$i.json"
  New-Item -ItemType Directory -Force -Path (Split-Path $out) | Out-Null
  Remove-Item $out -ErrorAction SilentlyContinue

  $p = Start-Process -FilePath $exe -ArgumentList '--selftest', $out -PassThru
  if (-not $p.WaitForExit(90000)) { $p.Kill(); throw "selftest timed out on run $i" }
  if (-not (Test-Path $out)) { throw "selftest produced no report on run $i" }

  $j = Get-Content $out -Raw | ConvertFrom-Json
  if (-not $j.ok) { throw "selftest failed on run ${i}: $($j.detail)" }
  $rows += $j
}

function Median($values) {
  $sorted = $values | Sort-Object
  $mid = [int][math]::Floor($sorted.Count / 2)
  if ($sorted.Count % 2 -eq 1) { return $sorted[$mid] }
  return ($sorted[$mid - 1] + $sorted[$mid]) / 2
}

$ready = $rows | ForEach-Object { [double]$_.readyMs }
$private = $rows | ForEach-Object { [double]$_.privateBytes }
$working = $rows | ForEach-Object { [double]$_.workingSetBytes }
$checks = $rows | ForEach-Object { "$($_.checksPassed)/$($_.checks)" }

$summary = [pscustomobject]@{
  generatedAt     = (Get-Date).ToString('yyyy-MM-dd')
  machine         = $env:PROCESSOR_IDENTIFIER
  runs            = $Runs
  version         = $rows[0].version
  engine          = $rows[0].engine
  firstTabReadyMs = [int](Median $ready)
  privateMemoryMB = [int]([math]::Round((Median $private) / 1MB))
  workingSetMB    = [int]([math]::Round((Median $working) / 1MB))
  checks          = $checks -join ', '
  processes       = ($rows | ForEach-Object { $_.processes } | Sort-Object -Unique) -join '/'
}

$summary | Format-List
if ($OutFile) {
  $summary | ConvertTo-Json | Set-Content -Path $OutFile -Encoding utf8
  Write-Host "Wrote $OutFile"
}
