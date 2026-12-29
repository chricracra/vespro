# Scarica tutto quello che il gioco non crea da se': texture e cieli (Poly Haven), corpi, vestiti e
# capelli (MakeHuman) e i movimenti di camminata e corsa (motion capture della Carnegie Mellon).
# Ogni file viene verificato con la sua impronta; quelli gia' presenti e integri non si riscaricano.
#   -SoloPersonaggi    salta texture e cieli
#   -Pacchetto <zip>   usa un pacchetto MakeHuman gia' scaricato invece di riscaricare i suoi 268 MB
param([switch]$SoloPersonaggi, [string]$Pacchetto)
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'
$agent = 'asset-fetch/1.0'
$root = Join-Path (Split-Path $PSScriptRoot -Parent) 'assets'

# ---------------------------------------------------------------- texture e cieli (CC0)
# nome nel gioco = id dell'asset su polyhaven.com
$textures = [ordered]@{
    soil    = 'brown_mud_rocks_01'
    path    = 'stony_dirt_path'
    rock    = 'rock_face_03'
    ruin    = 'rustic_stone_wall'
    abbeyf  = 'pavement_01'
    abbeyw  = 'medieval_red_brick'
    courtf  = 'stone_floor'
    courtw  = 'castle_wall_slates'
    bark    = 'bark_brown_02'
    wood    = 'weathered_planks'
    metal   = 'metal_plate_02'
    cloth   = 'rough_linen'
    leather = 'brown_leather'
    carpet  = 'dirty_carpet'
    plaster = 'painted_plaster_wall'
    roof    = 'clay_roof_tiles_02'
    marble  = 'marble_01'
    street  = 'square_cobblestone'
    asphalt = 'asphalt_02'
}
$skies = [ordered]@{
    moor    = 'belfast_sunset_puresky'
    abbey   = 'qwantani_moonrise_puresky'
    citadel = 'qwantani_sunset_puresky'
    dawn    = 'qwantani_sunrise_puresky'
}

function Get-Verified($entry, $target) {
    if ((Test-Path $target) -and ((Get-FileHash $target -Algorithm MD5).Hash -eq $entry.md5)) { return }
    Invoke-WebRequest $entry.url -UserAgent $agent -OutFile $target -TimeoutSec 300 -UseBasicParsing
    $got = (Get-FileHash $target -Algorithm MD5).Hash
    if ($got -ne $entry.md5) { Remove-Item $target; throw "MD5 errato per $($entry.url)" }
    Write-Host ("  {0}  ({1:N1} MB)" -f (Split-Path $target -Leaf), ($entry.size / 1MB))
}

if (-not $SoloPersonaggi) {
    foreach ($name in $textures.Keys) {
        $id = $textures[$name]
        $files = Invoke-RestMethod "https://api.polyhaven.com/files/$id" -UserAgent $agent -TimeoutSec 60
        $dir = Join-Path $root "textures\$name"
        New-Item -ItemType Directory -Force $dir | Out-Null
        Write-Host "$name ($id)"
        Get-Verified $files.Diffuse.'2k'.jpg      (Join-Path $dir 'diff.jpg')
        Get-Verified $files.nor_dx.'2k'.jpg       (Join-Path $dir 'normal.jpg')
        Get-Verified $files.arm.'2k'.jpg          (Join-Path $dir 'arm.jpg')
        Get-Verified $files.Displacement.'2k'.jpg (Join-Path $dir 'height.jpg')
    }
    foreach ($name in $skies.Keys) {
        $id = $skies[$name]
        $files = Invoke-RestMethod "https://api.polyhaven.com/files/$id" -UserAgent $agent -TimeoutSec 60
        $dir = Join-Path $root 'sky'
        New-Item -ItemType Directory -Force $dir | Out-Null
        Write-Host "cielo $name ($id)"
        Get-Verified $files.hdri.'2k'.hdr (Join-Path $dir "$name.hdr")
    }
}

# ---------------------------------------------------------------- corpo base e forme (MakeHuman, CC0)
function Test-Sha($path, $sha) { (Test-Path $path) -and ((Get-FileHash $path -Algorithm SHA256).Hash -eq $sha) }

