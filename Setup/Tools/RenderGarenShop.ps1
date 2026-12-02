# Render the actual generated shop widget to a local layout preview without controlling the editor.
$ErrorActionPreference='Stop'
Add-Type -AssemblyName System.Drawing
$renderRepo=[IO.Path]::GetFullPath((Join-Path $PSScriptRoot '../..'))
$asset=Get-Content (Join-Path $renderRepo 'MyProject/Content/UI/GarenDemo/GarenDemoHUD.widget') -Raw | ConvertFrom-Json -AsHashtable
$shopNode=$asset.Root.Children | Where-Object {$_.Properties.WidgetName -eq 'ShopPanel'}
$bitmap=[Drawing.Bitmap]::new(1092,702)
$graphics=[Drawing.Graphics]::FromImage($bitmap)
$graphics.Clear([Drawing.Color]::FromArgb(4,12,17))
$graphics.SmoothingMode=[Drawing.Drawing2D.SmoothingMode]::AntiAlias
$graphics.TextRenderingHint=[Drawing.Text.TextRenderingHint]::AntiAliasGridFit
function DrawColor($value) {
    if(-not $value){ return [Drawing.Color]::White }
    return [Drawing.Color]::FromArgb([int]($value.A*255),[int]($value.R*255),[int]($value.G*255),[int]($value.B*255))
}
function DrawWidget($node,[single]$parentX,[single]$parentY) {
    $p=$node.Properties
    if($p.Visibility -eq 1 -or $p.Visibility -eq 2){return}
    $x=$parentX+$p.Offsets.X; $y=$parentY+$p.Offsets.Y; $w=$p.Offsets.Z; $h=$p.Offsets.W
    if($node.Class -eq 'UImage') {
        if($p.TexturePath) {
            $path=Join-Path $renderRepo ('MyProject/Content/'+$p.TexturePath)
            $img=[Drawing.Image]::FromFile($path)
            $graphics.DrawImage($img,[single]$x,[single]$y,[single]$w,[single]$h)
            $img.Dispose()
        } else {
            $brush=[Drawing.SolidBrush]::new((DrawColor $p.ColorAndOpacity))
            $graphics.FillRectangle($brush,[single]$x,[single]$y,[single]$w,[single]$h)
            $brush.Dispose()
        }
    } elseif($node.Class -eq 'UProgressBar') {
        $brush=[Drawing.SolidBrush]::new((DrawColor $p.BackgroundColor))
        $graphics.FillRectangle($brush,[single]$x,[single]$y,[single]$w,[single]$h); $brush.Dispose()
        $brush=[Drawing.SolidBrush]::new((DrawColor $p.FillColorAndOpacity))
        $graphics.FillRectangle($brush,[single]$x,[single]$y,[single]($w*$p.Percent),[single]$h); $brush.Dispose()
    } elseif($node.Class -eq 'UTextBlock' -and $p.Text) {
        $font=[Drawing.Font]::new('Malgun Gothic',[single]$p.FontSize,[Drawing.FontStyle]::Regular,[Drawing.GraphicsUnit]::Pixel)
        $brush=[Drawing.SolidBrush]::new((DrawColor $p.ColorAndOpacity))
        $format=[Drawing.StringFormat]::new()
        $format.Alignment=if($p.Justification -eq 1){[Drawing.StringAlignment]::Center}else{[Drawing.StringAlignment]::Near}
        $format.LineAlignment=[Drawing.StringAlignment]::Center
        $graphics.DrawString([string]$p.Text,$font,$brush,[Drawing.RectangleF]::new($x,$y,$w,$h),$format)
        $format.Dispose(); $brush.Dispose(); $font.Dispose()
    }
    foreach($child in $node.Children){DrawWidget $child $x $y}
}
$shopNode.Properties.Offsets.X=6; $shopNode.Properties.Offsets.Y=6
DrawWidget $shopNode 0 0
$previewDir=Join-Path $renderRepo 'out'
New-Item -ItemType Directory -Force -Path $previewDir | Out-Null
$previewPath=Join-Path $previewDir 'GarenShopPreview.png'
$bitmap.Save($previewPath,[Drawing.Imaging.ImageFormat]::Png)
$graphics.Dispose(); $bitmap.Dispose()
Write-Output $previewPath
