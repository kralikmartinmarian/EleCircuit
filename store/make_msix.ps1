# EleCircuit - zostavi balik MSIX pre Microsoft Store: store\out\EleCircuit-<verzia>.msix
# Najprv spustite build.bat. Spustenie: powershell -ExecutionPolicy Bypass -File store\make_msix.ps1
# Balik sa nepodpisuje - podpise ho Microsoft pri zverejneni v Store.
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing
$root = Split-Path $PSScriptRoot -Parent
$exe = Join-Path $root 'build\EleCircuit.exe'
if (-not (Test-Path $exe)) { throw 'Chyba build\EleCircuit.exe - najprv spustite build.bat' }
$makeappx = Get-ChildItem "${env:ProgramFiles(x86)}\Windows Kits\10\bin" -Recurse -Filter makeappx.exe |
    Where-Object FullName -match '\\x64\\' | Sort-Object FullName -Descending | Select-Object -First 1 -ExpandProperty FullName
if (-not $makeappx) { throw 'Nenasiel sa makeappx.exe (Windows SDK)' }

$layout = Join-Path $PSScriptRoot 'layout'
$out = Join-Path $PSScriptRoot 'out'
if (Test-Path $layout) { Remove-Item $layout -Recurse -Force }
New-Item -ItemType Directory -Force "$layout\Assets", $out | Out-Null
Copy-Item $exe "$layout\EleCircuit.exe"
Copy-Item (Join-Path $PSScriptRoot 'AppxManifest.xml') "$layout\AppxManifest.xml"

# obrazky dlazdic a ikon z loga webu (256x256)
$logo = [System.Drawing.Image]::FromFile((Join-Path $root 'web\img\logo.png'))
function Save-Png([int]$w, [int]$h, [int]$size, [string]$name) {
    $bmp = New-Object System.Drawing.Bitmap $w, $h, ([System.Drawing.Imaging.PixelFormat]::Format32bppArgb)
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    $g.InterpolationMode = 'HighQualityBicubic'; $g.SmoothingMode = 'AntiAlias'; $g.PixelOffsetMode = 'HighQuality'
    $g.Clear([System.Drawing.Color]::Transparent)
    $g.DrawImage($logo, [int](($w - $size) / 2), [int](($h - $size) / 2), $size, $size)
    $g.Dispose()
    $bmp.Save("$layout\Assets\$name", [System.Drawing.Imaging.ImageFormat]::Png)
    $bmp.Dispose()
}
Save-Png 44 44 44 'Square44x44Logo.png'
Save-Png 150 150 150 'Square150x150Logo.png'
Save-Png 310 150 120 'Wide310x150Logo.png'
Save-Png 50 50 50 'StoreLogo.png'
$logo.Dispose()

[xml]$m = Get-Content "$layout\AppxManifest.xml" -Encoding UTF8
$ver = $m.Package.Identity.Version
$msix = Join-Path $out "EleCircuit-$ver.msix"
if (Test-Path $msix) { Remove-Item $msix -Force }
& $makeappx pack /d $layout /p $msix /o | Out-Host
if ($LASTEXITCODE -ne 0) { throw "makeappx zlyhal ($LASTEXITCODE)" }
"Hotovo: $msix"