function Get-File($url, $target, $sha) {
    if (Test-Sha $target $sha) { return }
    New-Item -ItemType Directory -Force (Split-Path $target -Parent) | Out-Null
    $temp = "$target.parziale"
    if ($url.EndsWith('.gz')) {
        Invoke-WebRequest $url -UserAgent $agent -OutFile "$temp.gz" -TimeoutSec 300 -UseBasicParsing
        $in = [IO.File]::OpenRead("$temp.gz")
        $out = [IO.File]::Create($temp)
        $gz = New-Object IO.Compression.GZipStream($in, [IO.Compression.CompressionMode]::Decompress)
        try { $gz.CopyTo($out) } finally { $gz.Dispose(); $out.Dispose(); $in.Dispose() }
        Remove-Item "$temp.gz"
    } else {
        Invoke-WebRequest $url -UserAgent $agent -OutFile $temp -TimeoutSec 300 -UseBasicParsing
    }
    if (-not (Test-Sha $temp $sha)) { Remove-Item $temp; throw "SHA256 errato per $url (il file alla fonte e' cambiato?)" }
    Move-Item $temp $target -Force
    Write-Host "  $(Split-Path $target -Leaf)"
}

$chars = Join-Path $root 'chars'
$mpfb = 'https://raw.githubusercontent.com/makehumancommunity/mpfb2/master'
Write-Host 'corpo base MakeHuman'
Get-File "$mpfb/src/mpfb/data/3dobjs/base.obj" (Join-Path $chars 'base.obj') '8E761E6624B8F54536409135D1636DA63B32486A90D4897F84E121D144F6FB4C'
Get-File "$mpfb/src/mpfb/data/rigs/standard/weights.game_engine.json" (Join-Path $chars 'weights.game_engine.json') '9F4A773E74CE5BA08415B4F30070338E9F75BAE5971B5075B10CD6B9CAA58473'
Get-File "$mpfb/LICENSE.ASSETS.md" (Join-Path $chars 'LICENSE.ASSETS.md') 'F6089CBA01CB570A24712B41AB8A586CCD3CC5EF53DC266CA50B95C288956D2C'
$targets = [ordered]@{
    'caucasian-female-child'                            = '3E93DE1FBEA3D4F6854648A5C0078F0F966D73F9867D8B6A96473BF2CAC869FD'
    'caucasian-female-young'                            = 'EFDB17514632B2B3F549BF0095CB965A25023AC303D0D6A02A7F7E25DEE6C62E'
    'caucasian-male-old'                                = '88F79ED118401486C6CB718F87A4C6C19F602931C43E7EC81BA1F0BCE0A9637B'
    'caucasian-male-young'                              = '1992D3108F521EFD3F362BD2A84F1E3913893FFEE02E041AA560A44CDA8D724A'
    'universal-female-young-minmuscle-averageweight'    = '96FCDE2C069792DA5E6970E083CBAC2A6F0E72E41FD9553FC770A2A7AA5AB49C'
    'universal-male-young-maxmuscle-averageweight'      = '12DF392810D183B8CCF5D00D49E7295B6C3495CCA6C8A4786E3E47D9C76567E4'
    'universal-male-young-minmuscle-minweight'          = '6A56A6E44886B383D72B64AE505F9643AB9A741D0CAB4F4FCE65870D2EF38E78'
}
foreach ($name in $targets.Keys) {
    Get-File "$mpfb/src/mpfb/data/targets/macrodetails/$name.target.gz" (Join-Path $chars "$name.target") $targets[$name]
}

