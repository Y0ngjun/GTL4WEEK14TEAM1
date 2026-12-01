#Requires -Version 7.0
# Regenerates the native HUD asset and its geometric spell icons. No downloaded art.
$ErrorActionPreference = 'Stop'
$repo = [IO.Path]::GetFullPath((Join-Path $PSScriptRoot '../..'))
$output = Join-Path $repo 'MyProject/Content/UI/GarenDemo'
New-Item -ItemType Directory -Force $output | Out-Null
Add-Type -AssemblyName System.Drawing

function Color($hex, $alpha = 1.0) {
    $c = [Drawing.ColorTranslator]::FromHtml($hex)
    return @{ R = $c.R / 255.0; G = $c.G / 255.0; B = $c.B / 255.0; A = $alpha }
}
function Vec4([double]$x, [double]$y, [double]$z, [double]$w) { return @{ X=$x; Y=$y; Z=$z; W=$w } }
function Widget($type, $name, $x, $y, $w, $h, $extra = @{}) {
    $p = @{ WidgetName=$name; Anchors=(Vec4 0 0 0 0); Offsets=(Vec4 $x $y $w $h)
        bAutoSize=$false; Visibility=3 }
    foreach ($k in $extra.Keys) { $p[$k] = $extra[$k] }
    return @{ Class=$type; Properties=$p }
}
function Image($name,$x,$y,$w,$h,$hex,$alpha=1.0) {
    return (Widget 'UImage' $name $x $y $w $h @{ColorAndOpacity=(Color $hex $alpha)})
}
function Text($name,$value,$x,$y,$w,$h,$size=16,$hex='#d9d4c4',$align=0) {
    return (Widget 'UTextBlock' $name $x $y $w $h @{Text=$value;FontSize=$size
        ColorAndOpacity=(Color $hex); Justification=$align;FontPath='Engine/Fonts/Pretendard.json'})
}
function Bar($name,$x,$y,$w,$h,$fill,$back='#080f14',$percent=1) {
    return (Widget 'UProgressBar' $name $x $y $w $h @{Percent=$percent
        FillColorAndOpacity=(Color $fill); BackgroundColor=(Color $back)
        BarFillType='LeftToRight'; BorderPadding=@{X=1;Y=1;Z=0}})
}
function Panel($name,$x,$y,$w,$h,$ax,$ay) {
    $p = Widget 'UCanvasPanel' $name $x $y $w $h @{Anchors=(Vec4 $ax $ay $ax $ay)}
    $p.Children = [Collections.Generic.List[object]]::new()
    $p.Children.Add((Image ($name+'Shadow') -5 -5 ($w+10) ($h+10) '#000000' 0.4))
    $p.Children.Add((Image ($name+'Frame') 0 0 $w $h '#665333'))
    $p.Children.Add((Image ($name+'Body') 2 2 ($w-4) ($h-4) '#0b171e' 0.98))
    $p.Children.Add((Image ($name+'TopLine') 12 0 ($w-24) 2 '#bb9959'))
    return $p
}

