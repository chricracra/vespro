# Scarica il centro di Pisa da OpenStreetMap (Overpass) e lo converte in assets\map\pisa.txt:
# metri, x = est, z = nord, origine sul Ponte di Mezzo. Dati (c) OpenStreetMap contributors, ODbL 1.0.
#   -Xml <file>   usa un estratto gia' scaricato
param([string]$Xml)
$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'
$root = Join-Path (Split-Path $PSScriptRoot -Parent) 'assets\map'
$lat0 = 43.71600
$lon0 = 10.40170
$mLat = 111132.0
$mLon = 111320.0 * [Math]::Cos($lat0 * [Math]::PI / 180.0)
$inv = [Globalization.CultureInfo]::InvariantCulture
$box = '43.7062,10.3862,43.7275,10.4125'
$query = @"
[out:xml][timeout:180];
(
  way["building"]($box);
  relation["building"]($box);
  way["highway"]($box);
  way["natural"="water"]($box);
  relation["natural"="water"]($box);
  way["waterway"="riverbank"]($box);
  relation["waterway"="riverbank"]($box);
  way["leisure"~"^(park|garden)$"]($box);
  relation["leisure"~"^(park|garden)$"]($box);
  way["landuse"~"^(grass|meadow)$"]($box);
  relation["landuse"~"^(grass|meadow)$"]($box);
  way["place"="square"]($box);
  relation["place"="square"]($box);
  relation["highway"="pedestrian"]($box);
  way["barrier"="city_wall"]($box);
  way["historic"="citywalls"]($box);
  node["natural"="tree"]($box);
  way["natural"="tree_row"]($box);
);
out body geom;
"@

if (-not $Xml) {
    $dir = Join-Path ([IO.Path]::GetTempPath()) ('vespro-mappa-' + [guid]::NewGuid().ToString('N'))
    New-Item -ItemType Directory $dir | Out-Null
    $Xml = Join-Path $dir 'pisa.osm'
    Invoke-WebRequest 'https://overpass-api.de/api/interpreter' -Method Post -Body @{ data = $query } -UserAgent 'vespro-map-fetch/1.0' -OutFile $Xml -TimeoutSec 300 -UseBasicParsing
}
$doc = New-Object Xml.XmlDocument
$doc.XmlResolver = $null
$doc.Load($Xml)

$out = New-Object Text.StringBuilder
[void]$out.AppendLine('# (c) OpenStreetMap contributors - dati sotto Open Database License (ODbL) 1.0, https://www.openstreetmap.org/copyright')
[void]$out.AppendLine("# Estratto del centro di Pisa. Metri, x = est, z = nord, origine lat $($lat0.ToString($inv)) lon $($lon0.ToString($inv)).")

function Get-Tags($e) {
    $t = @{}
    foreach ($c in $e.ChildNodes) { if ($c.Name -eq 'tag') { $t[$c.GetAttribute('k')] = $c.GetAttribute('v') } }
    return $t
}
function Get-Points($e) {
    $list = New-Object 'Collections.Generic.List[string]'
    foreach ($c in $e.ChildNodes) {
        if ($c.Name -ne 'nd' -or -not $c.HasAttribute('lat')) { continue }
        $x = ([double]::Parse($c.GetAttribute('lon'), $inv) - $lon0) * $mLon
        $z = ([double]::Parse($c.GetAttribute('lat'), $inv) - $lat0) * $mLat
        $list.Add($x.ToString('0.##', $inv) + ' ' + $z.ToString('0.##', $inv))
    }
    return , $list
}
# Ricompone gli anelli di un multipoligono unendo i tratti che si toccano agli estremi.
function Join-Rings($ways) {
    $rings = @()
    $open = New-Object 'Collections.Generic.List[object]'
    foreach ($w in $ways) { if ($w.Count -gt 1) { $open.Add($w) } }
    while ($open.Count) {
        $cur = New-Object 'Collections.Generic.List[string]'
        $cur.AddRange($open[0]); $open.RemoveAt(0)
        $grown = $true
        while ($cur[0] -ne $cur[$cur.Count - 1] -and $grown) {
            $grown = $false
            for ($i = 0; $i -lt $open.Count; $i++) {
                $s = $open[$i]
                $end = $cur[$cur.Count - 1]
                if ($s[0] -eq $end) { for ($k = 1; $k -lt $s.Count; $k++) { $cur.Add($s[$k]) } }
                elseif ($s[$s.Count - 1] -eq $end) { for ($k = $s.Count - 2; $k -ge 0; $k--) { $cur.Add($s[$k]) } }
                else { continue }
                $open.RemoveAt($i); $grown = $true; break
            }
        }
        $rings += , $cur
    }
    return , $rings
}
function Add-Record($head, $points, $name, [bool]$closed) {
    $n = $points.Count
    if ($closed -and $n -gt 1 -and $points[0] -eq $points[$n - 1]) { $n-- }
    if (($closed -and $n -lt 3) -or $n -lt 2) { return }
    [void]$out.Append($head).Append(' ').Append($n)
    for ($i = 0; $i -lt $n; $i++) { [void]$out.Append(' ').Append($points[$i]) }
    if ($name) { [void]$out.Append("`t").Append(($name -replace '[\t\r\n]', ' ')) }
    [void]$out.Append("`n")
}
function Get-Height($t) {
    $h = 0.0
    if ($t['height']) { [void][double]::TryParse(($t['height'] -replace '[^0-9.]', ''), [Globalization.NumberStyles]::Float, $inv, [ref]$h) }
    $l = 0.0
    if ($t['building:levels']) { [void][double]::TryParse(($t['building:levels'] -replace '[^0-9.]', ''), [Globalization.NumberStyles]::Float, $inv, [ref]$l) }
    return "$($l.ToString('0.#', $inv)) $($h.ToString('0.#', $inv))"
}
function Get-Kind($t) {
    $b = $t['building']
    if ($t['amenity'] -eq 'place_of_worship' -or $b -match '^(church|cathedral|chapel|baptistery|monastery)$') { return 1 }
    if ($t['man_made'] -eq 'tower' -or $b -match 'tower') { return 2 }
    if ($b -match '^(roof|carport|shed|garage|garages|hut|kiosk)$') { return 3 }
    return 0
}
function Add-Feature($t, $points, $holes) {
    $name = $t['name']
    if ($t['building'] -and $t['building'] -ne 'no') {
        if ($t['location'] -eq 'underground' -or ($t['layer'] -and $t['layer'].StartsWith('-'))) { return }
        Add-Record ("B $(Get-Kind $t) $(Get-Height $t)") $points $name $true
        foreach ($h in $holes) { Add-Record 'H' $h $null $true }
    } elseif ($t['natural'] -eq 'water' -or $t['waterway'] -eq 'riverbank') {
        if ($t['water'] -match '^(fountain|pool|basin)$' -or $t['amenity'] -eq 'fountain') { return }
        Add-Record 'W' $points $name $true
        foreach ($h in $holes) { Add-Record 'WI' $h $null $true }
    } elseif ($t['leisure'] -match '^(park|garden)$' -or $t['landuse'] -match '^(grass|meadow)$') {
        Add-Record 'G' $points $name $true
    } elseif ($t['place'] -eq 'square' -or ($t['highway'] -eq 'pedestrian' -and ($t['area'] -eq 'yes' -or $t['type'] -eq 'multipolygon'))) {
        Add-Record 'S' $points $name $true
    }
}

