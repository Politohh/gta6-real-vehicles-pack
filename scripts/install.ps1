param(
    [string]$LauncherDir,   # Darner, LarpMoreBetter or Vodka folder; asked for when left out
    [string]$GameDir        # folder containing levels.rpf; asked for when left out
)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'common.ps1')
$RepoSlug = 'Politohh/gta6-real-vehicles-pack'
$BaseUrl  = "https://github.com/$RepoSlug/releases/latest/download"

Write-Host '======================================================' -ForegroundColor Cyan
Write-Host '  GTA VI Real Vehicles Pack (157 Vehicles) Installer'  -ForegroundColor Cyan
Write-Host '======================================================' -ForegroundColor Cyan
Write-Host ''

Assert-GameClosed

$launcher = Select-Launcher $LauncherDir
Write-Host "Installing for $($launcher.Name): $($launcher.Dir)" -ForegroundColor Green
$game = Select-GameDir $GameDir $launcher

$expectedLevelsSize = 76155065056L
$actualLevelsSize   = (Get-Item -LiteralPath "$game\levels.rpf").Length
if ($actualLevelsSize -ne $expectedLevelsSize) {
    Write-Host "WARNING: Your levels.rpf size ($actualLevelsSize bytes) does not match clean GTA VI 1.0.2.1 ($expectedLevelsSize bytes)." -ForegroundColor Red
    Write-Host 'OpenSix Lite may refuse to mount the overlay on a different game build or modified levels.rpf.' -ForegroundColor DarkYellow
}

$tmp = Join-Path (Split-Path -Parent $PSScriptRoot) 'temp-download'
New-Item -ItemType Directory -Force -Path $tmp | Out-Null

function Get-ReleaseFile([string]$Name) {
    $dst = Join-Path $tmp $Name
    Write-Host "Downloading $Name..." -ForegroundColor Yellow
    & curl.exe -L --fail --retry 3 --progress-bar -o $dst "$BaseUrl/$Name"
    if ($LASTEXITCODE -ne 0) { throw "Failed to download $Name (curl exit $LASTEXITCODE)" }
    return $dst
}

