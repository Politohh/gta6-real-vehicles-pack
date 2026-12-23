# Windows PowerShell 5.1. Only the launcher's selected engine is a valid target.
[CmdletBinding()]
param([ValidateSet('Install','Toggle','Uninstall','Check')][string]$Action)

$ErrorActionPreference = 'Stop'
. "$PSScriptRoot\payload.ps1"

function Assert-GameClosed {
    if (Get-Process -Name 'victory-suspect','victory-suspect-znver5','game_scarlett_master','vodka','larp' -ErrorAction SilentlyContinue) {
        throw 'Close the game before changing the vehicle pack.'
    }
}

function Assert-PlainPath([string]$Path) {
    if ((Test-Path -LiteralPath $Path) -and ((Get-Item -Force -LiteralPath $Path).Attributes -band [IO.FileAttributes]::ReparsePoint)) {
        throw "Refusing to modify a link: $Path"
    }
}

$base = $env:VICTORY_SUSPECT_HOME
if (!$base) { $base = Join-Path $env:LOCALAPPDATA 'VIctorySuspect' }
if ($base -notmatch '^(?:[a-z]:[\\/]|\\\\)') { throw 'Use an absolute SUSPECT home.' }
$config = Join-Path $base 'launcher\config.json'
if (!(Test-Path -LiteralPath $config -PathType Leaf)) { throw 'Set up the SUSPECT launcher first.' }
$cfg = Get-Content -LiteralPath $config -Raw -Encoding UTF8 | ConvertFrom-Json
$tag = $cfg.selected
if ($tag -isnot [string] -or $tag -notmatch '^v2\.\d+\.\d+([.-][a-z0-9_-]+)*$') {
    throw 'Select an installed SUSPECT 2.x engine in the launcher first.'
}
$engine = Join-Path $base "versions\$tag"
$game = $cfg.game_dir
if (!$game -or $game -notmatch '^(?:[a-z]:[\\/]|\\\\)') { throw 'Select the game folder in SUSPECT first.' }
if (!(Test-Path -LiteralPath "$engine\victory-suspect.exe" -PathType Leaf)) { throw "Engine missing from $engine" }
foreach ($name in 'levels.rpf','packs.rpf','game_scarlett_master.exe') {
    if (!(Test-Path -LiteralPath (Join-Path $game $name) -PathType Leaf)) { throw "Missing $name in $game" }
}

$mods = Join-Path $game 'mods'
$marker = Join-Path $game '.real-vehicles-suspect.json'
$loader = 'xinput1_4.dll'
$overlay = @('levels.o6tail','packs.o6tail','levels.o6meta','packs.o6meta','opensix-lite.txt','e60.engine')
$names = $overlay + $loader
$paths = @{}
foreach ($name in $overlay) { $paths[$name] = Join-Path $mods $name }
$paths[$loader] = Join-Path $engine $loader
$suffix = '.real-vehicles-off'
foreach ($dir in $game,$mods,$engine,$marker) { Assert-PlainPath $dir }
Write-Host "SUSPECT $tag   $engine" -ForegroundColor Cyan
Write-Host "Game folder: $game"
$installed = Test-Path -LiteralPath $marker -PathType Leaf
if ($installed) {
    $record = Get-Content -LiteralPath $marker -Raw -Encoding UTF8 | ConvertFrom-Json
    if ($record.engine -ne $engine) { throw 'Select the original SUSPECT version in the launcher before managing this pack.' }
    $off = Test-Path -LiteralPath ($paths[$loader] + $suffix) -PathType Leaf
    $state = if ($off) { 'OFF' } else { 'ON' }
    Write-Host "Pack installed ($state)."
}
if (!$Action) {
    if ($installed) {
        $choice = Read-Host '[T]oggle or [U]ninstall this pack (Enter cancels)'
        if ($choice -eq 'T') { $Action = 'Toggle' } elseif ($choice -eq 'U') { $Action = 'Uninstall' } else { return }
    } else {
        Write-Host 'Experimental OpenSix Lite loader. Requires SUSPECT Menu (VISE) off.'
        if ((Read-Host 'Install the pack and its third-party loader here? [y/N]') -ne 'y') { return }
        $Action = 'Install'
    }
}
Assert-GameClosed
if (($Action -eq 'Install' -and $installed) -or ($Action -in 'Toggle','Uninstall' -and !$installed)) {
    throw 'The requested action does not match the installation state.'
}
if (!$installed -or ($off -and $Action -eq 'Toggle')) {
    if ($cfg.mod_menu -isnot [bool] -or $cfg.mod_menu) {
        throw 'Turn off SUSPECT Menu in Mods, launch once and close the game before installing or enabling OpenSix.'
    }
    if (Test-Path -LiteralPath $paths[$loader]) {
        throw "Another loader occupies $engine\$loader. Let the launcher park VISE first. Do not overwrite it."
    }
}

