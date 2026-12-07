# Builds Assets\app.ico and Assets\emblem48.png from the official Stars Deluxe icon art
# (Assets\icon.png: the same picture as the Android app icon). 256 and 48 px show the whole
# picture; 32 and 16 px show only the star emblem, which is all that reads at that size.
# Run from the launcher folder: powershell -File make-icon.ps1
param($art = "Assets\icon.png", $out = "Assets")
Add-Type -AssemblyName System.Drawing
$src = [System.Drawing.Image]::FromFile((Resolve-Path $art))
$s = $src.Width / 432.0
$whole = New-Object System.Drawing.RectangleF 0, 0, $src.Width, $src.Height
$emblem = New-Object System.Drawing.RectangleF (118 * $s), (52 * $s), (224 * $s), (224 * $s)

function Render($n, $rect) {
  $b = New-Object System.Drawing.Bitmap $n, $n
  $g = [System.Drawing.Graphics]::FromImage($b)
  $g.InterpolationMode = 'HighQualityBicubic'; $g.PixelOffsetMode = 'HighQuality'; $g.SmoothingMode = 'AntiAlias'
  $g.DrawImage($src, (New-Object System.Drawing.RectangleF 0, 0, $n, $n), $rect, 'Pixel')
  $g.Dispose()
  $ms = New-Object IO.MemoryStream; $b.Save($ms, [System.Drawing.Imaging.ImageFormat]::Png); $b.Dispose()
  , $ms.ToArray()
}

$sizes = 256, 48, 32, 16
$images = @{ 256 = (Render 256 $whole); 48 = (Render 48 $whole); 32 = (Render 32 $emblem); 16 = (Render 16 $emblem) }
[IO.File]::WriteAllBytes("$out\emblem48.png", (Render 96 $emblem))

# ICO with PNG entries
$ico = New-Object IO.MemoryStream; $w = New-Object IO.BinaryWriter $ico
$w.Write([uint16]0); $w.Write([uint16]1); $w.Write([uint16]$sizes.Count)
$offset = 6 + 16 * $sizes.Count
foreach ($n in $sizes) {
  [byte[]]$data = $images[$n]; $d = if ($n -ge 256) { 0 } else { $n }
  $w.Write([byte]$d); $w.Write([byte]$d); $w.Write([byte]0); $w.Write([byte]0)
  $w.Write([uint16]1); $w.Write([uint16]32); $w.Write([uint32]$data.Length); $w.Write([uint32]$offset)
  $offset += $data.Length
}
foreach ($n in $sizes) { $w.Write([byte[]]$images[$n]) }
$w.Flush(); [IO.File]::WriteAllBytes("$out\app.ico", $ico.ToArray())
$src.Dispose()
"wrote $out\app.ico and $out\emblem48.png"
