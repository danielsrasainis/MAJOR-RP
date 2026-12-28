# Portland RP - saliek jauno instalētāju uz Danex datora.
# Karte ir tikai šeit un nekur netiek sūtīta. Portland RP mape tiek tikai lasīta (izņemot mazo atzīmi portland_dev.txt).
param(
    [string]$Root = '',        # D:\Games\Portland RP
    [string]$Downloads = '',
    [string]$OutDir = '',
    [string]$Maker = ''
)
$ErrorActionPreference = 'Stop'
$here = Split-Path -Parent $MyInvocation.MyCommand.Path
function Step($t) { Write-Host ''; Write-Host $t -ForegroundColor Yellow }
function Info($t) { Write-Host "  $t" }
$temp = Join-Path ([IO.Path]::GetTempPath()) ('PortlandRP_maker_' + $PID)

try {
    # 1. Mape ar jaunāko karti
    Step '1/4  Meklēju tavu Portland RP mapi...'
    $places = @($Root, 'D:\Games\Portland RP')
    foreach ($key in 'HKLM:\SOFTWARE\WOW6432Node\MAJOR RP All\Common', 'HKLM:\SOFTWARE\MAJOR RP All\Common') {
        $r = Get-ItemProperty $key -ErrorAction SilentlyContinue
        if ($r) { $places += $r.'Portland Work Folder'; if ($r.'GTA:SA Path') { $places += Split-Path -Parent $r.'GTA:SA Path' } }
    }
    $Root = $places | Where-Object { $_ -and (Test-Path (Join-Path $_ 'game\models\gta3_cars.txt')) } | Select-Object -First 1
    if (-not $Root) { throw 'Neatradu mapi ar jaunāko karti (D:\Games\Portland RP).' }
    Info $Root
    $game = Join-Path $Root 'game'; $city = Join-Path $game 'data\maps\portland'
    $map = [ordered]@{   # fails tavā mapē -> vieta instalētajā mapē
        (Join-Path $game 'models\portland\lc.img')     = 'game\models\portland\lc.img'
        (Join-Path $city 'lc.ide')                     = 'map\lc.ide'
        (Join-Path $game 'data\water.dat')             = 'map\water.dat'
        (Join-Path $game 'data\Paths\tracks.dat')      = 'map\tracks.dat'
        (Join-Path $Root 'map\sa_ids_replaced.txt')    = 'map\sa_ids_replaced.txt'
        (Join-Path $Root 'MTA\cgui\images\liberty.png') = 'MTA\cgui\images\liberty.png'
    }
    for ($i = 1; $i -eq 1 -or (Test-Path (Join-Path $city "lc_$i.ipl")); $i++) { $map[(Join-Path $city "lc_$i.ipl")] = "map\lc_$i.ipl" }
    foreach ($f in $map.Keys) { if (-not (Test-Path -LiteralPath $f)) { throw "Trūkst faila: $f" } }
    try { [IO.File]::WriteAllText((Join-Path $Root 'portland_dev.txt'), "Work folder with the newest map. The installer never touches it.`r`n") } catch { }
    Info ('karte: lc.img {0:N0} MB, {1}' -f ((Get-Item (Join-Path $game 'models\portland\lc.img')).Length / 1MB), (Get-Item (Join-Path $city 'lc.ide')).LastWriteTime)

    # 2. Jaunākais klients no GitHub (tīrs, bez taviem iestatījumiem un logiem)
    Step '2/4  Meklēju PortlandRP-win32.zip mapē Downloads...'
    if (-not $Downloads) {
        $Downloads = (Get-ItemProperty 'HKCU:\Software\Microsoft\Windows\CurrentVersion\Explorer\User Shell Folders' -ErrorAction SilentlyContinue).'{374DE290-123F-4565-9164-39C4925E467B}'
        if ($Downloads) { $Downloads = [Environment]::ExpandEnvironmentVariables($Downloads) } else { $Downloads = Join-Path $env:USERPROFILE 'Downloads' }
    }
    $zip = Get-ChildItem $Downloads -Filter 'PortlandRP-win32*.zip' -ErrorAction SilentlyContinue | Sort-Object LastWriteTime -Descending | Select-Object -First 1
    if (-not $zip) { throw "Mapē $Downloads nav PortlandRP-win32.zip. Lejupielādē to vēlreiz no GitHub un palaid šo atkal." }
    Info "$($zip.Name), $($zip.LastWriteTime)"
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    $client = Join-Path $temp 'client'
    [IO.Compression.ZipFile]::ExtractToDirectory($zip.FullName, $client)
    if (-not (Test-Path (Join-Path $client 'Launcher.exe'))) { throw "$($zip.Name) nav klienta zip (tajā nav Launcher.exe)." }
    $a = Join-Path $client 'MTA\core.dll'; $b = Join-Path $Root 'MTA\core.dll'
    if ((Test-Path $a) -and (Test-Path $b) -and (Get-FileHash $a).Hash -ne (Get-FileHash $b).Hash) {
        Write-Host '  UZMANĪBU: šis zip nav tas pats klients, kas tev tagad ir uzlikts. Ja zip ir vecs, aizver šo logu un lejupielādē jauno.' -ForegroundColor Red
        Start-Sleep 6
    }

    # 3. Mašīnas no gta3.img
    Step '3/4  Izņemu tavas mašīnas no gta3.img...'
    $cars = Join-Path $temp 'cars.bin'
    $names = @{}
    foreach ($l in Get-Content (Join-Path $game 'models\gta3_cars.txt') | Select-Object -Skip 1) { $n = $l.Split('|')[0].Trim(); if ($n) { $names[$n.ToLower()] = 1 } }
    $in = [IO.File]::Open((Join-Path $game 'models\gta3.img'), 'Open', 'Read', 'ReadWrite'); $out = [IO.File]::Create($cars); $found = 0
    try {
        $br = New-Object IO.BinaryReader($in)
        if ([Text.Encoding]::ASCII.GetString($br.ReadBytes(4)) -ne 'VER2') { throw 'gta3.img nav pareizs' }
        $dir = $br.ReadBytes([int]$br.ReadUInt32() * 32)
        for ($p = 0; $p -lt $dir.Length; $p += 32) {
            $n = [Text.Encoding]::ASCII.GetString($dir, $p + 8, 24).Split([char]0)[0]
            if (-not $names.ContainsKey($n.ToLower())) { continue }
            $size = [int][BitConverter]::ToUInt16($dir, $p + 4) * 2048
            $in.Position = [long][BitConverter]::ToUInt32($dir, $p) * 2048
            $data = $br.ReadBytes($size)
            if ($data.Length -ne $size) { throw "gta3.img: nevar nolasīt $n" }
            $head = New-Object byte[] 28
            [void][Text.Encoding]::ASCII.GetBytes($n, 0, $n.Length, $head, 0); [BitConverter]::GetBytes([int]$size).CopyTo($head, 24)
            $out.Write($head, 0, 28); $out.Write($data, 0, $size); $found++
        }
    } finally { $in.Close(); $out.Close() }
    if ($found -ne $names.Count) { throw "Atradu tikai $found no $($names.Count) mašīnu failiem." }
    Info "$found faili"

    # 4. Saliek visu vienā .exe
    Step '4/4  Saspiežu visu vienā failā. Tas aizņem dažas minūtes...'
    $list = New-Object System.Collections.Generic.List[string]
    $base = (Resolve-Path $client).Path.TrimEnd('\', '/').Length + 1
    foreach ($f in Get-ChildItem $client -Recurse -File) {
        $rel = $f.FullName.Substring($base).Replace('/', '\')
        if ($rel -match '^(server|tests|development|game|map)\\' -or $rel -match '_d\.dll$|\.pdb$|\.lib$|^tests?.*\.exe$' -or $rel -eq 'MTA\cgui\images\liberty.png') { continue }
        $list.Add("$($f.FullName)|$rel")
    }
    foreach ($f in $map.Keys) { $list.Add("$f|$($map[$f])") }
    $list.Add("$cars|map\cars.bin")
    $listFile = Join-Path $temp 'list.txt'
    [IO.File]::WriteAllLines($listFile, $list, [Text.Encoding]::Unicode)
    if (-not $OutDir) { $OutDir = Join-Path (Split-Path -Parent $Root) 'Portland RP installer' }
    New-Item -ItemType Directory -Force $OutDir | Out-Null
    $exe = Join-Path $OutDir ('PortlandRP_installer_{0:yyyy-MM-dd}.exe' -f (Get-Date))
    if (-not $Maker) { $Maker = Join-Path $here 'Maker.exe' }
    & $Maker (Join-Path $here 'Setup.exe') $exe $listFile
    if ($LASTEXITCODE -ne 0) { throw 'Neizdevās salikt instalētāju (iemesls ir rakstīts augstāk).' }

    Write-Host ''
    Write-Host 'GATAVS!' -ForegroundColor Green
    Info ('{0}  ({1:N0} MB)' -f $exe, ((Get-Item $exe).Length / 1MB))
    if ($env:OS -eq 'Windows_NT') { Start-Process explorer.exe "/select,`"$exe`"" }
}
catch {
    Write-Host ''
    Write-Host 'KĻŪDA:' -ForegroundColor Red
    Write-Host "  $($_.Exception.Message)"
    Write-Host '  Atsūti man šī loga bildi.'
    $global:failed = 1
}
finally {
    if (Test-Path $temp) { Remove-Item -LiteralPath $temp -Recurse -Force -ErrorAction SilentlyContinue }
}