# ---------------------------------------------------------------- forme dei visi ed espressioni (MakeHuman, CC0)
$face = Join-Path $chars 'face'
Write-Host 'forme dei visi'
$shapes = [ordered]@{
    'head/head-oval' = '0A722D5C5FF16A7CE6D95F45E67F27AD28E76AD1D4296006434F301E2BE2D0AD'
    'head/head-round' = '515378F597462CF281E836A6122F12C8C401F5394FBA38A2E1A3F6C361361344'
    'head/head-square' = 'CBF0E86EE824758AC5FE996CC45A8CDFB0D95117B9F3A74F5BCA7B8B94570EEB'
    'head/head-rectangular' = '022201E8CB0AC605AF38D167BCDA41D0C0AB2D4F56ADBD9D0A2EB7FFB2089173'
    'head/head-diamond' = 'BD4EAE04FE81A5CBF9D4AC2B87321E7F037045955BF50744AD09CBD728D7C2E8'
    'head/head-invertedtriangular' = '326E6CA9F40BBB0A70312E4A67F51A16FF3B45A0FE0D7945C0014141CEC2A8D2'
    'head/head-triangular' = 'AA2832244FF1C310A7EA7A0D984E27E6C4C8ABD38304D51817624741DD2CAC83'
    'head/head-fat-incr' = 'C0BBDDA66B645913F9266C1DFD0E4C38F26C767AB020EE6E79D6C439DF15B929'
    'nose/nose-hump-incr' = '78FD8FB31D970A26002DD5EEF7F8388FB42EFD041763E748093C53A5761FDB51'
    'nose/nose-volume-incr' = '90BCE33E3E1E9EA59B343590D13DF48064488E667ABB9B176B0CC493DB8C9CC4'
    'nose/nose-scale-vert-incr' = '5355430B594D3FDDD5FF22A7925044E91579C873C83B1CE9817F7DE7862C7ABF'
    'nose/nose-scale-horiz-incr' = 'A2130755FB06B021AC4AB1269715835588F76276201BC15369FFA2F13889573B'
    'nose/nose-scale-horiz-decr' = '41480EDFEEC76D2595EDEC3E714FC077E93D265E12C7B5C94EB7AA42288F71DF'
    'nose/nose-point-width-decr' = 'CCCC241CA30D1EEE246B1308DF41066F60A70B2318714B9125BFD5CFF3762A02'
    'nose/nose-width2-incr' = 'DAD2E33042F9A5396D8122D13B71E412270A48B287CB78AA18DA9AB8116C07CE'
    'chin/chin-prominent-incr' = '1828D6A9DB3F0596A325E9CF91A2E9C679A2B8BE1ACA48A98546522B898582A3'
    'chin/chin-width-incr' = '39449581DB893FA4A2561B0D05FF11344DECCF5D0CB85411FDF702B4C4738DC8'
    'chin/chin-width-decr' = 'B99F878229B6CC8A52BCA1EC3B1D746FAECA9049ACD6AE59170AE2D0A776911C'
    'chin/chin-height-incr' = 'B0323A3C4AB3B128AC1870BBB441EFE8ED1A8F00549A716162933657E4B3BE5A'
    'chin/chin-bones-incr' = '4B1558340919C6A1241165129A318D838BF6EB1D39559E0CA0F0AA8B5BA6BA4E'
    'cheek/l-cheek-bones-incr' = '4BD984033BF66E8EB4F3CFD34C8B31CFD156AE71EAC7B7D820F70623B91571E7'
    'cheek/r-cheek-bones-incr' = '61F97ECEF141EE40C0143C326A11DEDC2E6852E8F05FD6AFE2139FB5BCFBE3DF'
    'cheek/l-cheek-volume-decr' = 'D88CEDB8D78E4AC0009D83E425245CB8F584C064B9C3BE3419D167D1C22B3539'
    'cheek/r-cheek-volume-decr' = 'CA0576CFB9A49216F6844A97D6347EAF662B56B1C165F5938661C91D1D04D617'
    'mouth/mouth-scale-horiz-incr' = '1561577F3F2B061FD42290AC3ADC469A2C796090CA9668A9E131E65ED047EC43'
    'mouth/mouth-upperlip-volume-incr' = 'B9EC5B0C063BF95E9180FBD6FE510F8B19B6CF8FE839C598C0C8672617AC55CA'
    'mouth/mouth-lowerlip-volume-incr' = 'C11A62CA31CDD297657A5EED748D53A8B0460A734336C7FF017E7A864F7DE976'
    'forehead/forehead-scale-vert-incr' = '18365598618D938CC7E62AB8487180D03BFCD1660DE9FECBA63C2E341E4F6B43'
}
foreach ($name in $shapes.Keys) {
    Get-File "$mpfb/src/mpfb/data/targets/$name.target.gz" (Join-Path $face "$(Split-Path $name -Leaf).target") $shapes[$name]
}
# Espressioni (unita' del volto ARKit) e forme della bocca: due pacchetti CC0 di Mika Suominen.
$packs = @(
    @{ zip = 'faceunits01'; sha = 'D113107BD7EB59F3AF4DF6FC0EC29BFCC593F496D0B336AEC14F086A80CE7146'
       names = 'eyeBlinkLeft eyeBlinkRight mouthSmileLeft mouthSmileRight cheekSquintLeft cheekSquintRight eyeSquintLeft eyeSquintRight browInnerUp mouthFrownLeft mouthFrownRight browDownLeft browDownRight noseSneerLeft noseSneerRight mouthPressLeft mouthPressRight browOuterUpLeft browOuterUpRight eyeWideLeft eyeWideRight jawOpen mouthStretchLeft mouthStretchRight' },
    @{ zip = 'visemes02'; sha = 'A69AB6FB95DDD5F56F70ACC7E859F5F9C6AE613C527D577EA1571EFF2183D29E'
       names = 'viseme_aa viseme_E viseme_O viseme_U viseme_PP viseme_FF' })
