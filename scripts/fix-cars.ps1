# Repairs the cars themselves, in game\mods\levels.o6tail (the car models) and game\mods\packs.o6tail (their setups):
#   - damage: panels no longer stretch when a car is hit (all cars)
#   - chrome and trim: no more stripes across bumpers, grilles, mirrors and interiors (all cars)
#   - rear lamps: one even red light instead of single dots (all cars)
#   - headlights: clear glass without ribs, bubbles or haze (all cars)
#   - paint: panels no longer flip between paint and mirror with the camera angle (155 cars)
#   - hoods and trunks: the whole lid moves, with its lamps, badges, wing and glass, and the body stays (about 100 cars)
#   - number plates: they move with what they are mounted on, and no longer sink into the panel
#   - parts the game skipped because their triangle format was marked wrong, such as the Camaro's rear deck (45 models)
#   - Tesla Model S: glossy black roof with a closed frame round the glass, no roll cage, trunk trim and plate on the trunk
#   - Camaro: a louvred vent on each side of the hood, nothing sticking through it, and one plate instead of two
#   - ride height: cars and SUVs no longer turn up lifted or on oversized wheels. Trucks still can
#   - paint: the one finish that turned some cars into a mirror is now as glossy as the others
# New files are made and checked first; the old ones are kept as *.original. -Undo puts them back.
param(
    [string]$LauncherDir,
    [string]$GameDir,
    [switch]$Undo
)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'common.ps1')
Assert-GameClosed

$launcher = Select-Launcher $LauncherDir
$game     = Select-GameDir $GameDir $launcher
$mods     = Join-Path $game 'mods'

$parts = @(
    @{ Name = 'levels'; Edits = @('edits-1.bin', 'edits-2.bin', 'edits-3.bin'); Size = 3581246160
       Original = '1f2ee2c5028f9fb1d64744accc9848d760e529ba1558183e68c0bcf997068af9'
       Fixed    = '7a6c27c176961fe422f433981866c76dac013fef9acbdd5aee8bd916213c4049'
       Partly   = @('0f0e268b945481c28832a8fcf6e803656fb232cc537220570458d679058f1b9d')   # the first fix, for the Chargers alone
       Earlier  = @('095064e7e0b12ef6448c4155bafa4c43b7157c22fce1a0d4d073b6f18b20909f', '8c8691a717a4ac1ffcd6f6ee873a2eb3810b5ca6fac4de69fa0407ca57f1711d', 'ad01021356b1580385ad2c0f7c82e404088b4806046ef16a8352ff2061852cc7', '09d6ece7091e86daf7e14370008fa1021e618155535e277d72f1e97396960bbe', '19b78faa5f9c9b85eed25935bbfb57265d09707d762ddca70a432dd169fe0b48') },
    @{ Name = 'packs'; Edits = @('edits-packs.bin'); Size = 131091424
       Original = 'eb56a26b3849cd4423c67b0054c39cbd4fef26e585361542dfadf9c51218a988'
       Fixed    = 'a3ba9a3153f1c37c7ecd0f8572c4d5027c886a6e901833820a4db2fc2a5cb3ea'
       Partly   = @(); Earlier = @() }
)
foreach ($p in $parts) {
    $p.Tail = Join-Path $mods "$($p.Name).o6tail"; $p.Meta = Join-Path $mods "$($p.Name).o6meta"
    $p.Backup = "$($p.Tail).original"; $p.New = "$($p.Tail).new"
}

