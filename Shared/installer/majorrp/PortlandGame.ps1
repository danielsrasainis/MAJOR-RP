# Portland RP - builds the Liberty City game folder from the player's own GTA San Andreas.
# The original GTA SA folder is only READ, never changed.
#   -Gta  : the player's GTA San Andreas folder (must contain models\gta3.img)
#   -Out  : the new game folder to create (e.g. C:\Program Files\Portland RP\game)
#   -Map  : folder with the Portland map files (lc.img, lc.ide, lc.ipl, water.dat, sa_ids_replaced.txt)
param(
    [Parameter(Mandatory)] [string]$Gta,
    [Parameter(Mandatory)] [string]$Out,
    [Parameter(Mandatory)] [string]$Map,
    [ValidateSet('full','nolc','copy')] [string]$Mode = 'full'   # test modes: copy = plain SA copy, nolc = SA map removed but no Liberty City
)
$ErrorActionPreference = 'Stop'
function Say($t) { Write-Host "[PortlandGame] $t" }

if (-not (Test-Path (Join-Path $Gta 'models\gta3.img'))) { throw "GTA San Andreas not found in '$Gta'" }
foreach ($f in 'lc.img','lc.ide','lc.ipl','water.dat','sa_ids_replaced.txt') {
    if (-not (Test-Path (Join-Path $Map $f))) { throw "Map file missing: $f" }
}
if ((Resolve-Path $Gta).Path.TrimEnd('\') -eq [IO.Path]::GetFullPath($Out).TrimEnd('\')) { throw 'Out must not be the GTA folder' }
New-Item -ItemType Directory -Force -Path $Out | Out-Null

# 1. Big read-only folders: link (junction) to the player's GTA folder, no copy needed.
foreach ($d in 'audio','anim','movies','text') {
    $src = Join-Path $Gta $d; $dst = Join-Path $Out $d
    if ((Test-Path $src) -and -not (Test-Path $dst)) {
        cmd /c mklink /J "`"$dst`"" "`"$src`"" | Out-Null
        if (-not (Test-Path $dst)) { Copy-Item $src $dst -Recurse }
        Say "linked $d"
    }
}
# 2. Root files + data + models (copied; these get changed or must sit next to each other)
Get-ChildItem $Gta -File | ForEach-Object { Copy-Item $_.FullName (Join-Path $Out $_.Name) -Force }
Copy-Item (Join-Path $Gta 'data') $Out -Recurse -Force
New-Item -ItemType Directory -Force -Path (Join-Path $Out 'models') | Out-Null
Get-ChildItem (Join-Path $Gta 'models') | ForEach-Object { Copy-Item $_.FullName (Join-Path $Out 'models') -Recurse -Force }
Say 'copied game data'

if ($Mode -eq 'copy') { Say 'copy mode: done'; exit 0 }
# 3. Block GTA SA's outdoor (and interior) map streaming: rename *.ipl entries inside the COPIED archives.
#    Also hide the DFFs of the SA models freed for Liberty City (.dff -> .dfx). GTA puts every DFF without a
#    model into a list that holds only 550; thousands of freed names overflowed it and player.dff was lost
#    (crash 0x4D5F6F when the player spawns).
#    (The list of freed names is filled in step 4; the archives are patched after it.)
$hide = New-Object 'System.Collections.Generic.HashSet[string]' ([StringComparer]::OrdinalIgnoreCase)
$keep = New-Object 'System.Collections.Generic.HashSet[string]' ([StringComparer]::OrdinalIgnoreCase)
$script:hidden = 0
# SA interiors stay: their text IPLs (DATA\MAPS\INTERIOR\*.IPL) are kept in gta.dat, and their streamed parts
# (<name>_streamN.ipl inside the archives) must stay loadable too.
$keepIpl = New-Object 'System.Collections.Generic.HashSet[string]' ([StringComparer]::OrdinalIgnoreCase)
foreach ($l in Get-Content (Join-Path $Out 'data\gta.dat')) { if ($l -match '^\s*IPL\s+DATA\\MAPS\\INTERIOR\\([^\\\s]+)\.IPL\s*$') { [void]$keepIpl.Add($Matches[1]) } }
function Block-Ipl($img) {
    $fs = [IO.File]::Open($img, 'Open', 'ReadWrite'); $br = New-Object IO.BinaryReader($fs)
    if ([Text.Encoding]::ASCII.GetString($br.ReadBytes(4)) -ne 'VER2') { $fs.Close(); throw "$img is not VER2" }
    $n = $br.ReadUInt32(); $blocked = 0
    for ($i = 0; $i -lt $n; $i++) {
        $pos = 8 + $i * 32 + 8
        $fs.Position = $pos; $raw = $br.ReadBytes(24)
        $name = [Text.Encoding]::ASCII.GetString($raw).Split([char]0)[0]
        $isKept = $name -match '^(.+?)_stream\d+\.ipl$' -and $keepIpl.Contains($Matches[1])
        if ($name.ToLower().EndsWith('.ipl') -and -not $isKept) {
            $new = [Text.Encoding]::ASCII.GetBytes($name.Substring(0, $name.Length - 4) + '.ipx')
            $fs.Position = $pos; $fs.Write($new, 0, $new.Length); $blocked++
        } elseif ($name.ToLower().EndsWith('.dff') -and $hide.Contains($name.Substring(0, $name.Length - 4))) {
            $new = [Text.Encoding]::ASCII.GetBytes($name.Substring(0, $name.Length - 4) + '.dfx')
            $fs.Position = $pos; $fs.Write($new, 0, $new.Length); $script:hidden++
        }
    }
    $fs.Close(); return $blocked
}

# 4. Free the model IDs Liberty City uses (remove their objs/tobj/anim AND 2dfx lines from the copied SA .ide files;
#    a 2dfx line for a removed model crashes the game while loading)
$ids = @{}; if ($Mode -eq 'full') { foreach ($l in Get-Content (Join-Path $Map 'sa_ids_replaced.txt')) { if ($l.Trim()) { $ids[[int]$l.Trim()] = 1 } } }
$gtadat = Join-Path $Out 'data\gta.dat'
$removed = 0
foreach ($l in Get-Content $gtadat) {
    if ($l -match '^\s*IDE\s+(.+?)\s*$') {
        $p = Join-Path $Out $Matches[1]
        if (-not (Test-Path $p)) { continue }
        $sec = ''; $outLines = New-Object System.Collections.Generic.List[string]
        foreach ($x in Get-Content $p) {
            $t = ($x -split '#')[0].Trim(); $lo = $t.ToLower()
            if ($lo -in 'objs','tobj','anim','cars','peds','weap','hier','txdp','path','2dfx','tanm') { $sec = $lo }
            elseif ($lo -eq 'end') { $sec = '' }
            elseif ($sec -in 'objs','tobj','anim','2dfx' -and $t -match '^(\d+)\s*,') {
                if ($ids.ContainsKey([int]$Matches[1])) {
                    $removed++
                    if ($sec -ne '2dfx') { [void]$hide.Add(($t -split '\s*,\s*')[1]) }
                    continue
                }
                if ($sec -ne '2dfx') { [void]$keep.Add(($t -split '\s*,\s*')[1]) }
            }
            $outLines.Add($x)
        }
        [IO.File]::WriteAllLines($p, $outLines, [Text.Encoding]::ASCII)
    }
}
Say "freed $removed SA model IDs for Liberty City"
foreach ($k in $keep) { [void]$hide.Remove($k) }
if ($Mode -eq 'full') { foreach ($x in Get-Content (Join-Path $Map 'lc.ide')) { if ($x -match '^\s*\d+\s*,\s*([^,\s]+)') { [void]$hide.Remove($Matches[1]) } } }
$b1 = Block-Ipl (Join-Path $Out 'models\gta3.img'); $b2 = Block-Ipl (Join-Path $Out 'models\gta_int.img')
Say "blocked $b1 + $b2 SA map streaming files, hid $script:hidden freed SA model files"

# 5. Split lc.ipl into files of at most 4000 objects. GTA's text IPL loader keeps each file's objects in a fixed
#    array of 4096; more overwrites the game data behind it (crash 0x5BA12B after minimize/alt-tab).
#    An object and its LOD always stay in the same file (LOD numbers are per file). Mirror: tools/splitipl.py
function Split-Ipl($src, $dstDir, $max) {
    $inst = New-Object System.Collections.Generic.List[object]; $inSec = $false
    foreach ($l in [IO.File]::ReadAllLines($src)) {
        $t = $l.Trim()
        if ($t -ieq 'inst') { $inSec = $true; continue }
        if ($t -ieq 'end') { $inSec = $false; continue }
        if ($inSec -and $t -match '^\d') { $inst.Add([string[]]($t -split '\s*,\s*')) }
    }
    $n = $inst.Count; $par = New-Object int[] $n
    for ($i = 0; $i -lt $n; $i++) { $par[$i] = $i }
    $root = { param($x) while ($par[$x] -ne $x) { $par[$x] = $par[$par[$x]]; $x = $par[$x] }; $x }
    for ($i = 0; $i -lt $n; $i++) {
        $lod = [int]$inst[$i][10]
        if ($lod -ge 0) { $a = & $root $i; $b = & $root $lod; if ($a -ne $b) { $par[$a] = $b } }
    }
    $groups = New-Object 'System.Collections.Generic.Dictionary[int,System.Collections.Generic.List[int]]'
    $order = New-Object System.Collections.Generic.List[int]
    for ($i = 0; $i -lt $n; $i++) {
        $r = & $root $i
        if (-not $groups.ContainsKey($r)) { $groups[$r] = New-Object System.Collections.Generic.List[int]; $order.Add($r) }
        $groups[$r].Add($i)
    }
    $files = New-Object System.Collections.Generic.List[object]; $cur = New-Object System.Collections.Generic.List[int]
    foreach ($r in $order) {
        $g = $groups[$r]
        if ($cur.Count -gt 0 -and $cur.Count + $g.Count -gt $max) { $files.Add($cur); $cur = New-Object System.Collections.Generic.List[int] }
        $cur.AddRange($g)
    }
    if ($cur.Count -gt 0) { $files.Add($cur) }
    Get-ChildItem $dstDir -Filter 'lc*.ipl' -ErrorAction SilentlyContinue | Remove-Item -Force
    $k = 0
    foreach ($f in $files) {
        $k++; $f.Sort(); $loc = New-Object 'System.Collections.Generic.Dictionary[int,int]'
        for ($j = 0; $j -lt $f.Count; $j++) { $loc[$f[$j]] = $j }
        $txt = New-Object System.Collections.Generic.List[string]
        $txt.Add('# Portland RP - Liberty City (split by PortlandGame.ps1)'); $txt.Add('inst')
        foreach ($o in $f) {
            $p = [string[]]$inst[$o].Clone(); $lod = [int]$p[10]
            if ($lod -ge 0) { $p[10] = [string]$loc[$lod] } else { $p[10] = '-1' }
            $txt.Add([string]::Join(', ', $p))
        }
        $txt.Add('end')
        [IO.File]::WriteAllLines((Join-Path $dstDir "lc_$k.ipl"), $txt, [Text.Encoding]::ASCII)
        Say "lc_$k.ipl: $($f.Count) objects"
    }
    return $k
}
$iplDir = Join-Path $Out 'data\maps\portland'
New-Item -ItemType Directory -Force -Path $iplDir | Out-Null
$nIpl = 0; if ($Mode -eq 'full') { $nIpl = Split-Ipl (Join-Path $Map 'lc.ipl') $iplDir 4000 }

# 6. New gta.dat: SA model lists kept, SA map placements removed, Liberty City added
$lines = Get-Content $gtadat; $new = New-Object System.Collections.Generic.List[string]
$lastIde = -1; $imgDone = $false
foreach ($l in $lines) {
    $t = $l.Trim().ToUpper()
    if ($t.StartsWith('IPL ') -and -not ($t.EndsWith('MAP.ZON') -or $t.EndsWith('INFO.ZON') -or $t.StartsWith('IPL DATA\MAPS\INTERIOR\') -or $t.EndsWith('OCCLUINT.IPL'))) { continue }
    $new.Add($l)
    if ($t.StartsWith('IMG ') -and -not $imgDone) { $new.Add('IMG MODELS\PORTLAND\LC.IMG'); $imgDone = $true }
    if ($t.StartsWith('IDE ')) { $lastIde = $new.Count - 1 }
}
if (-not $imgDone) { $new.Insert(0, 'IMG MODELS\PORTLAND\LC.IMG') ; $lastIde++ }
if ($Mode -eq 'full') { $new.Insert($lastIde + 1, 'IDE DATA\MAPS\PORTLAND\LC.IDE'); for ($k = 1; $k -le $nIpl; $k++) { $new.Add("IPL DATA\MAPS\PORTLAND\LC_$k.IPL") } }
else { $new.Remove('IMG MODELS\PORTLAND\LC.IMG') | Out-Null }
[IO.File]::WriteAllLines($gtadat, $new, [Text.Encoding]::ASCII)

# 7. Liberty City files
New-Item -ItemType Directory -Force -Path (Join-Path $Out 'models\portland'), (Join-Path $Out 'data\maps\portland') | Out-Null
Copy-Item (Join-Path $Map 'lc.img') (Join-Path $Out 'models\portland\lc.img') -Force
# 7b. Map fixes on top of lc.img (lc_patch.bin, optional): hill models moved back onto their collision,
#     tyre-track decal erased, filler ground model appended. Each change is checked before it is written.
$patch = Join-Path $Map 'lc_patch.bin'
if (Test-Path $patch) {
    $pb = [IO.File]::ReadAllBytes($patch)
    if ([Text.Encoding]::ASCII.GetString($pb, 0, 4) -ne 'LCP2') { throw 'lc_patch.bin: unknown format' }
    $cnt = [BitConverter]::ToUInt32($pb, 4); $p = 8; $done = 0
    $fs = [IO.File]::Open((Join-Path $Out 'models\portland\lc.img'), 'Open', 'ReadWrite')
    try {
        for ($i = 0; $i -lt $cnt; $i++) {
            $off = [BitConverter]::ToInt64($pb, $p); $len = [int][BitConverter]::ToUInt32($pb, $p + 8); $kind = $pb[$p + 12]; $p += 13
            if ($kind -eq 0) {
                $cur = New-Object byte[] $len; $fs.Position = $off; [void]$fs.Read($cur, 0, $len)
                $isOld = $true; $isNew = $true
                for ($j = 0; $j -lt $len; $j++) {
                    if ($cur[$j] -ne $pb[$p + $j]) { $isOld = $false }
                    if ($cur[$j] -ne $pb[$p + $len + $j]) { $isNew = $false }
                    if (-not $isOld -and -not $isNew) { break }
                }
                if ($isOld) { $fs.Position = $off; $fs.Write($pb, $p + $len, $len); $done++ }
                elseif (-not $isNew) { throw "lc_patch.bin: lc.img does not match at offset $off" }
                $p += 2 * $len
            } else {
                if ($fs.Length -eq $off) { $fs.Position = $off; $fs.Write($pb, $p, $len); $done++ }
                elseif ($fs.Length -lt $off) { throw "lc_patch.bin: lc.img too short for offset $off" }
                $p += $len
            }
        }
    } finally { $fs.Close() }
    Say "applied $done of $cnt map fixes"
}
Copy-Item (Join-Path $Map 'lc.ide') (Join-Path $Out 'data\maps\portland\lc.ide') -Force
Copy-Item (Join-Path $Map 'water.dat') (Join-Path $Out 'data\water.dat') -Force
Set-Content (Join-Path $Out 'portland_game.txt') "Portland RP game folder. Built from: $Gta" -Encoding ASCII
Say 'done'