foreach ($pack in $packs) {
    $names = $pack.names -split ' '
    if (-not ($names | Where-Object { -not (Test-Path (Join-Path $face "$_.target")) })) { continue }
    $zip = Join-Path ([IO.Path]::GetTempPath()) "vespro-$($pack.zip).zip"
    Get-File "https://files.makehumancommunity.org/functional/$($pack.zip).zip" $zip $pack.sha
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    $archive = [IO.Compression.ZipFile]::OpenRead($zip)
    try {
        foreach ($entry in $archive.Entries) {   # solo i nomi attesi, in una cartella decisa qui
            $name = [IO.Path]::GetFileNameWithoutExtension($entry.Name)
            if ($entry.Name -ne "$name.target" -or $names -notcontains $name) { continue }
            [IO.Compression.ZipFileExtensions]::ExtractToFile($entry, (Join-Path $face $entry.Name), $true)
        }
    } finally { $archive.Dispose() }
}

# ---------------------------------------------------------------- vestiti, capelli, pelle (MakeHuman, CC0)
$parts = @(
    'clothes/female_elegantsuit01', 'clothes/male_casualsuit03', 'clothes/male_casualsuit05', 'clothes/male_elegantsuit01',
    'clothes/male_worksuit01', 'clothes/shoes01', 'clothes/shoes02', 'clothes/shoes04',
    'hair/long01', 'hair/ponytail01', 'hair/short01', 'hair/short02', 'hair/short04',
    'eyebrows/eyebrow001', 'eyebrows/eyebrow005', 'eyebrows/eyebrow006', 'eyebrows/eyebrow009',
    'eyelashes/eyelashes01', 'eyelashes/eyelashes02', 'teeth/teeth_base', 'tongue/tongue01'
)
$single = @(
    'eyes/low-poly/low-poly.mhclo', 'eyes/low-poly/low-poly.obj', 'eyes/materials/brown_eye.png', 'eyes/materials/grey_eye.png', 'eyes/materials/green_eye.png',
    'skins/middleage_caucasian_male/middleage_lightskinned_male_diffuse.png', 'skins/old_caucasian_male/old_lightskinned_male_diffuse.png',
    'skins/young_caucasian_female/young_lightskinned_female_diffuse.png', 'skins/young_caucasian_male/young_lightskinned_male_diffuse.png'
)
$wanted = { param($n) ($single -contains $n) -or (($parts | Where-Object { $n.StartsWith("$_/") }) -and ($n -match '\.(obj|mhclo)$|_(diffuse|normal)\.png$|eyebrow\d+\.png$|eyelashes\d+\.png$|teeth\.png$')) }
# La gente per strada: altri capi, pettinature e pelli dello stesso pacchetto, con le texture ridotte a 1024 px.
$folk = @(
    'clothes/female_casualsuit01', 'clothes/female_casualsuit02', 'clothes/female_sportsuit01', 'clothes/male_casualsuit01',
    'clothes/male_casualsuit02', 'clothes/male_casualsuit04', 'clothes/male_casualsuit06', 'clothes/fedora01',
    'hair/bob01', 'hair/bob02', 'hair/braid01', 'hair/short03', 'hair/afro01', 'eyebrows/eyebrow002',
    'eyebrows/eyebrow010', 'skins/young_african_female', 'skins/young_african_male', 'skins/middleage_african_female',
    'skins/middleage_caucasian_female', 'skins/old_caucasian_female'
)
function Test-Folk($name) {
    $dir = Join-Path $chars $name
    $leaf = Split-Path $name -Leaf
    if ($name.StartsWith('skins/')) { return [bool](Get-ChildItem $dir -Filter '*_diffuse.png' -ErrorAction SilentlyContinue) }
    if ($name.StartsWith('eyebrows/')) { return (Test-Path "$dir\$leaf.obj") -and (Test-Path "$dir\$leaf.png") }
    return (Test-Path "$dir\$leaf.obj") -and (Test-Path "$dir\${leaf}_diffuse.png")
}