function Get-Hash([string]$Path) { return (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash.ToLowerInvariant() }
# An .o6meta holds the SHA-256 of its .o6tail at byte 40. OpenSix Lite turns the whole pack off when it doesn't match.
function Set-MetaHash($Part, [string]$Hex) {
    $bytes = [IO.File]::ReadAllBytes($Part.Meta)
    if ($bytes.Length -ne 168) { throw "$($Part.Name).o6meta is from another version of the pack." }
    for ($i = 0; $i -lt 32; $i++) { $bytes[40 + $i] = [Convert]::ToByte($Hex.Substring(2 * $i, 2), 16) }
    [IO.File]::WriteAllBytes($Part.Meta, $bytes)
}
function Remove-New { foreach ($p in $parts) { foreach ($f in @($p.New, "$($p.New).edits")) { if (Test-Path -LiteralPath $f) { Remove-Item -LiteralPath $f -Force } } } }
function Remove-OldTools {
    # The tool that switched cars back to the game's own, and the earlier fix for the Chargers alone
    $root = Split-Path $PSScriptRoot
    foreach ($rel in @('switch-cars.bat', 'scripts\cars.ps1', 'scripts\cars.tsv', 'fix-charger-damage.bat', 'undo-charger-fix.bat', 'scripts\damage-fix.ps1', 'scripts\damage-fix', 'scripts\car-fix\edits.bin')) {
        $old = Join-Path $root $rel
        if (Test-Path -LiteralPath $old) { Remove-Item -LiteralPath $old -Recurse -Force -ErrorAction SilentlyContinue }
    }
}

foreach ($p in $parts) {
    # An earlier run that was cut off between the two renames
    if (!(Test-Path -LiteralPath $p.Tail) -and (Test-Path -LiteralPath $p.Backup)) { Move-Item -LiteralPath $p.Backup -Destination $p.Tail }
    if (!(Test-Path -LiteralPath $p.Tail) -or !(Test-Path -LiteralPath $p.Meta)) { throw "The pack isn't installed: $($p.Tail) not found. Run install.bat first." }
    if ((Get-Item -LiteralPath $p.Meta).Length -ne 168) { throw "$($p.Name).o6meta is from another version of the pack. Nothing was changed." }
}
Remove-New

Write-Host 'Checking the installed cars (3.7 GB)...' -ForegroundColor Yellow
foreach ($p in $parts) { $p.Now = Get-Hash $p.Tail }

if ($Undo) {
    $todo = @($parts | Where-Object { $_.Now -ne $_.Original })
    foreach ($p in $todo) {
        if (!(Test-Path -LiteralPath $p.Backup)) { throw "The kept original ($($p.Backup)) is gone. Nothing was changed. Run install.bat to get the original cars back." }
        $p.Old = Get-Hash $p.Backup
        if ($p.Old -ne $p.Original -and $p.Old -notin $p.Partly) { throw "The kept original ($($p.Backup)) is damaged. Nothing was changed. Run install.bat to get the original cars back." }
    }
    foreach ($p in $todo) { Move-Item -LiteralPath $p.Backup -Destination $p.Tail -Force; Set-MetaHash $p $p.Old }
    foreach ($p in $parts) { if ($p -notin $todo) { Set-MetaHash $p $p.Original } }
    if ($todo.Count) { Write-Host 'The original cars are back.' -ForegroundColor Green } else { Write-Host 'The cars are already the original ones.' -ForegroundColor Green }
    return
}

$todo = @($parts | Where-Object { $_.Now -ne $_.Fixed })
if (!$todo.Count) { foreach ($p in $parts) { Set-MetaHash $p $p.Fixed }; Remove-OldTools; Write-Host 'The cars are already fixed.' -ForegroundColor Green; return }
foreach ($p in $todo) {
    if ($p.Now -eq $p.Original -or $p.Now -in $p.Partly) { $p.Source = $p.Tail; $p.Base = $p.Now }
    elseif ($p.Now -in $p.Earlier) {
        # an earlier version of this fix: start again from the original it kept
        if (!(Test-Path -LiteralPath $p.Backup)) { throw "The kept original ($($p.Backup)) is gone. Nothing was changed. Run install.bat, then this again." }
        $p.Base = Get-Hash $p.Backup; $p.Source = $p.Backup
        if ($p.Base -ne $p.Original -and $p.Base -notin $p.Partly) { throw "The kept original ($($p.Backup)) is damaged. Nothing was changed. Run install.bat, then this again." }
    }
    else { throw "$($p.Name).o6tail is from another version of the pack, or damaged. Nothing was changed." }
}

# Cars that were set to the game's own with the old switch tool come back first
$list = Join-Path $mods 'opensix-lite.txt'
$switcher = Join-Path $PSScriptRoot 'cars.ps1'
if ((Test-Path -LiteralPath $switcher) -and (Select-String -LiteralPath $list -Pattern '^#stock ' -Quiet)) { & $switcher -LauncherDir $launcher.Dir -GameDir $game -AllReal }

$need = 200MB; foreach ($p in $todo) { $need += $p.Size }
$free = ([IO.DriveInfo]::new([IO.Path]::GetPathRoot($mods))).AvailableFreeSpace
if ($free -lt $need) { throw ('Not enough room on that drive: {0:N1} GB is needed, {1:N1} GB is free. Nothing was changed.' -f ($need / 1GB), ($free / 1GB)) }

try {
    foreach ($p in $todo) {
        $time = (Get-Item -LiteralPath $p.Source).LastWriteTimeUtc
        Write-Host "Making a copy of $($p.Name).o6tail to work on..." -ForegroundColor Yellow
        Copy-Item -LiteralPath $p.Source -Destination $p.New
        Write-Host 'Repairing the cars. This can take 5 to 10 minutes...' -ForegroundColor Yellow
        $edits = "$($p.New).edits"
        $out = [IO.File]::Create($edits)
        try { foreach ($e in $p.Edits) { $in = [IO.File]::OpenRead((Join-Path $PSScriptRoot "car-fix\$e")); try { $in.CopyTo($out) } finally { $in.Dispose() } } } finally { $out.Dispose() }
        & (Join-Path $PSScriptRoot 'car-fix\carfix.exe') $p.New $edits
        $code = $LASTEXITCODE; Remove-Item -LiteralPath $edits -Force
        if ($code) { throw 'a part could not be repaired.' }
        Write-Host 'Checking the result...' -ForegroundColor Yellow
        if ((Get-Hash $p.New) -ne $p.Fixed) { throw 'the result is not what was expected.' }
        (Get-Item -LiteralPath $p.New).LastWriteTimeUtc = $time
    }
} catch {
    Remove-New
    throw "Nothing was changed: $($_.Exception.Message)"
}
try {
    foreach ($p in $todo) {
        if ($p.Source -eq $p.Backup) { Remove-Item -LiteralPath $p.Tail -Force }          # the earlier fixed version; its original stays the backup
        else {
            if (Test-Path -LiteralPath $p.Backup) { Remove-Item -LiteralPath $p.Backup -Force }   # the installed one was checked above and is as good
            Move-Item -LiteralPath $p.Tail -Destination $p.Backup
        }
        $p.Moved = $true
        Move-Item -LiteralPath $p.New -Destination $p.Tail
        Set-MetaHash $p $p.Fixed
    }
} catch {
    $why = $_.Exception.Message
    foreach ($p in $todo) {
        if (!$p.Moved -or !(Test-Path -LiteralPath $p.Backup)) { continue }
        if (Test-Path -LiteralPath $p.Tail) { Remove-Item -LiteralPath $p.Tail -Force }
        Move-Item -LiteralPath $p.Backup -Destination $p.Tail; Set-MetaHash $p $p.Base
    }
    Remove-New
    throw "The original cars were put back: $why"
}
foreach ($p in $parts) { if ($p -notin $todo) { Set-MetaHash $p $p.Fixed } }
Remove-OldTools
Write-Host ''
Write-Host 'The cars are fixed. Start the game and spawn a fresh car to see it.' -ForegroundColor Green
Write-Host "undo-car-fix.bat puts the original cars back. They are kept in $mods as *.original (3.7 GB)."
