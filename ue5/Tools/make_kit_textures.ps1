# Draws the football-kit graphics used by M_KitOverlay and the jersey fabric (Windows, .NET System.Drawing).
# Usage: powershell -ExecutionPolicy Bypass -File make_kit_textures.ps1 <output folder>
# Then import the PNGs into /Game/Footie/Kits with Tools/import_kit_textures.py (sets compression and sRGB).
#   T_KitDigits.png   2048x256, 16 cells of 128x256: digits 0-9. R = fill, G = fill + outline.
#   T_KitNames.png    2048x2048, 2 x 32 cells of 1024x64: the surnames below, in FootieTeams.cpp order.
#   T_KitSponsors.png 1024x1024, 2 x 4 cells of 512x256: one invented shirt sponsor per club. R = print.
#   T_KitCrests.png   1024x512, 4 x 2 cells of 256x256: invented club crests in colour, alpha = shape.
#   T_JerseyMesh_N.png 256x256 tileable normal map: the pinhole mesh of a polyester match shirt.
param([string]$Out = ".")
$ErrorActionPreference = "Stop"
Add-Type -AssemblyName System.Drawing
New-Item -ItemType Directory -Force $Out | Out-Null

# Must match Last[] in Plugins/FootieGame/Source/FootieGame/Private/FootieTeams.cpp (index = atlas slot).
$Names = @("Almeida","Brandt","Castell","Duarte","Eriksen","Ferro","Galvan","Holm","Ibarra","Jansen",
  "Kovac","Lindqvist","Moreau","Novak","Okafor","Pires","Quinlan","Rocha","Silva","Toure","Ulrich",
  "Varga","Weber","Yildiz","Zeller","Abreu","Bakker","Colombo","Dekker","Esposito","Fontaine","Gruber",
  "Hartley","Ivanov","Jovic","Keane","Lemaire","Marin","Navarro","Oduya","Petrov","Romero","Sorensen",
  "Tanaka","Vidal","Wallace","Zubiri")
# Clubs in FootieTeams.cpp order: short name, shirt, alt, sponsor (invented brands, as on the pitch boards).
$Clubs = @(
  @("KAR", "c8102e", "f4f4f4", "ZEPHYRA AIR", "Segoe UI Black", 0),
  @("RIV", "6cabdd", "1c2c5b", "BRIGHTWELL BANK", "Franklin Gothic Heavy", 1),
  @("NPU", "f2b705", "111111", "KORVEX", "Impact", 2),
  @("GRA", "16803c", "ffffff", "GRITSTONE", "Arial Black", 3),
  @("HAR", "14285a", "e85d2a", "TIDEMARK RAIL", "Bahnschrift SemiBold Condensed", 0),
  @("ASH", "5b2a86", "d4af37", "HALVARD", "Rockwell Extra Bold", 2))

