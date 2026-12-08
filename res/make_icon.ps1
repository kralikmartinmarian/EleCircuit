# EleCircuit - vytvori ikonu res\app.ico (modry stvorec so znackou rezistora)
# Spustenie: powershell -ExecutionPolicy Bypass -File res\make_icon.ps1
Add-Type -AssemblyName System.Drawing
$out = Join-Path $PSScriptRoot 'app.ico'
$sizes = 256, 64, 48, 32, 24, 16
$pngs = @()
foreach ($n in $sizes) {
    $bmp = New-Object System.Drawing.Bitmap $n, $n, ([System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    $g.SmoothingMode = 'AntiAlias'
    $g.Clear([System.Drawing.Color]::Transparent)
    $k = $n / 256.0
    # zaobleny stvorec s prechodom
    $m = [Math]::Max(1, 8 * $k); $r = 56 * $k; $w = $n - 2 * $m
    $path = New-Object System.Drawing.Drawing2D.GraphicsPath
    $path.AddArc($m, $m, 2 * $r, 2 * $r, 180, 90)
    $path.AddArc($m + $w - 2 * $r, $m, 2 * $r, 2 * $r, 270, 90)
    $path.AddArc($m + $w - 2 * $r, $m + $w - 2 * $r, 2 * $r, 2 * $r, 0, 90)
    $path.AddArc($m, $m + $w - 2 * $r, 2 * $r, 2 * $r, 90, 90)
    $path.CloseFigure()
    $br = New-Object System.Drawing.Drawing2D.LinearGradientBrush (New-Object System.Drawing.PointF 0, 0), (New-Object System.Drawing.PointF $n, $n), ([System.Drawing.Color]::FromArgb(255, 64, 140, 255)), ([System.Drawing.Color]::FromArgb(255, 24, 72, 196))
    $g.FillPath($br, $path)
    # znacka rezistora (cik-cak) s vyvodmi
    $lw = [Math]::Max(1.6, 20 * $k)
    $pen = New-Object System.Drawing.Pen ([System.Drawing.Color]::White), $lw
    $pen.LineJoin = 'Round'; $pen.StartCap = 'Round'; $pen.EndCap = 'Round'
    $cy = 128; $a = 44
    # europska (IEC) znacka rezistora: obdlznik s vyvodmi
    $rl = 80; $rr = 176; $rh = 34
    $g.DrawLine($pen, [float](40 * $k), [float]($cy * $k), [float]($rl * $k), [float]($cy * $k))
    $g.DrawLine($pen, [float]($rr * $k), [float]($cy * $k), [float](216 * $k), [float]($cy * $k))
    $pen.StartCap = 'Flat'; $pen.EndCap = 'Flat'
    $g.DrawRectangle($pen, [float]($rl * $k), [float](($cy - $rh) * $k), [float](($rr - $rl) * $k), [float](2 * $rh * $k))
    # svorky
    $d = [Math]::Max(3, 30 * $k)
    $yel = New-Object System.Drawing.SolidBrush ([System.Drawing.Color]::FromArgb(255, 255, 210, 74))
    $g.FillEllipse($yel, 40 * $k - $d / 2, $cy * $k - $d / 2, $d, $d)
    $g.FillEllipse($yel, 216 * $k - $d / 2, $cy * $k - $d / 2, $d, $d)
    if ($n -eq 256 -or $n -eq 32 -or $n -eq 16) { $bmp.Save((Join-Path $env:TEMP "elecircuit_icon_$n.png"), [System.Drawing.Imaging.ImageFormat]::Png) }
    $g.Dispose()
    $ms = New-Object System.IO.MemoryStream
    $bmp.Save($ms, [System.Drawing.Imaging.ImageFormat]::Png)
    $pngs += , $ms.ToArray()
    $bmp.Dispose()
}
# zapis ICO (polozky vo formate PNG)
$fs = [System.IO.File]::Create($out)
$bw = New-Object System.IO.BinaryWriter $fs
$bw.Write([UInt16]0); $bw.Write([UInt16]1); $bw.Write([UInt16]$sizes.Count)
$off = 6 + 16 * $sizes.Count
for ($i = 0; $i -lt $sizes.Count; $i++) {
    $s = $sizes[$i]; $b = if ($s -ge 256) { 0 } else { $s }
    $bw.Write([byte]$b); $bw.Write([byte]$b); $bw.Write([byte]0); $bw.Write([byte]0)
    $bw.Write([UInt16]1); $bw.Write([UInt16]32)
    $bw.Write([UInt32]$pngs[$i].Length); $bw.Write([UInt32]$off)
    $off += $pngs[$i].Length
}
foreach ($p in $pngs) { $bw.Write($p) }
$bw.Close()
Write-Output "Ikona: $out"