function Confirm-Sha256([string]$Path, [string]$Expected) {
    $actual = (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash.ToUpper()
    if ($actual -ne $Expected.ToUpper()) {
        throw "Checksum mismatch on $(Split-Path -Leaf $Path): expected $Expected, got $actual"
    }
}

$sumsPath = Get-ReleaseFile 'SHA256SUMS.txt'
$sums = @{}
foreach ($line in Get-Content -LiteralPath $sumsPath) {
    if ($line -match '^([0-9A-Fa-f]{64})\s+(.+)$') {
        $sums[$Matches[2].Trim()] = $Matches[1].ToUpper()
    }
}

# A pack that was toggled off is switched back on rather than installed twice.
$modsDir = Join-Path $game 'mods'
$modsOff = Join-Path $game 'mods.real-vehicles-off'
if ((Test-Path -LiteralPath $modsOff) -and !(Test-Path -LiteralPath $modsDir)) {
    Rename-Item -LiteralPath $modsOff -NewName 'mods'
}
$levelsOut = Join-Path $modsDir 'levels.o6tail'

# Reuse the big overlay if it is already installed (new LMB version, or switching launchers).
$haveLevels = $false
if (Test-Path -LiteralPath $levelsOut) {
    Write-Host 'Checking the levels.o6tail that is already installed...' -ForegroundColor Yellow
    $haveLevels = (Get-FileHash -LiteralPath $levelsOut -Algorithm SHA256).Hash -eq $sums['levels.o6tail']
}
if ($haveLevels) {
    Write-Host 'levels.o6tail is already installed and intact; skipping the 3.6 GB download.' -ForegroundColor Green
} else {
    $p1 = Get-ReleaseFile 'levels.o6tail.part1'
    Confirm-Sha256 $p1 $sums['levels.o6tail.part1']

    $p2 = Get-ReleaseFile 'levels.o6tail.part2'
    Confirm-Sha256 $p2 $sums['levels.o6tail.part2']
}

$zip  = Get-ReleaseFile 'pack-extras.zip'
Confirm-Sha256 $zip $sums['pack-extras.zip']

# Back up Vodka's own loader and vehicle list (LMB and Darner get a file of their own, nothing is overwritten).
if ($launcher.Type -eq 'Vodka') {
    $stamp  = Get-Date -Format 'yyyyMMdd-HHmmss'
    $backup = Join-Path $game "mods-backup-$stamp"
    $backedUp = $false
    foreach ($rel in @('xinput1_4.dll', 'mods\Kerosene\vehicles_captured.txt')) {
        $src = Join-Path $launcher.Dir $rel
        if (Test-Path -LiteralPath $src) {
            # Reinstalling: the file is already this pack's, so the earlier backup is the one to keep.
            if ((Get-FileHash -LiteralPath $src -Algorithm SHA256).Hash -eq $sums["vodka/$($rel.Replace('\','/'))"]) { continue }
            $dst = Join-Path $backup $rel
            New-Item -ItemType Directory -Force -Path (Split-Path -Parent $dst) | Out-Null
            Copy-Item -LiteralPath $src -Destination $dst -Force
            $backedUp = $true
        }
    }
    if ($backedUp) {
        Write-Host "Backed up previous loader/vehicle list to: $backup" -ForegroundColor Gray
    }
}

# Reassemble levels.o6tail directly into game\mods\levels.o6tail
New-Item -ItemType Directory -Force -Path $modsDir | Out-Null
if (!$haveLevels) {
    Write-Host 'Reassembling levels.o6tail (~3.58 GB)...' -ForegroundColor Yellow
    $outStream = [IO.File]::Create($levelsOut)
    try {
        foreach ($part in @($p1, $p2)) {
            $inStream = [IO.File]::OpenRead($part)
            try { $inStream.CopyTo($outStream, 4 * 1024 * 1024) } finally { $inStream.Dispose() }
        }
    } finally {
        $outStream.Dispose()
    }
    Write-Host 'Verifying reassembled levels.o6tail SHA-256...' -ForegroundColor Yellow
    Confirm-Sha256 $levelsOut $sums['levels.o6tail']
}

# Extract pack-extras.zip
$extractDir = Join-Path $tmp 'extras'
if (Test-Path -LiteralPath $extractDir) { Remove-Item -LiteralPath $extractDir -Recurse -Force }
Expand-Archive -LiteralPath $zip -DestinationPath $extractDir -Force

foreach ($rel in @('mods\packs.o6tail','mods\levels.o6meta','mods\packs.o6meta','mods\opensix-lite.txt','mods\e60.engine')) {
    $src = Join-Path $extractDir $rel
    $dst = Join-Path $game $rel
    New-Item -ItemType Directory -Force -Path (Split-Path -Parent $dst) | Out-Null
    Copy-Item -LiteralPath $src -Destination $dst -Force
    Confirm-Sha256 $dst $sums[$rel.Replace('\','/')]
}

# Sync base-archive LastWriteTime (offset 0x10) in .o6meta to this machine's levels.rpf / packs.rpf
foreach ($name in @('levels', 'packs')) {
    $rpfPath  = Join-Path $game "$name.rpf"
    $metaPath = Join-Path $modsDir "$name.o6meta"
    $ft       = (Get-Item -LiteralPath $rpfPath).LastWriteTimeUtc.ToFileTimeUtc()
    $bytes    = [IO.File]::ReadAllBytes($metaPath)
    [Array]::Copy([BitConverter]::GetBytes([int64]$ft), 0, $bytes, 16, 8)
    [IO.File]::WriteAllBytes($metaPath, $bytes)
}
Write-Host 'Synced overlay metadata timestamps to your local levels.rpf / packs.rpf.' -ForegroundColor Green

# Install the OpenSix Lite loader: next to vodka.exe for Vodka, as a normal mod in mods\ for LMB and Darner.
New-Item -ItemType Directory -Force -Path (Split-Path -Parent $launcher.LoaderPath) | Out-Null
Copy-Item -LiteralPath (Join-Path $extractDir 'vodka\xinput1_4.dll') -Destination $launcher.LoaderPath -Force
Confirm-Sha256 $launcher.LoaderPath $sums['vodka/xinput1_4.dll']
if ($launcher.Type -ne 'Vodka') {
    # Switched off earlier (LMB's Mods tab, or toggle.bat on Darner): the copy just installed replaces it.
    $disabled = "$($launcher.LoaderPath).disabled"
    if (Test-Path -LiteralPath $disabled) { Remove-Item -LiteralPath $disabled -Force }
    # The loader can't read LMB's or Darner's own settings. It looks for the game path in this file instead.
    [IO.File]::WriteAllText((Join-Path $launcher.Dir $GameDirFile[$launcher.Type]), $game, (New-Object Text.UTF8Encoding $false))
}
Write-Host "Installed the OpenSix Lite loader: $($launcher.LoaderPath)" -ForegroundColor Green

$srcAlias = Join-Path $extractDir 'vodka\mods\Kerosene\vehicles_captured.txt'
$keroseneFound = $false
foreach ($dir in $launcher.KeroseneDirs) {
    if (!(Test-Path -LiteralPath $dir)) { continue }
    $dstAlias = Join-Path $dir $KeroseneList
    $original = "$dstAlias.before-real-vehicles"
    if ($launcher.Type -ne 'Vodka' -and (Test-Path -LiteralPath $dstAlias) -and !(Test-Path -LiteralPath $original) -and
        (Get-FileHash -LiteralPath $dstAlias -Algorithm SHA256).Hash -ne $sums['vodka/mods/Kerosene/vehicles_captured.txt']) {
        Copy-Item -LiteralPath $dstAlias -Destination $original
    }
    Copy-Item -LiteralPath $srcAlias -Destination $dstAlias -Force
    Confirm-Sha256 $dstAlias $sums['vodka/mods/Kerosene/vehicles_captured.txt']
    if (Test-Path -LiteralPath "$dstAlias.real-vehicles-off") { Remove-Item -LiteralPath "$dstAlias.real-vehicles-off" -Force }   # left by toggle.bat
    $keroseneFound = $true
    Write-Host 'Installed 157-vehicle Kerosene spawn list.' -ForegroundColor Green
}
if (!$keroseneFound) {
    Write-Host 'Note: Kerosene folder not found; skipped vehicles_captured.txt (all 157 cars still work in traffic/spawns).' -ForegroundColor DarkYellow
}

# Clean up temp downloads
Remove-Item -LiteralPath $tmp -Recurse -Force

Write-Host ''
Write-Host 'SUCCESS! All 157 real-world vehicles are installed and verified.' -ForegroundColor Green
$hdSetting = if ($launcher.Type -eq 'Darner') { 'High-detail vehicles' } else { 'Vehicle HD Count' }
Write-Host "Tip: In $($launcher.Name)'s graphics settings, set $hdSetting to 8-16 so nearby cars stay in full HD." -ForegroundColor Cyan
Write-Host "You can now launch GTA VI through $($launcher.Name)." -ForegroundColor Green
if ($launcher.Type -eq 'LMB') {
    Write-Host "To check that it loaded, look for 'Lite: active' in $(Join-Path $launcher.Dir 'logs\opensix-mods.log')" -ForegroundColor Cyan
} elseif ($launcher.Type -eq 'Darner') {
    Write-Host "To check that it loaded, look for 'Lite: active' in opensix-mods.log, in $($launcher.Dir) or its native folder" -ForegroundColor Cyan
}
