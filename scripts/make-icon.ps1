# Generates assets/for4er.ico (multi-size) and assets/for4er.png from vector geometry.
# Flat charcoal tile, single violet "4". No gradients or animation, per the product rules.
Add-Type -AssemblyName System.Drawing
$ErrorActionPreference = 'Stop'

$root = Split-Path -Parent $PSScriptRoot
$assets = Join-Path $root 'assets'
New-Item -ItemType Directory -Force -Path $assets | Out-Null

$bg = [System.Drawing.Color]::FromArgb(255, 20, 23, 29)
$border = [System.Drawing.Color]::FromArgb(255, 46, 52, 68)
$glyph = [System.Drawing.Color]::FromArgb(255, 124, 92, 255)

function New-RoundedPath([float]$x, [float]$y, [float]$w, [float]$h, [float]$r) {
  $p = New-Object System.Drawing.Drawing2D.GraphicsPath
  $d = $r * 2
  $p.AddArc($x, $y, $d, $d, 180, 90)
  $p.AddArc($x + $w - $d, $y, $d, $d, 270, 90)
  $p.AddArc($x + $w - $d, $y + $h - $d, $d, $d, 0, 90)
  $p.AddArc($x, $y + $h - $d, $d, $d, 90, 90)
  $p.CloseFigure()
  return $p
}

function New-MasterBitmap {
  $bmp = New-Object System.Drawing.Bitmap(256, 256, [System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
  $g = [System.Drawing.Graphics]::FromImage($bmp)
  $g.SmoothingMode = [System.Drawing.Drawing2D.SmoothingMode]::AntiAlias
  $g.PixelOffsetMode = [System.Drawing.Drawing2D.PixelOffsetMode]::HighQuality
  $g.Clear([System.Drawing.Color]::Transparent)

  $tile = New-RoundedPath 8 8 240 240 54
  $bgBrush = New-Object System.Drawing.SolidBrush($bg)
  $g.FillPath($bgBrush, $tile)
  $borderPen = New-Object System.Drawing.Pen($border, 3)
  $g.DrawPath($borderPen, $tile)

  $glyphBrush = New-Object System.Drawing.SolidBrush($glyph)

  # Vertical stem of the "4".
  $g.FillRectangle($glyphBrush, 140, 54, 34, 152)
  # Diagonal stroke, merged with the stem at the top and the bar at the bottom.
  $diag = @(
    (New-Object System.Drawing.PointF(140, 54)),
    (New-Object System.Drawing.PointF(174, 54)),
    (New-Object System.Drawing.PointF(110, 170)),
    (New-Object System.Drawing.PointF(76, 170))
  )
  $g.FillPolygon($glyphBrush, $diag)
  # Crossbar.
  $g.FillRectangle($glyphBrush, 50, 142, 156, 34)

  $g.Dispose()
  $bgBrush.Dispose()
  $borderPen.Dispose()
  $glyphBrush.Dispose()
  $tile.Dispose()
  return $bmp
}

$master = New-MasterBitmap
$master.Save((Join-Path $assets 'for4er.png'), [System.Drawing.Imaging.ImageFormat]::Png)

$sizes = 16, 24, 32, 48, 64, 128, 256
$pngData = @{}
foreach ($size in $sizes) {
  $scaled = New-Object System.Drawing.Bitmap($size, $size, [System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
  $g = [System.Drawing.Graphics]::FromImage($scaled)
  $g.InterpolationMode = [System.Drawing.Drawing2D.InterpolationMode]::HighQualityBicubic
  $g.PixelOffsetMode = [System.Drawing.Drawing2D.PixelOffsetMode]::HighQuality
  $g.Clear([System.Drawing.Color]::Transparent)
  $g.DrawImage($master, (New-Object System.Drawing.Rectangle(0, 0, $size, $size)))
  $g.Dispose()

  $ms = New-Object System.IO.MemoryStream
  $scaled.Save($ms, [System.Drawing.Imaging.ImageFormat]::Png)
  $pngData[$size] = $ms.ToArray()
  $ms.Dispose()
  $scaled.Dispose()
}

$icoPath = Join-Path $assets 'for4er.ico'
$fs = [System.IO.File]::Create($icoPath)
$bw = New-Object System.IO.BinaryWriter($fs)
$bw.Write([UInt16]0)
$bw.Write([UInt16]1)
$bw.Write([UInt16]$sizes.Count)

$offset = 6 + 16 * $sizes.Count
foreach ($size in $sizes) {
  $dim = if ($size -eq 256) { 0 } else { $size }
  $bw.Write([byte]$dim)
  $bw.Write([byte]$dim)
  $bw.Write([byte]0)
  $bw.Write([byte]0)
  $bw.Write([UInt16]1)
  $bw.Write([UInt16]32)
  $bw.Write([UInt32]$pngData[$size].Length)
  $bw.Write([UInt32]$offset)
  $offset += $pngData[$size].Length
}
foreach ($size in $sizes) { $bw.Write($pngData[$size]) }
$bw.Flush()
$bw.Dispose()
$fs.Dispose()

# Sanity checks: corners transparent, glyph colour present, tile dark.
$check = New-Object System.Drawing.Bitmap(256, 256)
$cg = [System.Drawing.Graphics]::FromImage($check)
$cg.DrawImage($master, 0, 0)
$corner = $check.GetPixel(0, 0)
$center = $check.GetPixel(157, 100)
if ($corner.A -ne 0) { throw "icon corner is not transparent" }
if ($center.R -lt 100 -or $center.B -lt 200) { throw "icon glyph colour missing at expected point" }
$cg.Dispose()
$check.Dispose()
$master.Dispose()

Write-Host ("Wrote {0} ({1} bytes) and for4er.png" -f $icoPath, (Get-Item $icoPath).Length)