function Save-Texture($entry, $target, [bool]$grey) {
    Add-Type -AssemblyName System.Drawing
    $memory = New-Object IO.MemoryStream
    $stream = $entry.Open()
    try { $stream.CopyTo($memory) } finally { $stream.Dispose() }
    $memory.Position = 0
    $image = [Drawing.Image]::FromStream($memory)
    if (-not $grey -and $image.Width -le 1024) {   # gia piccola: resta com'e
        [IO.File]::WriteAllBytes($target, $memory.ToArray())
        $image.Dispose(); $memory.Dispose()
        return
    }
    $gain = 1.0
    if ($grey) {   # luminosita media portata a un valore fisso
        $small = New-Object Drawing.Bitmap(32, 32)
        $g = [Drawing.Graphics]::FromImage($small)
        $g.DrawImage($image, 0, 0, 32, 32)
        $g.Dispose()
        $sum = 0.0
        for ($y = 0; $y -lt 32; $y++) { for ($x = 0; $x -lt 32; $x++) { $c = $small.GetPixel($x, $y); $sum += 0.3 * $c.R + 0.59 * $c.G + 0.11 * $c.B } }
        $small.Dispose()
        $gain = [float](0.55 * 255 / [Math]::Max(1.0, $sum / 1024))
    }
    $out = New-Object Drawing.Bitmap(1024, 1024, [Drawing.Imaging.PixelFormat]::Format32bppArgb)
    $g = [Drawing.Graphics]::FromImage($out)
    $g.InterpolationMode = 'HighQualityBicubic'
    $g.PixelOffsetMode = 'HighQuality'
    $attributes = New-Object Drawing.Imaging.ImageAttributes
    $attributes.SetWrapMode('TileFlipXY')
    if ($grey) {
        $matrix = New-Object Drawing.Imaging.ColorMatrix
        $matrix.Matrix00 = $matrix.Matrix01 = $matrix.Matrix02 = [float](0.30 * $gain)
        $matrix.Matrix10 = $matrix.Matrix11 = $matrix.Matrix12 = [float](0.59 * $gain)
        $matrix.Matrix20 = $matrix.Matrix21 = $matrix.Matrix22 = [float](0.11 * $gain)
        $attributes.SetColorMatrix($matrix)
    }
    $area = New-Object Drawing.Rectangle(0, 0, 1024, 1024)
    $g.DrawImage($image, $area, 0, 0, $image.Width, $image.Height, [Drawing.GraphicsUnit]::Pixel, $attributes)
    $g.Dispose()
    $out.Save($target, [Drawing.Imaging.ImageFormat]::Png)
    $out.Dispose(); $image.Dispose(); $memory.Dispose()
}

# ---------------------------------------------------------------- niente marchi
# Alcune magliette del pacchetto portano il logo di MakeHuman: si copre con un pezzo di stoffa pulita preso
# accanto. (Le scarpe shoes05 e shoes06 hanno marchi di ditte vere, percio non si usano proprio.)
# Riquadri sulla texture a 1024 px: sinistra, alto, largo, altezza, e da quanto lontano si copia (dx, dy).
$logos = @{
    'female_casualsuit01' = @(, @(736, 164, 150, 146, -200, 0))
    'female_casualsuit02' = @(, @(736, 164, 150, 146, -200, 0))
    'male_casualsuit02'   = @(, @(510, 108, 126, 128, 0, 132))
    'male_casualsuit04'   = @(, @(510, 108, 126, 128, 0, 132))
    'male_casualsuit06'   = @(@(452, 122, 186, 92, 0, 98), @(200, 114, 102, 56, 0, 62), @(748, 158, 26, 26, 0, 34))
}
function Remove-Logos([string]$name, [string]$file) {
    if (-not $logos.ContainsKey($name) -or -not (Test-Path $file)) { return }
    Add-Type -AssemblyName System.Drawing
    $source = [Drawing.Image]::FromFile($file)
    $map = New-Object Drawing.Bitmap($source.Width, $source.Height, [Drawing.Imaging.PixelFormat]::Format32bppArgb)
    $g = [Drawing.Graphics]::FromImage($map)
    $g.DrawImage($source, 0, 0, $source.Width, $source.Height)
    $g.Dispose(); $source.Dispose()
    foreach ($r in $logos[$name]) {
        for ($y = 0; $y -lt $r[3]; $y++) {
            for ($x = 0; $x -lt $r[2]; $x++) {
                $px = $r[0] + $x; $py = $r[1] + $y
                # Ai bordi il rattoppo sfuma nella stoffa che c'era.
                $k = [Math]::Min(1.0, [Math]::Min([Math]::Min($x, $r[2] - 1 - $x), [Math]::Min($y, $r[3] - 1 - $y)) / 8.0)
                $a = $map.GetPixel($px, $py); $b = $map.GetPixel($px + $r[4], $py + $r[5])
                $mix = [Drawing.Color]::FromArgb($a.A, [int]($a.R + ($b.R - $a.R) * $k), [int]($a.G + ($b.G - $a.G) * $k), [int]($a.B + ($b.B - $a.B) * $k))
                $map.SetPixel($px, $py, $mix)
            }
        }
    }
    $map.Save($file, [Drawing.Imaging.ImageFormat]::Png)
    $map.Dispose()
}

