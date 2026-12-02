# Original geometric item icons matching the existing HUD's gold/dark palette.
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing
$itemOutput = Join-Path $PSScriptRoot '../../MyProject/Content/UI/GarenDemo'
foreach ($kind in @('Sword','Crystal','Boots','Shield','Potion')) {
    $bmp=[Drawing.Bitmap]::new(128,128)
    $g=[Drawing.Graphics]::FromImage($bmp)
    $g.SmoothingMode=[Drawing.Drawing2D.SmoothingMode]::AntiAlias
    $bg=[Drawing.Drawing2D.LinearGradientBrush]::new([Drawing.Rectangle]::new(0,0,128,128),[Drawing.Color]::FromArgb(30,58,66),[Drawing.Color]::FromArgb(5,14,23),45)
    $g.FillRectangle($bg,0,0,128,128)
    $gold=[Drawing.SolidBrush]::new([Drawing.ColorTranslator]::FromHtml('#d9b86c'))
    $metal=[Drawing.SolidBrush]::new([Drawing.ColorTranslator]::FromHtml('#dce9e6'))
    $dark=[Drawing.SolidBrush]::new([Drawing.ColorTranslator]::FromHtml('#284854'))
    $red=[Drawing.SolidBrush]::new([Drawing.ColorTranslator]::FromHtml('#cf3b4e'))
    $light=[Drawing.SolidBrush]::new([Drawing.ColorTranslator]::FromHtml('#ffb7a7'))
    $pen=[Drawing.Pen]::new([Drawing.ColorTranslator]::FromHtml('#ecd9a6'),3)
    function ItemPoly($brush,$points) {
        $p=[Drawing.PointF[]]@($points|ForEach-Object{[Drawing.PointF]::new($_[0],$_[1])})
        $g.FillPolygon($brush,$p)
    }
    switch ($kind) {
        'Sword' {
            ItemPoly $metal @(@(105,13),@(101,43),@(54,90),@(38,74),@(85,27))
            ItemPoly $dark @(@(105,13),@(54,90),@(46,82))
            ItemPoly $gold @(@(25,67),@(61,103),@(68,96),@(32,60))
            ItemPoly $gold @(@(23,107),@(42,88),@(33,79),@(14,98))
            $g.FillEllipse($gold,10,101,14,14)
        }
        'Shield' {
            ItemPoly $gold @(@(20,23),@(64,10),@(108,23),@(103,78),@(86,102),@(64,120),@(42,102),@(25,78))
            ItemPoly $dark @(@(28,30),@(64,20),@(100,30),@(95,74),@(80,95),@(64,109),@(48,95),@(33,74))
            ItemPoly $metal @(@(64,25),@(92,34),@(88,70),@(77,87),@(64,99))
            $g.FillRectangle($gold,59,34,10,55); $g.FillRectangle($gold,43,52,42,10)
        }
        'Potion' {
            $g.FillEllipse($dark,29,39,70,78)
            $g.FillEllipse($red,35,52,58,59)
            $g.FillRectangle($metal,49,24,30,27)
            $g.FillRectangle($gold,44,17,40,16)
            $g.FillRectangle($red,50,41,28,30)
            $g.FillEllipse($light,44,61,12,28)
            $g.DrawEllipse($pen,30,40,68,76)
            $g.DrawLine($pen,63,11,63,3); $g.DrawLine($pen,57,7,69,7)
        }
        'Crystal' {
            ItemPoly $red @(@(63,10),@(98,37),@(105,77),@(64,117),@(22,77),@(29,37))
            ItemPoly $light @(@(63,10),@(65,58),@(29,37))
            ItemPoly $gold @(@(29,37),@(65,58),@(22,77))
            ItemPoly $light @(@(65,58),@(105,77),@(64,117))
            $g.DrawLine($pen,98,37,65,58); $g.DrawLine($pen,65,58,64,117)
        }
        'Boots' {
            ItemPoly $gold @(@(33,17),@(81,17),@(78,65),@(110,86),@(113,106),@(24,106),@(24,77))
            ItemPoly $dark @(@(40,27),@(70,27),@(66,72),@(99,91),@(99,96),@(35,96),@(35,79))
            $g.DrawLine($pen,42,42,68,42); $g.DrawLine($pen,40,55,66,55); $g.DrawLine($pen,38,69,66,69)
        }
    }
    $g.DrawRectangle($pen,2,2,123,123)
    $bmp.Save((Join-Path $itemOutput ('Item'+$kind+'.png')),[Drawing.Imaging.ImageFormat]::Png)
    foreach($resource in @($pen,$bg,$gold,$metal,$dark,$red,$light,$g,$bmp)){$resource.Dispose()}
}
