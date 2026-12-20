param(
  [string]$Files = ''
)

# Fails if a built binary imports a compiler runtime DLL (libc++, libunwind, libgcc,
# libstdc++, libwinpthread). Those ship with the toolchain, not with Windows, and are the
# classic "missing library" error on a clean machine.
$ErrorActionPreference = 'Stop'
$targets = @($Files -split ',' | Where-Object { $_ })
if ($targets.Count -eq 0) { throw 'No files given (-Files a.exe,b.exe)' }

$objdump = (Get-Command llvm-objdump.exe -ErrorAction SilentlyContinue).Source
if (-not $objdump) { $objdump = (Get-Command objdump.exe -ErrorAction SilentlyContinue).Source }
if (-not $objdump) { throw 'llvm-objdump.exe not found; needed to inspect PE imports' }

$forbidden = @('libc++', 'libunwind', 'libgcc', 'libstdc++', 'libwinpthread', 'vcruntime', 'msvcp')
$bad = @()

foreach ($target in $targets) {
  if (-not (Test-Path $target)) { throw "Missing binary: $target" }
  $text = (& $objdump -p $target 2>&1 | Out-String)
  $matches = [regex]::Matches($text, 'DLL Name:\s*(\S+)')
  if ($matches.Count -eq 0) { throw "Could not parse imports from $target" }
  foreach ($match in $matches) {
    $name = $match.Groups[1].Value.ToLowerInvariant()
    foreach ($prefix in $forbidden) {
      if ($name.StartsWith($prefix)) { $bad += "$target -> $name" }
    }
  }
}

if ($bad.Count -gt 0) {
  Write-Host 'Forbidden runtime DLL imports:'
  $bad | Sort-Object -Unique | ForEach-Object { Write-Host "  $_" }
  throw 'Binaries would fail on a machine without the MinGW toolchain installed'
}
Write-Host "imports ok ($($targets.Count) binaries, only system DLLs)"