# Small, readable silhouettes rendered at 2x for antialiasing.
foreach ($kind in @('Portrait','Q','W','E','R','D','F','B')) {
    $bmp = [Drawing.Bitmap]::new(256,256)
    $g = [Drawing.Graphics]::FromImage($bmp)
    $g.SmoothingMode = [Drawing.Drawing2D.SmoothingMode]::AntiAlias
    $g.ScaleTransform(2,2)
    $rect = [Drawing.Rectangle]::new(0,0,128,128)
    $bg = [Drawing.Drawing2D.LinearGradientBrush]::new($rect,
        [Drawing.ColorTranslator]::FromHtml('#244657'),[Drawing.ColorTranslator]::FromHtml('#081018'),45)
    $g.FillRectangle($bg,$rect)
    $gold = [Drawing.SolidBrush]::new([Drawing.ColorTranslator]::FromHtml('#ead294'))
    $white = [Drawing.SolidBrush]::new([Drawing.ColorTranslator]::FromHtml('#d9f1ef'))
    $blue = [Drawing.SolidBrush]::new([Drawing.ColorTranslator]::FromHtml('#4b849d'))
    $pen = [Drawing.Pen]::new([Drawing.ColorTranslator]::FromHtml('#d6b564'),4)
    function Poly($brush,$points) {
        $ps = [Drawing.PointF[]]@($points | ForEach-Object { [Drawing.PointF]::new($_[0],$_[1]) })
        $g.FillPolygon($brush,$ps)
    }
    switch ($kind) {
        'Portrait' {
            $g.FillEllipse($blue,18,10,92,92)
            Poly $gold @(@(12,119),@(24,84),@(48,74),@(80,74),@(104,84),@(116,119))
            Poly $blue @(@(34,119),@(43,82),@(64,100),@(85,82),@(94,119))
            Poly $gold @(@(39,31),@(64,17),@(89,31),@(91,61),@(79,82),@(64,94),@(49,82),@(37,61))
            Poly $white @(@(43,35),@(64,26),@(84,35),@(80,45),@(48,45))
            Poly $blue @(@(44,51),@(60,55),@(58,62),@(46,59))
            Poly $blue @(@(68,55),@(84,51),@(82,59),@(70,62))
            $g.DrawLine($pen,64,50,64,81)
        }
        {$_ -in 'Q','R'} {
            if ($kind -eq 'R') {
                $g.TranslateTransform(128,128); $g.RotateTransform(180)
                $g.DrawLine($pen,23,25,14,47); $g.DrawLine($pen,105,25,114,47)
            } else {
                $g.DrawArc($pen,14,12,100,100,190,100)
            }
            Poly $gold @(@(64,9),@(76,34),@(71,83),@(57,83),@(52,34))
            Poly $white @(@(64,16),@(64,81),@(58,80),@(57,35))
            $g.FillRectangle($gold,37,81,54,8)
            $g.FillRectangle($blue,59,89,10,24)
            $g.FillEllipse($gold,56,108,16,13)
        }
        'W' {
            Poly $gold @(@(21,23),@(64,12),@(107,23),@(102,75),@(85,100),@(64,118),@(43,100),@(26,75))
            Poly $blue @(@(31,31),@(64,22),@(97,31),@(92,71),@(79,93),@(64,106),@(49,93),@(36,71))
            $g.DrawLine($pen,64,33,64,88); $g.DrawLine($pen,44,58,84,58)
        }
        'E' {
            $g.DrawArc($pen,14,14,100,100,10,290)
            $g.DrawArc($pen,32,32,64,64,180,290)
            Poly $white @(@(109,29),@(119,63),@(91,48))
            Poly $gold @(@(15,101),@(8,69),@(35,84))
            $g.FillEllipse($white,54,54,20,20)
        }
        'D' {
            # 점화: 겹친 불꽃
            $fire = [Drawing.SolidBrush]::new([Drawing.ColorTranslator]::FromHtml('#e8632a'))
            Poly $fire @(@(64,8),@(88,44),@(100,78),@(90,108),@(64,121),@(38,108),@(28,78),@(40,44))
            Poly $gold @(@(64,40),@(80,66),@(84,90),@(64,110),@(44,90),@(48,66))
            Poly $white @(@(64,66),@(72,82),@(70,98),@(64,104),@(58,98),@(56,82))
            $fire.Dispose()
        }
        'F' {
            $g.DrawLine($pen,18,101,44,75); $g.DrawLine($pen,13,83,35,61)
            Poly $gold @(@(73,6),@(38,68),@(62,68),@(49,122),@(102,49),@(75,49),@(94,6))
            Poly $white @(@(73,18),@(48,61),@(70,61),@(61,93),@(89,55),@(68,55))
        }
        'B' {
            # 귀환: 파란 빛 기둥과 발밑 고리
            $glow = [Drawing.SolidBrush]::new([Drawing.ColorTranslator]::FromHtml('#5aa9e6'))
            $g.FillEllipse($blue,22,84,84,30)
            $g.DrawEllipse($pen,22,84,84,30)
            Poly $glow @(@(46,100),@(52,14),@(76,14),@(82,100))
            Poly $white @(@(58,98),@(61,22),@(67,22),@(70,98))
            $g.FillEllipse($white,56,6,16,16)
            $glow.Dispose()
        }
    }
    $bmp.Save((Join-Path $output ($kind+'.png')),[Drawing.Imaging.ImageFormat]::Png)
    $pen.Dispose(); $gold.Dispose(); $white.Dispose(); $blue.Dispose(); $bg.Dispose(); $g.Dispose(); $bmp.Dispose()
}