if ($installed) {
    # Never use paths supplied by the manifest. Check every file before changing any.
    $fromSuffix = if ($off) { $suffix } else { '' }
    $toSuffix = if ($off) { '' } else { $suffix }
    if (!$off) { [array]::Reverse($names) } # Disable the loader first; enable it last.
    foreach ($name in $names) {
        $source = $paths[$name] + $fromSuffix
        Assert-PlainPath $source
        Confirm-Sha256 $source $record.files.$name
        if ($Action -eq 'Toggle' -and (Test-Path -LiteralPath ($paths[$name] + $toSuffix))) {
            throw "Destination already exists for $name. Nothing was changed."
        }
    }
    if ($Action -eq 'Check') { Write-Host 'Installed files verified.'; return }
    if ($Action -eq 'Uninstall') {
        foreach ($name in $names) { Remove-Item -LiteralPath ($paths[$name] + $fromSuffix) }
        Remove-Item -LiteralPath $marker
        Write-Host 'SUSPECT pack removed. You can now turn SUSPECT Menu back on.'
        return
    }
    $moved = @()
    try {
        foreach ($name in $names) {
            [IO.File]::Move(($paths[$name] + $fromSuffix), ($paths[$name] + $toSuffix))
            $moved = @($name) + $moved
        }
    } catch {
        foreach ($name in $moved) { [IO.File]::Move(($paths[$name] + $toSuffix), ($paths[$name] + $fromSuffix)) }
        throw
    }
    if ($off) { Write-Host 'Pack ON.' } else { Write-Host 'Pack OFF.' }
    return
}

if (Test-Path -LiteralPath (Join-Path $game 'mods.real-vehicles-off')) { throw 'Remove the previous disabled Vodka pack first.' }
foreach ($file in $paths.Values) {
    if ((Test-Path -LiteralPath $file) -or (Test-Path -LiteralPath ($file + $suffix))) {
        throw "File conflict: $file. Nothing was changed."
    }
}
if ((Get-Item -LiteralPath "$game\levels.rpf").Length -ne 76155065056L) {
    Write-Warning 'Unexpected levels.rpf size. OpenSix may not mount on this build.'
}
if ($Action -eq 'Check') { Write-Host 'Paths available. No files downloaded.'; return }

# Stage on the game volume. No part of the pack goes live until verification passes.
$tmp = Join-Path $game ('.suspect-pack-' + [guid]::NewGuid().ToString('N'))
[IO.Directory]::CreateDirectory($tmp) | Out-Null
try {
    $sums = Get-PackPayload $tmp
    $stage = Join-Path $tmp 'extras'
    Expand-Archive -LiteralPath "$tmp\pack-extras.zip" -DestinationPath $stage
    $staged = Join-Path $stage 'mods'
    $srcDll = Join-Path $stage 'vodka\xinput1_4.dll'
    Confirm-Sha256 $srcDll $sums['vodka/xinput1_4.dll']
    Join-PackTail $tmp "$staged\levels.o6tail" $sums
    foreach ($name in $overlay) {
        if ($name -ne 'levels.o6tail') { Confirm-Sha256 "$staged\$name" $sums["mods/$name"] }
    }
    Sync-PackMetadata $game $staged
    $hashes = @{'levels.o6tail' = $sums['levels.o6tail']}
    foreach ($name in $overlay) {
        if ($name -ne 'levels.o6tail') { $hashes[$name] = (Get-FileHash -LiteralPath "$staged\$name").Hash }
    }
    $hashes[$loader] = $sums['vodka/xinput1_4.dll']
    @{engine=$engine; files=$hashes} | ConvertTo-Json | Set-Content -LiteralPath "$tmp\manifest.json" -Encoding UTF8
    Assert-GameClosed
    $current = Get-Content -LiteralPath $config -Raw -Encoding UTF8 | ConvertFrom-Json
    if ($current.selected -ne $tag -or $current.game_dir -ne $game -or $current.mod_menu -ne $false) {
        throw 'Launcher settings changed during download. Try again.'
    }
    Assert-PlainPath $mods
    [IO.Directory]::CreateDirectory($mods) | Out-Null
    $created = @()
    try {
        [IO.File]::Move("$tmp\manifest.json", $marker)
        $created += $marker
        foreach ($name in $overlay) {
            [IO.File]::Move("$staged\$name", $paths[$name])
            $created += $paths[$name]
        }
        [IO.File]::Copy($srcDll, $paths[$loader], $false)
        $created += $paths[$loader]
        Confirm-Sha256 $paths[$loader] $hashes[$loader]
    } catch {
        [array]::Reverse($created)
        foreach ($file in $created) { Remove-Item -LiteralPath $file }
        throw
    }
    Write-Host 'Files installed. Start the selected engine with Play in SUSPECT. Check vehicle replacements in game.'
} finally {
    if ([IO.Path]::GetDirectoryName($tmp) -eq $game.TrimEnd('\','/') -and [IO.Path]::GetFileName($tmp) -match '^\.suspect-pack-[0-9a-f]{32}$') {
        Assert-PlainPath $tmp
        Remove-Item -LiteralPath $tmp -Recurse -Force
    }
}