foreach ($e in $doc.DocumentElement.ChildNodes) {
    if ($e.Name -eq 'node') {
        $t = Get-Tags $e
        if ($t['natural'] -eq 'tree') {
            $x = ([double]::Parse($e.GetAttribute('lon'), $inv) - $lon0) * $mLon
            $z = ([double]::Parse($e.GetAttribute('lat'), $inv) - $lat0) * $mLat
            [void]$out.Append("T $($x.ToString('0.##', $inv)) $($z.ToString('0.##', $inv))`n")
        }
    } elseif ($e.Name -eq 'way') {
        $t = Get-Tags $e
        $p = Get-Points $e
        if ($t['barrier'] -eq 'city_wall' -or $t['historic'] -eq 'citywalls') { Add-Record 'M' $p $null $false; if (-not $t['building']) { continue } }
        if ($t['natural'] -eq 'tree_row') { Add-Record 'TR' $p $null $false; continue }
        $hw = $t['highway']
        if ($hw -and -not ($t['area'] -eq 'yes') -and -not ($t['building'])) {
            if ($hw -match '^(proposed|construction|corridor|elevator|platform|bus_stop|raceway)$') { continue }
            if ($t['tunnel'] -eq 'yes' -or $t['indoor'] -eq 'yes' -or ($t['layer'] -and $t['layer'].StartsWith('-'))) { continue }
            $class = 3
            $width = 6.0
            if ($hw -match '^(footway|path|steps|cycleway|bridleway|track)$') { $class = 1; $width = 2.5 }
            elseif ($hw -eq 'pedestrian') { $class = 2; $width = 7.0 }
            elseif ($hw -match '^(primary|secondary|tertiary|trunk)') { $class = 4; $width = 9.0 }
            $w = 0.0
            if ($t['width'] -and [double]::TryParse(($t['width'] -replace '[^0-9.]', ''), [Globalization.NumberStyles]::Float, $inv, [ref]$w) -and $w -gt 1) { $width = $w }
            $flags = 0
            if ($t['bridge'] -and $t['bridge'] -ne 'no') { $flags = 1 }
            Add-Record "R $class $($width.ToString('0.#', $inv)) $flags" $p $t['name'] $false
            continue
        }
        Add-Feature $t $p @()
    } elseif ($e.Name -eq 'relation') {
        $t = Get-Tags $e
        $outer = @(); $inner = @()
        foreach ($m in $e.ChildNodes) {
            if ($m.Name -ne 'member' -or $m.GetAttribute('type') -ne 'way') { continue }
            $p = Get-Points $m
            if ($m.GetAttribute('role') -eq 'inner') { $inner += , $p } else { $outer += , $p }
        }
        $outerRings = Join-Rings $outer
        $innerRings = Join-Rings $inner
        $first = $true
        foreach ($r in $outerRings) {
            # I cortili vanno col primo anello esterno: per il disegno basta.
            $holes = @(); if ($first) { $holes = $innerRings; $first = $false }
            Add-Feature $t $r $holes
        }
    }
}

New-Item -ItemType Directory -Force $root | Out-Null
[IO.File]::WriteAllText((Join-Path $root 'pisa.txt'), $out.ToString(), (New-Object Text.UTF8Encoding($false)))
@"
pisa.txt: estratto del centro di Pisa.
(c) OpenStreetMap contributors. Dati disponibili sotto la Open Database License (ODbL) 1.0:
https://opendatacommons.org/licenses/odbl/1-0/  -  https://www.openstreetmap.org/copyright
Si rigenera con tools\fetch-map.ps1.
"@ | Set-Content (Join-Path $root 'LICENZA.txt') -Encoding utf8

$lines = $out.ToString().Split("`n")
"scritto assets\map\pisa.txt: {0:N0} KB" -f ($out.Length / 1KB)
$lines | Where-Object { $_ -and $_[0] -ne '#' } | Group-Object { ($_ -split ' ')[0] } | ForEach-Object { "  $($_.Name): $($_.Count)" }