$root = Widget 'UCanvasPanel' 'GarenHUDRoot' 0 0 0 0 @{Anchors=(Vec4 0 0 1 1)}
$root.Children = [Collections.Generic.List[object]]::new()
$hud = Panel 'ChampionHUD' -480 -188 960 174 0.5 1
$c = $hud.Children
$c.Add((Image 'PortraitFrame' 18 36 100 100 '#b29359'))
$c.Add((Widget 'UImage' 'Portrait' 21 39 94 94 @{TexturePath='UI/GarenDemo/Portrait.png'}))
$c.Add((Text 'AttackStat' '공격력    66' 136 31 105 24 15))
$c.Add((Text 'KDAStat' '처치 0 / 사망 0' 136 60 110 24 15))
$c.Add((Text 'MoveStat' '이동 속도  340' 136 89 110 24 15))
$c.Add((Image 'StatsDivider' 250 24 1 126 '#3c433d'))

function Skill($key,$title,$x,$size,$enabled=$true,$y=21) {
    $c.Add((Image ($key+'Frame') $x $y ($size+4) ($size+4) '#8b744b'))
    $c.Add((Widget 'UImage' ($key+'Icon') ($x+2) ($y+2) $size $size @{TexturePath=('UI/GarenDemo/'+$key+'.png')}))
    $cover = Bar ($key+'Cooldown') ($x+2) ($y+2) $size $size '#050a10' '#000000' 0
    $cover.Properties.FillColorAndOpacity = Color '#030810' 0.82
    $cover.Properties.BackgroundColor = Color '#000000' 0
    $cover.Properties.BorderPadding = @{X=0;Y=0;Z=0}
    $cover.Properties.BarFillType = 'TopToBottom'
    $c.Add($cover)
    $c.Add((Text ($key+'Timer') '' ($x+2) ($y+7) $size ($size-12) 27 '#f4eee0' 1))
    $c.Add((Image ($key+'KeyPlate') ($x+$size-18) ($y+$size-16) 22 22 '#071016'))
    $c.Add((Text ($key+'Key') $key ($x+$size-18) ($y+$size-17) 22 22 15 '#ead7ac' 1))
    $c.Add((Text ($key+'Name') $title ($x-5) ($y+$size+8) ($size+14) 21 13 '#b4bbb6' 1))
    $active = Bar ($key+'Active') ($x+2) ($y+2) $size 3 '#f5cc71' '#000000' 0
    $active.Properties.BackgroundColor = Color '#000000' 0
    $active.Properties.BorderPadding = @{X=0;Y=0;Z=0}
    $c.Add($active)
    if (-not $enabled) {
        $cover.Properties.Percent = 1
        $cover.Properties.FillColorAndOpacity = Color '#081019' 0.8
        $c.Add((Text ($key+'Unavailable') '-' ($x+2) ($y+4) $size ($size-10) 26 '#69716f' 1))
    }
}
Skill 'Q' '결정타' 270 60
Skill 'W' '용기' 344 60
Skill 'E' '심판' 418 60
Skill 'R' '정의' 492 60
Skill 'D' '점화' 578 48
Skill 'F' '점멸' 640 48
$c.Add((Bar 'PlayerHealth' 270 119 422 22 '#329a68'))
$c.Add((Text 'PlayerHealthText' '1000 / 1000' 270 119 422 22 14 '#f1f6eb' 1))
$c.Add((Image 'ResourceBackground' 270 145 422 11 '#132c3c'))
$c.Add((Image 'InventoryDivider' 711 24 1 126 '#3c433d'))
# 아이템 칸 5개 + 마지막 칸은 귀환(B)
for ($i=0; $i -lt 5; $i++) {
    $x=730+($i%3)*65; $y=23+[math]::Floor($i/3)*55
    $c.Add((Image ('ItemFrame'+$i) $x $y 47 47 '#455044'))
    $c.Add((Image ('ItemEmpty'+$i) ($x+1) ($y+1) 45 45 '#101f26'))
    $c.Add((Text ('ItemDash'+$i) '-' $x $y 47 47 18 '#374c53' 1))
}
Skill 'B' '귀환' 860 43 $true 78
$root.Children.Add($hud)

