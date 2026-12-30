# Draws the Bajo Studio logo: a dark warm tile with four bass strings at an angle, a nut, two
# frets, an amber note and a teal "sounding" note. Writes assets\logo.png (512 px) and
# assets\bajo-studio.ico (16 to 256 px, PNG-compressed entries).
param([string]$Out = (Join-Path $PSScriptRoot '..\assets'))
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing
New-Item -ItemType Directory -Force $Out | Out-Null

function New-RoundRect([float]$x, [float]$y, [float]$w, [float]$h, [float]$r) {
    $p = New-Object System.Drawing.Drawing2D.GraphicsPath
    $d = $r * 2
    $p.AddArc($x, $y, $d, $d, 180, 90)
    $p.AddArc($x + $w - $d, $y, $d, $d, 270, 90)
    $p.AddArc($x + $w - $d, $y + $h - $d, $d, $d, 0, 90)
    $p.AddArc($x, $y + $h - $d, $d, $d, 90, 90)
    $p.CloseFigure()
    $p
}

function Get-Logo([int]$size) {
    $bmp = New-Object System.Drawing.Bitmap $size, $size, ([System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    $g.SmoothingMode = 'AntiAlias'
    $g.PixelOffsetMode = 'HighQuality'
    $g.Clear([System.Drawing.Color]::Transparent)
    $s = [float]$size
    $small = $size -le 24

    # Tile: warm diagonal gradient, thin amber rim.
    $m = $s * 0.03
    $tile = New-RoundRect $m $m ($s - 2 * $m) ($s - 2 * $m) ($s * 0.22)
    $bg = New-Object System.Drawing.Drawing2D.LinearGradientBrush (New-Object System.Drawing.PointF 0, 0), (New-Object System.Drawing.PointF $s, $s), ([System.Drawing.Color]::FromArgb(255, 70, 44, 28)), ([System.Drawing.Color]::FromArgb(255, 18, 14, 12))
    $g.FillPath($bg, $tile)
    $g.SetClip($tile)

    # The neck runs up and to the right at 24 degrees, around the centre.
    $g.TranslateTransform($s / 2, $s / 2)
    $g.RotateTransform(-24)
    $span = $s * 1.2
    $gap = $s * 0.15

    # Frets (behind the strings) and a cream nut at the left.
    $fret = New-Object System.Drawing.Pen ([System.Drawing.Color]::FromArgb(150, 214, 200, 170)), ([Math]::Max(1.0, $s * 0.018))
    foreach ($fx in @(-0.05, 0.22)) {
        $g.DrawLine($fret, $s * $fx, -$gap * 2.1, $s * $fx, $gap * 2.1)
    }
    $nut = New-Object System.Drawing.Pen ([System.Drawing.Color]::FromArgb(255, 244, 232, 206)), ([Math]::Max(1.5, $s * 0.05))
    $g.DrawLine($nut, -$s * 0.3, -$gap * 2.15, -$s * 0.3, $gap * 2.15)

    # Four strings, thicker toward the low string (bottom).
    for ($k = 0; $k -lt 4; $k++) {
        $y = ($k - 1.5) * $gap
        $w = [Math]::Max(1.0, $s * (0.016 + 0.009 * $k))
        if ($small) { $w = [Math]::Max(1.2, $w) }
        $shadow = New-Object System.Drawing.Pen ([System.Drawing.Color]::FromArgb(110, 0, 0, 0)), $w
        $g.DrawLine($shadow, -$s * 0.3, $y + $s * 0.012, $span, $y + $s * 0.012)
        $pen = New-Object System.Drawing.Pen ([System.Drawing.Color]::FromArgb(240, 236, 220, 186)), $w
        $g.DrawLine($pen, -$s * 0.3, $y, $span, $y)
    }

    # The amber note on the second string, with a soft glow.
    $nx = $s * 0.085; $ny = -0.5 * $gap; $nr = $s * 0.115
    if (-not $small) {
        for ($i = 4; $i -ge 1; $i--) {
            $gr = $nr * (1 + $i * 0.18)
            $glow = New-Object System.Drawing.SolidBrush ([System.Drawing.Color]::FromArgb(22, 240, 164, 48))
            $g.FillEllipse($glow, $nx - $gr, $ny - $gr, 2 * $gr, 2 * $gr)
        }
    }
    $amber = New-Object System.Drawing.SolidBrush ([System.Drawing.Color]::FromArgb(255, 240, 164, 48))
    $g.FillEllipse($amber, $nx - $nr, $ny - $nr, 2 * $nr, 2 * $nr)
    $hi = New-Object System.Drawing.SolidBrush ([System.Drawing.Color]::FromArgb(90, 255, 236, 190))
    $g.FillEllipse($hi, $nx - $nr * 0.55, $ny - $nr * 0.75, $nr * 0.8, $nr * 0.55)

    # A smaller teal note further up the neck, on the low string.
    $tx = $s * 0.2; $ty = 1.5 * $gap; $tr = $s * 0.075
    $teal = New-Object System.Drawing.SolidBrush ([System.Drawing.Color]::FromArgb(255, 64, 208, 196))
    $g.FillEllipse($teal, $tx - $tr, $ty - $tr, 2 * $tr, 2 * $tr)

    $g.ResetTransform()
    $g.ResetClip()
    $rim = New-Object System.Drawing.Pen ([System.Drawing.Color]::FromArgb(70, 240, 164, 48)), ([Math]::Max(1.0, $s * 0.01))
    $g.DrawPath($rim, $tile)
    $g.Dispose()
    $bmp
}

$logo = Get-Logo 512
$logo.Save((Join-Path $Out 'logo.png'), [System.Drawing.Imaging.ImageFormat]::Png)
$logo.Dispose()

# ICO: header, one directory entry per size, then each image: 32-bit DIB below 256 px (what
# every Windows component reads), PNG at 256 px.
function Get-Dib([System.Drawing.Bitmap]$b) {
    $z = $b.Width
    $ms = New-Object System.IO.MemoryStream
    $w = New-Object System.IO.BinaryWriter $ms
    $w.Write([uint32]40); $w.Write([int32]$z); $w.Write([int32]($z * 2)); $w.Write([uint16]1); $w.Write([uint16]32)
    $w.Write([uint32]0); $w.Write([uint32]0); $w.Write([int32]0); $w.Write([int32]0); $w.Write([uint32]0); $w.Write([uint32]0)
    for ($y = $z - 1; $y -ge 0; $y--) {
        for ($x = 0; $x -lt $z; $x++) {
            $c = $b.GetPixel($x, $y)
            $w.Write([byte]$c.B); $w.Write([byte]$c.G); $w.Write([byte]$c.R); $w.Write([byte]$c.A)
        }
    }
    $maskRow = [int]([Math]::Ceiling($z / 32.0) * 4)
    $w.Write((New-Object byte[] ($maskRow * $z)))
    $w.Flush()
    , $ms.ToArray()
}
$sizes = @(16, 20, 24, 32, 40, 48, 64, 128, 256)
$images = foreach ($z in $sizes) {
    $b = Get-Logo $z
    if ($z -ge 256) {
        $ms = New-Object System.IO.MemoryStream
        $b.Save($ms, [System.Drawing.Imaging.ImageFormat]::Png)
        $bytes = $ms.ToArray()
    } else {
        $bytes = Get-Dib $b
    }
    $b.Dispose()
    , $bytes
}
$fs = [System.IO.File]::Create((Join-Path $Out 'bajo-studio.ico'))
$w = New-Object System.IO.BinaryWriter $fs
$w.Write([uint16]0); $w.Write([uint16]1); $w.Write([uint16]$sizes.Count)
$offset = 6 + 16 * $sizes.Count
for ($i = 0; $i -lt $sizes.Count; $i++) {
    $z = $sizes[$i]
    $dim = if ($z -ge 256) { 0 } else { $z }
    $w.Write([byte]$dim); $w.Write([byte]$dim); $w.Write([byte]0); $w.Write([byte]0)
    $w.Write([uint16]1); $w.Write([uint16]32)
    $w.Write([uint32]$images[$i].Length); $w.Write([uint32]$offset)
    $offset += $images[$i].Length
}
foreach ($img in $images) { $w.Write($img) }
$w.Close()
"logo.png and bajo-studio.ico written to $Out"