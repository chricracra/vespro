# Scarica tutto quello che il gioco non crea da se': texture e cieli (Poly Haven), corpi, vestiti e
# capelli (MakeHuman) e i movimenti di camminata e corsa (motion capture della Carnegie Mellon).
# Ogni file viene verificato con la sua impronta; quelli gia' presenti e integri non si riscaricano.
#   -SoloPersonaggi    salta texture e cieli
#   -Pacchetto <zip>   usa un pacchetto MakeHuman gia' scaricato invece di riscaricare i suoi 268 MB
param([switch]$SoloPersonaggi, [string]$Pacchetto)
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'
$agent = 'vespro-asset-fetch/1.0'
$root = Join-Path (Split-Path $PSScriptRoot -Parent) 'assets'

# ---------------------------------------------------------------- texture e cieli (CC0)
# nome nel gioco = id dell'asset su polyhaven.com
$textures = [ordered]@{
    soil    = 'brown_mud_rocks_01'
    path    = 'stony_dirt_path'
    rock    = 'rock_face_03'
    ruin    = 'rustic_stone_wall'
    abbeyf  = 'pavement_01'
    abbeyw  = 'medieval_blocks_05'
    courtf  = 'stone_floor'
    courtw  = 'castle_wall_slates'
    bark    = 'bark_brown_02'
    wood    = 'weathered_planks'
    metal   = 'metal_plate_02'
    cloth   = 'denim_fabric'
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

# ---------------------------------------------------------------- vestiti, capelli, pelle (MakeHuman, CC0)
$parts = @(
    'clothes/female_elegantsuit01', 'clothes/male_casualsuit03', 'clothes/male_casualsuit05', 'clothes/male_elegantsuit01',
    'clothes/male_worksuit01', 'clothes/shoes01', 'clothes/shoes02', 'clothes/shoes04',
    'hair/long01', 'hair/ponytail01', 'hair/short01', 'hair/short02', 'hair/short04',
    'eyebrows/eyebrow001', 'eyebrows/eyebrow006'
)
$single = @(
    'eyes/low-poly/low-poly.mhclo', 'eyes/low-poly/low-poly.obj', 'eyes/materials/brown_eye.png', 'eyes/materials/grey_eye.png', 'eyes/materials/green_eye.png',
    'skins/middleage_caucasian_male/middleage_lightskinned_male_diffuse.png', 'skins/old_caucasian_male/old_lightskinned_male_diffuse.png',
    'skins/young_caucasian_female/young_lightskinned_female_diffuse.png', 'skins/young_caucasian_male/young_lightskinned_male_diffuse.png'
)
$wanted = { param($n) ($single -contains $n) -or (($parts | Where-Object { $n.StartsWith("$_/") }) -and ($n -match '\.(obj|mhclo)$|_(diffuse|normal)\.png$|eyebrow\d+\.png$')) }
$missing = @($single | Where-Object { -not (Test-Path (Join-Path $chars $_)) }) + @($parts | Where-Object { -not (Test-Path (Join-Path $chars "$_/$(Split-Path $_ -Leaf).obj")) })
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
    } finally { $archive.Dispose() }
    Write-Host "vestiti, capelli e pelle: $count file"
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
    "Corpi, vestiti, capelli, occhi e pelle (cartella chars) da MakeHuman - licenza CC0 1.0 (vedi chars/LICENSE.ASSETS.md).",
    "  https://github.com/makehumancommunity/mpfb2  (corpo base, forme, pesi dello scheletro)",
    "  https://files.makehumancommunity.org  (pacchetto makehuman_system_assets_cc0)",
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