$target = Panel 'TargetHUD' 24 24 310 100 0 0
$target.Children.Add((Text 'TargetName' '적 가렌 (봇)' 16 9 270 23 17 '#d6b879'))
$target.Children.Add((Bar 'TargetHealth' 16 40 278 17 '#ba514c'))
$target.Children.Add((Text 'TargetHealthText' '1000 / 1000' 16 38 278 21 12 '#ffffff' 1))
$target.Children.Add((Text 'TargetDamage' '처치 0 / 사망 0' 16 64 278 23 14 '#a8b7b4'))
$root.Children.Add($target)
$clock = Panel 'ClockPanel' -210 24 186 54 1 0
$clock.Children.Add((Text 'GameClock' '대결  00:00' 10 8 166 36 19 '#d8cda9' 1))
$root.Children.Add($clock)
# 사망 시 화면 가운데에 부활까지 남은 시간
$respawn = Text 'RespawnText' '' -300 -40 600 60 40 '#e8d6a8' 1
$respawn.Properties.Anchors = Vec4 0.5 0.5 0.5 0.5
$root.Children.Add($respawn)
# 귀환 중: HUD 바로 위에 작은 글씨와 진행 막대
$recallText = Text 'RecallText' '' -150 -238 300 24 16 '#bfe0ff' 1
$recallText.Properties.Anchors = Vec4 0.5 1 0.5 1
$root.Children.Add($recallText)
$recallBar = Bar 'RecallBar' -120 -212 240 7 '#5aa9e6' '#0b1a24' 0
$recallBar.Properties.Anchors = Vec4 0.5 1 0.5 1
# 바탕은 투명: 귀환 중이 아니면(0%) 아무것도 안 보인다
$recallBar.Properties.BackgroundColor = Color '#0b1a24' 0
$recallBar.Properties.BorderPadding = @{X=0;Y=0;Z=0}
$root.Children.Add($recallBar)
# 롤 체력바(머리 위): 화면 밖(-1000)에 두고 Lua(GarenDemoHUD.lua)가 매 프레임 캐릭터 위로 옮긴다
function PlainPanel($name,$x,$y,$w,$h,$ax=0,$ay=0) {
    $p = Widget 'UCanvasPanel' $name $x $y $w $h @{Anchors=(Vec4 $ax $ay $ax $ay)}
    $p.Children = [Collections.Generic.List[object]]::new()
    return $p
}
function ThinBar($name,$x,$y,$w,$h,$fill) {
    $b = Bar $name $x $y $w $h $fill '#000000' 1
    $b.Properties.BackgroundColor = Color '#000000' 0
    $b.Properties.BorderPadding = @{X=0;Y=0;Z=0}
    return $b
}
function ChampionBar($prefix,$fill) {
    $p = PlainPanel $prefix -1000 -1000 134 36
    $p.Children.Add((Text ($prefix+'Name') '가렌' 0 0 134 15 13 '#ffffff' 1))
    $p.Children.Add((Image ($prefix+'Frame') 0 16 134 18 '#050505' 0.92))
    $p.Children.Add((Image ($prefix+'LevelFrame') 0 16 18 18 '#8b744b'))
    $p.Children.Add((Image ($prefix+'LevelBox') 1 17 16 16 '#141b1f'))
    $p.Children.Add((Text ($prefix+'Level') '1' 0 16 18 18 11 '#f0e6d2' 1))
    $p.Children.Add((Image ($prefix+'Back') 20 18 112 14 '#151515'))
    $p.Children.Add((ThinBar ($prefix+'Trail') 20 18 112 14 '#d8c9a3'))
    $p.Children.Add((ThinBar ($prefix+'Fill') 20 18 112 14 $fill))
    $p.Children.Add((Image ($prefix+'Shine') 20 18 112 4 '#ffffff' 0.12))
    for ($i=1; $i -le 9; $i++) { $p.Children.Add((Image ($prefix+'Tick'+$i) (20+112*$i/10.0-0.5) 18 1 7 '#000000' 0.75)) }
    return $p
}
$overlays = [Collections.Generic.List[object]]::new()
$overlays.Add((ChampionBar 'PBar' '#47b52f'))
$overlays.Add((ChampionBar 'EBar' '#c8372d'))
for ($i=0; $i -lt 6; $i++) {
    $m = PlainPanel ('MBar'+$i) -1000 -1000 62 8
    $m.Children.Add((Image ('MBar'+$i+'Frame') 0 0 62 8 '#050505' 0.9))
    $m.Children.Add((ThinBar ('MBar'+$i+'Fill') 1 1 60 6 '#4a8ce0'))
    $overlays.Add($m)
}
# 체력바는 다른 HUD보다 아래에 그린다
$root.Children.InsertRange(0, $overlays)
# 미니맵 (오른쪽 아래). Minimap.png는 블렌더에서 맵 메시를 위에서 직교 렌더한 것 (위=+X, 오른쪽=+Y)
$map = PlainPanel 'Minimap' -296 -296 280 280 1 1
$map.Children.Add((Image 'MinimapShadow' -5 -5 290 290 '#000000' 0.4))
$map.Children.Add((Image 'MinimapFrame' 0 0 280 280 '#665333'))
$map.Children.Add((Widget 'UImage' 'MinimapImage' 4 4 272 272 @{TexturePath='UI/GarenDemo/Minimap.png'}))
for ($i=0; $i -lt 6; $i++) { $map.Children.Add((ThinBar ('MapMinion'+$i) -1000 -1000 6 6 '#4a8ce0')) }
$map.Children.Add((Image 'MapEnemyRing' -1000 -1000 20 20 '#c8372d'))
$map.Children.Add((Widget 'UImage' 'MapEnemy' -1000 -1000 16 16 @{TexturePath='UI/GarenDemo/Portrait.png'}))
$map.Children.Add((Image 'MapPlayerRing' -1000 -1000 20 20 '#47b5ff'))
$map.Children.Add((Widget 'UImage' 'MapPlayer' -1000 -1000 16 16 @{TexturePath='UI/GarenDemo/Portrait.png'}))
$root.Children.Add($map)
function Stable($value) {
    if ($value -is [Collections.IDictionary]) {
        $sorted = [ordered]@{}
        foreach ($key in @($value.Keys | Sort-Object)) { $sorted[$key] = Stable $value[$key] }
        return $sorted
    }
    if ($value -is [Collections.IEnumerable] -and $value -isnot [string]) {
        $items = @($value | ForEach-Object { Stable $_ })
        return ,$items
    }
    return $value
}
Stable @{Version=2;ParentClass='UUserWidget';DesignSize=@(1920,1080);Root=$root} |
    ConvertTo-Json -Depth 32 | Set-Content (Join-Path $output 'GarenDemoHUD.widget') -Encoding utf8
Write-Output 'Generated GarenDemoHUD.widget and 8 spell/portrait icons.'