$missing = @($single | Where-Object { -not (Test-Path (Join-Path $chars $_)) }) + @($parts | Where-Object { -not (Test-Path (Join-Path $chars "$_/$(Split-Path $_ -Leaf).obj")) }) +
    @($folk | Where-Object { -not (Test-Folk $_) })
if ($missing.Count) {
    $zipSha = 'B542127A8E25547C7C29C19F2D1D2ADB9A664C80396ECD694095DBC8028A0107'
    $zip = $Pacchetto
    if (-not $zip) {
        $zip = Join-Path ([IO.Path]::GetTempPath()) 'vespro-makehuman-system-assets.zip'
        if (-not (Test-Sha $zip $zipSha)) {
            Write-Host 'pacchetto MakeHuman (268 MB)...'
            Invoke-WebRequest 'https://files.makehumancommunity.org/asset_packs/makehuman_system_assets/makehuman_system_assets_cc0.zip' -UserAgent $agent -OutFile $zip -TimeoutSec 3600 -UseBasicParsing
        }
    }
    if (-not (Test-Sha $zip $zipSha)) { throw "SHA256 errato per il pacchetto MakeHuman: $zip" }
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    $archive = [IO.Compression.ZipFile]::OpenRead($zip)
    $count = 0
    try {
        foreach ($entry in $archive.Entries) {
            # Si estraggono solo i nomi attesi: niente percorsi decisi dall'archivio.
            if ($entry.FullName.Contains('..') -or -not (& $wanted $entry.FullName)) { continue }
            $target = Join-Path $chars $entry.FullName
            New-Item -ItemType Directory -Force (Split-Path $target -Parent) | Out-Null
            [IO.Compression.ZipFileExtensions]::ExtractToFile($entry, $target, $true)
            $count++
        }
        foreach ($name in $folk) {
            if (Test-Folk $name) { continue }
            $leaf = Split-Path $name -Leaf
            $dir = Join-Path $chars $name   # cartella e nomi decisi qui, non dall'archivio
            foreach ($entry in $archive.Entries) {
                if ($entry.FullName -ne "$name/$($entry.Name)" -or $entry.Name -notmatch '\.(obj|mhclo|png)$' -or $entry.Name -match '_ao\.png$') { continue }
                # Il cappello e i capelli ricci hanno file col nome senza numero: il gioco li cerca col nome della cartella.
                $file = $entry.Name -replace '^(fedora|afro)(?=[._])', $leaf
                New-Item -ItemType Directory -Force $dir | Out-Null
                if ($file.EndsWith('.png')) {
                    Save-Texture $entry (Join-Path $dir $file) $false
                    if ($file -eq "${leaf}_diffuse.png") { Remove-Logos $leaf (Join-Path $dir $file) }
                }
                else { [IO.Compression.ZipFileExtensions]::ExtractToFile($entry, (Join-Path $dir $file), $true) }
                $count++
            }
        }
    } finally { $archive.Dispose() }
    Write-Host "vestiti, capelli e pelle: $count file"
}