function New-Canvas($w, $h, $bg) {
  $b = New-Object System.Drawing.Bitmap $w, $h, ([System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
  $g = [System.Drawing.Graphics]::FromImage($b)
  $g.SmoothingMode = "AntiAlias"; $g.TextRenderingHint = "AntiAliasGridFit"; $g.InterpolationMode = "HighQualityBicubic"
  $g.Clear($bg); return @($b, $g)
}
function Hex($h) { return [System.Drawing.Color]::FromArgb(255, [Convert]::ToInt32($h.Substring(0,2),16), [Convert]::ToInt32($h.Substring(2,2),16), [Convert]::ToInt32($h.Substring(4,2),16)) }

# Text as a path fitted into a box: centred, scaled down (never up past the em size) to fit the width.
function Text-Path($text, $family, $style, $em, [System.Drawing.RectangleF]$box) {
  $p = New-Object System.Drawing.Drawing2D.GraphicsPath ([System.Drawing.Drawing2D.FillMode]::Winding)
  $fmt = [System.Drawing.StringFormat]::GenericTypographic
  $p.AddString($text, (New-Object System.Drawing.FontFamily $family), [int]$style, $em, (New-Object System.Drawing.PointF 0, 0), $fmt)
  $r = $p.GetBounds()
  $s = [Math]::Min(1.0, [Math]::Min($box.Width / $r.Width, $box.Height / $r.Height))
  $sx = $s; $sy = [Math]::Min($box.Height / $r.Height, $s * 1.0)
  $m = New-Object System.Drawing.Drawing2D.Matrix
  $m.Translate($box.X + ($box.Width - $r.Width * $sx) / 2, $box.Y + ($box.Height - $r.Height * $sy) / 2)
  $m.Scale($sx, $sy); $m.Translate(-$r.X, -$r.Y)
  $p.Transform($m); return $p
}
# Fill (R) plus fill-with-outline (G) of a path, drawn on a black canvas.
function Draw-Print($g, $path, $outline) {
  $pen = New-Object System.Drawing.Pen ([System.Drawing.Color]::FromArgb(255, 0, 255, 0)), $outline
  $pen.LineJoin = "Round"
  $g.DrawPath($pen, $path)
  $g.FillPath((New-Object System.Drawing.SolidBrush ([System.Drawing.Color]::FromArgb(255, 255, 255, 0))), $path)
}
$Num = "Bahnschrift SemiBold Condensed"

# Digits
$c = New-Canvas 2048 256 ([System.Drawing.Color]::Black); $b = $c[0]; $g = $c[1]
for ($d = 0; $d -lt 10; $d++) {
  $p = Text-Path "$d" $Num 1 400 (New-Object System.Drawing.RectangleF ($d * 128 + 14), 16, 100, 224)
  Draw-Print $g $p 12
}
$b.Save((Join-Path $Out "T_KitDigits.png")); $g.Dispose(); $b.Dispose()

# Surnames
$c = New-Canvas 2048 2048 ([System.Drawing.Color]::Black); $b = $c[0]; $g = $c[1]
for ($i = 0; $i -lt $Names.Count; $i++) {
  $x = ($i % 2) * 1024; $y = [Math]::Floor($i / 2) * 64
  $p = Text-Path $Names[$i].ToUpper() $Num 1 120 (New-Object System.Drawing.RectangleF ($x + 40), ($y + 8), 944, 48)
  Draw-Print $g $p 6
}
$b.Save((Join-Path $Out "T_KitNames.png")); $g.Dispose(); $b.Dispose()

# Sponsors: wordmark plus a small mark (wing, ring, bolt, peak)
$c = New-Canvas 1024 1024 ([System.Drawing.Color]::Black); $b = $c[0]; $g = $c[1]
$white = New-Object System.Drawing.SolidBrush ([System.Drawing.Color]::White)
for ($i = 0; $i -lt $Clubs.Count; $i++) {
  $x = ($i % 2) * 512; $y = [Math]::Floor($i / 2) * 256
  $style = if ($Clubs[$i][4] -like "Bahnschrift*") { 1 } else { 0 }
  $p = Text-Path $Clubs[$i][3] $Clubs[$i][4] $style 160 (New-Object System.Drawing.RectangleF ($x + 120), ($y + 70), 372, 116)
  $g.FillPath($white, $p)
  $cx = $x + 62; $cy = $y + 128
  switch ($Clubs[$i][5]) {
    0 { $w = New-Object System.Drawing.Drawing2D.GraphicsPath; $w.AddPolygon(@((New-Object System.Drawing.PointF ($cx-44), ($cy+30)), (New-Object System.Drawing.PointF ($cx+46), ($cy-40)), (New-Object System.Drawing.PointF ($cx+10), ($cy+34)))); $g.FillPath($white, $w) }
    1 { $pen = New-Object System.Drawing.Pen ([System.Drawing.Color]::White), 16; $g.DrawEllipse($pen, ($cx-38), ($cy-38), 76, 76) }
    2 { $w = New-Object System.Drawing.Drawing2D.GraphicsPath; $w.AddPolygon(@((New-Object System.Drawing.PointF ($cx+8), ($cy-48)), (New-Object System.Drawing.PointF ($cx-30), ($cy+6)), (New-Object System.Drawing.PointF ($cx-2), ($cy+6)), (New-Object System.Drawing.PointF ($cx-10), ($cy+48)), (New-Object System.Drawing.PointF ($cx+30), ($cy-8)), (New-Object System.Drawing.PointF ($cx+2), ($cy-8)))); $g.FillPath($white, $w) }
    3 { $w = New-Object System.Drawing.Drawing2D.GraphicsPath; $w.AddPolygon(@((New-Object System.Drawing.PointF ($cx-46), ($cy+36)), (New-Object System.Drawing.PointF ($cx-8), ($cy-40)), (New-Object System.Drawing.PointF ($cx+10), ($cy-4)), (New-Object System.Drawing.PointF ($cx+22), ($cy-22)), (New-Object System.Drawing.PointF ($cx+46), ($cy+36)))); $g.FillPath($white, $w) }
  }
}
$b.Save((Join-Path $Out "T_KitSponsors.png")); $g.Dispose(); $b.Dispose()

# Crests: a shield in the club colours with a band, a star and the initials
$c = New-Canvas 1024 512 ([System.Drawing.Color]::Transparent); $b = $c[0]; $g = $c[1]
for ($i = 0; $i -lt $Clubs.Count; $i++) {
  $x = ($i % 4) * 256; $y = [Math]::Floor($i / 4) * 256
  $main = Hex $Clubs[$i][1]; $alt = Hex $Clubs[$i][2]; $gold = Hex "d8b45a"
  $shield = New-Object System.Drawing.Drawing2D.GraphicsPath
  $shield.AddLine(($x+40), ($y+24), ($x+216), ($y+24)); $shield.AddLine(($x+216), ($y+24), ($x+216), ($y+120))
  $shield.AddBezier(($x+216), ($y+120), ($x+214), ($y+190), ($x+170), ($y+218), ($x+128), ($y+238))
  $shield.AddBezier(($x+128), ($y+238), ($x+86), ($y+218), ($x+42), ($y+190), ($x+40), ($y+120)); $shield.CloseFigure()
  $g.FillPath((New-Object System.Drawing.SolidBrush $gold), $shield)
  $inner = $shield.Clone(); $m = New-Object System.Drawing.Drawing2D.Matrix; $m.Translate(($x+128), ($y+128)); $m.Scale(0.86, 0.86); $m.Translate(-($x+128), -($y+128)); $inner.Transform($m)
  $g.FillPath((New-Object System.Drawing.SolidBrush $main), $inner)
  $g.SetClip($inner); $g.FillRectangle((New-Object System.Drawing.SolidBrush $alt), ($x+30), ($y+98), 196, 46); $g.ResetClip()
  $star = New-Object System.Drawing.Drawing2D.GraphicsPath; $pts = @()
  for ($k = 0; $k -lt 10; $k++) { $r = if ($k % 2) { 9 } else { 22 }; $a = [Math]::PI * (-0.5 + $k / 5.0); $pts += New-Object System.Drawing.PointF (($x+128) + $r * [Math]::Cos($a)), (($y+64) + $r * [Math]::Sin($a)) }
  $star.AddPolygon($pts); $g.FillPath((New-Object System.Drawing.SolidBrush $gold), $star)
  $t = Text-Path $Clubs[$i][0] $Num 1 120 (New-Object System.Drawing.RectangleF ($x+70), ($y+102), 116, 38)
  $g.FillPath((New-Object System.Drawing.SolidBrush $main), $t)
  $lum = 0.3 * $main.R + 0.59 * $main.G + 0.11 * $main.B
  $tc = if ($lum -gt 150) { Hex "1a1a1a" } else { [System.Drawing.Color]::White }
  $t2 = Text-Path "FC" $Num 1 120 (New-Object System.Drawing.RectangleF ($x+96), ($y+160), 64, 36)
  $g.FillPath((New-Object System.Drawing.SolidBrush $tc), $t2)
}
$b.Save((Join-Path $Out "T_KitCrests.png")); $g.Dispose(); $b.Dispose()

# Jersey mesh normal map: staggered rows of small round pinholes in a smooth knit
$N = 256; $cell = 16; $bmp = New-Object System.Drawing.Bitmap $N, $N
$h = New-Object 'double[,]' $N, $N
for ($y = 0; $y -lt $N; $y++) { for ($x = 0; $x -lt $N; $x++) {
  $row = [Math]::Floor($y / $cell); $ox = if ($row % 2) { $cell / 2 } else { 0 }
  $dx = (($x + $ox) % $cell) - $cell / 2 + 0.5; $dy = ($y % $cell) - $cell / 2 + 0.5
  $d = [Math]::Sqrt($dx * $dx + $dy * $dy) / ($cell * 0.30)
  $hole = if ($d -lt 1) { -[Math]::Pow(1 - $d * $d, 1.5) } else { 0 }
  $h[$x, $y] = $hole + 0.08 * [Math]::Sin(($x + $y) * [Math]::PI / 4)
} }
for ($y = 0; $y -lt $N; $y++) { for ($x = 0; $x -lt $N; $x++) {
  $gx = ($h[(($x + 1) % $N), $y] - $h[(($x + $N - 1) % $N), $y]) * 2.0
  $gy = ($h[$x, (($y + 1) % $N)] - $h[$x, (($y + $N - 1) % $N)]) * 2.0
  $l = [Math]::Sqrt($gx * $gx + $gy * $gy + 1)
  $bmp.SetPixel($x, $y, [System.Drawing.Color]::FromArgb(255, [int](255 * (-$gx / $l * 0.5 + 0.5)), [int](255 * (-$gy / $l * 0.5 + 0.5)), [int](255 * (1 / $l * 0.5 + 0.5))))
} }
$bmp.Save((Join-Path $Out "T_JerseyMesh_N.png")); $bmp.Dispose()
Write-Output "kit textures written to $Out"