# ---------------------------------------------------------------- abiti d'epoca ed elmo (MakeHuman community: CC0 e CC BY)
# Solo gli asset in cui la licenza del pacchetto e quella scritta nel file coincidono. I nomi dei file si
# uniformano a quelli che il gioco cerca e le texture si riducono a 1024 px; quelle delle vesti diventano
# grigie, cosi il colore lo decide il gioco.
$community = @(
    @{ pack = 'suits02'; file = 'suits02_cc0'; sha = '437F4D7AB92B698C1FB1047E7D62B22C11F195B2473E936118661DC8E6B7EB7A'; assets = @(
        @{ name = 'donitz_monk_robe'; obj = 'Monks_Robe.obj'; diffuse = 'robe_brown__diffuse.png'; normal = 'robe__normal_gl.png'; grey = $true },
        @{ name = 'donitz_monk_robe_hood'; obj = 'Monks_Hood.obj'; diffuse = 'robe_brown__diffuse.png'; normal = 'robe__normal_gl.png'; grey = $true },
        @{ name = 'rehmanpolanski_viking_tunic'; obj = 'tunicviking.obj'; diffuse = 'TUNIC_Viking.png' }) },
    @{ pack = 'hats04'; file = 'hats04_cc-by'; sha = '7BADD55CE80DF6ED2528CC9C95BD2843EE5721B33ECA15BF503C120ECBFBE2DC'; assets = @(
        @{ name = 'culturalibre_warrior_helmet_02'; obj = 'warrior_helmet_02.obj'; diffuse = 'helmet.png' }) }
)
foreach ($pack in $community) {
    $needed = @($pack.assets | Where-Object { $d = Join-Path $chars "clothes\$($_.name)"; -not (Test-Path "$d\$($_.name).obj") -or -not (Test-Path "$d\$($_.name)_diffuse.png") })
    if (-not $needed.Count) { continue }
    Write-Host "pacchetto MakeHuman $($pack.pack)..."
    $zip = Join-Path ([IO.Path]::GetTempPath()) "vespro-$($pack.pack).zip"
    Get-File "https://files.makehumancommunity.org/asset_packs/$($pack.pack)/$($pack.file).zip" $zip $pack.sha
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    $archive = [IO.Compression.ZipFile]::OpenRead($zip)
    try {
        foreach ($asset in $needed) {
            $dir = Join-Path $chars "clothes\$($asset.name)"   # percorsi decisi qui, non dall'archivio
            New-Item -ItemType Directory -Force $dir | Out-Null
            $from = "clothes/$($asset.name)/"
            $mhclo = $archive.GetEntry("$from$($asset.name).mhclo")
            $obj = $archive.GetEntry("$from$($asset.obj)")
            $diffuse = $archive.GetEntry("$from$($asset.diffuse)")
            if (-not ($mhclo -and $obj -and $diffuse)) { throw "file mancanti nel pacchetto per $($asset.name)" }
            [IO.Compression.ZipFileExtensions]::ExtractToFile($mhclo, "$dir\$($asset.name).mhclo", $true)
            [IO.Compression.ZipFileExtensions]::ExtractToFile($obj, "$dir\$($asset.name).obj", $true)
            Save-Texture $diffuse "$dir\$($asset.name)_diffuse.png" ([bool]$asset.grey)
            if ($asset.normal) { Save-Texture $archive.GetEntry("$from$($asset.normal)") "$dir\$($asset.name)_normal.png" $false }
            Write-Host "  $($asset.name)"
        }
    } finally { $archive.Dispose() }
}

# ---------------------------------------------------------------- camminata e corsa (motion capture CMU)
Write-Host 'movimenti registrati (CMU)'
$cmu = 'https://raw.githubusercontent.com/una-dinosauria/cmu-mocap/master/data'
Get-File "$cmu/007/07_01.bvh" (Join-Path $root 'anim\walk.bvh') 'F8D82EA6ED1AAB0CB7D9EE680F476B65471E2322E1DA84ADD8A8527A2CB0B9A2'
Get-File "$cmu/009/09_01.bvh" (Join-Path $root 'anim\run.bvh') '90641CCCA814B9D8D59F63576A548BB5612477364462D142A9F741268FBE3B78'

# ---------------------------------------------------------------- animazioni dei personaggi (Quaternius, CC0)
# itch.io non ha indirizzi stabili: i due file stanno nella repository, qui si controlla solo che siano quelli.
$ual = @{ 'anim\ual1.glb' = '69591853D817488EDAA8FD9BF8FC1D821EAEAF789F8627B3CD23B41C4ED67997'
          'anim\ual2.glb' = '8CEE20AB1BC55130092447E810E26DF22DD2803ECCC54F52137A7D54D7AB88A8' }
foreach ($file in $ual.Keys) {
    $path = Join-Path $root $file
    if (-not (Test-Path $path) -or (Get-FileHash $path -Algorithm SHA256).Hash -ne $ual[$file]) {
        Write-Warning "$file manca o e' diverso: riprendilo dalla repository (git checkout -- assets/anim)."
    }
}

# ---------------------------------------------------------------- crediti
$lines = @(
    "Mappa di Pisa (map/pisa.txt): (c) OpenStreetMap contributors, licenza ODbL 1.0",
    "  https://www.openstreetmap.org/copyright  (estratta con tools/fetch-map.ps1; chi ridistribuisce il file o",
    "  una sua versione modificata deve farlo con la stessa licenza).",
    "",
    "Texture e cieli da https://polyhaven.com - licenza CC0 1.0 (pubblico dominio).", "")
foreach ($name in $textures.Keys) { $lines += "textures/$name : https://polyhaven.com/a/$($textures[$name])" }
foreach ($name in $skies.Keys) { $lines += "sky/$name.hdr : https://polyhaven.com/a/$($skies[$name])" }
$lines += @(
    "",
    "Texture dipinte del cartone (cartella textures_dipinte), rifatte con tools/dipingi-texture.ps1:",
    "  - conci, ciottoli, mattoni, assi, intonaco: dal pacchetto 'AI Boom anime cel textures 2K' (immagini generate con",
    "    un'AI, aiboom.ai), licenza CC0 1.0; colori e luminosita ritoccati, normali capovolte, altezze ricavate.",
    "    https://github.com/tenlyra-ai/aiboom-anime-cel-textures-2k-cc0",
    "  - tutte le altre (coppi, marmo, lastroni, selciato, prato, terra, roccia, corteccia, metallo, acciaio, lana,",
    "    stoffa, cuoio, asfalto): disegnate dallo script, parte del progetto.")
$lines += @(
    "",
    "Corpi, vestiti, capelli, occhi e pelle (cartella chars) da MakeHuman - licenza CC0 1.0 (vedi chars/LICENSE.ASSETS.md).",
    "  https://github.com/makehumancommunity/mpfb2  (corpo base, forme, pesi dello scheletro)",
    "  https://files.makehumancommunity.org  (pacchetto makehuman_system_assets_cc0)",
    "  La gente per strada usa altri capi, pettinature e pelli dello stesso pacchetto CC0, con le texture ridotte a 1024 px;",
    "  il logo di MakeHuman sulle magliette e coperto, e le scarpe con marchi di ditte vere non si usano.",
    "  Forme dei visi (chars/face): data/targets di mpfb2; espressioni e forme della bocca: pacchetti faceunits01 e",
    "  visemes02 di Mika Suominen (files.makehumancommunity.org/functional) - CC0 1.0.",
    "  Tonaca e cappuccio da monaco (chars/clothes/donitz_*) di Donitz, tunica di maglia (chars/clothes/rehmanpolanski_*)",
    "  di Rehman Polanski: pacchetto suits02 - CC0 1.0. Texture ridotte a 1024 px, quelle della tonaca rese grigie.",
    "",
    "Elmo cornuto (chars/clothes/culturalibre_warrior_helmet_02): di culturalibre, da un modello originale di Maria del Mar",
    "  Martinez - licenza CC BY (https://creativecommons.org/licenses/by/4.0/). Pacchetto MakeHuman hats04,",
    "  https://files.makehumancommunity.org/asset_packs/hats04/hats04_cc-by.zip ; texture ridotta, colore cambiato nel gioco.",
    "",
    "Camminata e corsa (cartella anim): CMU Graphics Lab Motion Capture Database, nella conversione BVH di Bruce Hahne",
    "  (copia: https://github.com/una-dinosauria/cmu-mocap). walk.bvh = 07_01, run.bvh = 09_01. Uso libero; non rivendere i file di movimento in se'.",
    "  The data used in this project was obtained from mocap.cs.cmu.edu.",
    "  The database was created with funding from NSF EIA-0196217.",
    "",
    "Animazioni dei personaggi (anim/ual1.glb, anim/ual2.glb): Universal Animation Library 1 e 2, di Quaternius -",
    "  licenza CC0 1.0 (vedi anim/LICENSE_UAL.txt).",
    "  https://quaternius.itch.io/universal-animation-library",
    "  https://quaternius.itch.io/universal-animation-library-2"
)
$lines | Set-Content (Join-Path $root 'CREDITI.txt') -Encoding utf8
Write-Host "Fatto."
