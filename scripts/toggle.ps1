param(
    [string]$LauncherDir,
    [string]$GameDir
)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'common.ps1')

Assert-GameClosed

$launcher = Select-Launcher $LauncherDir
$game     = Select-GameDir $GameDir $launcher

$modsOn  = Join-Path $game 'mods'
$modsOff = Join-Path $game 'mods.real-vehicles-off'

function Rename-KeroseneList([string]$From, [string]$To) {
    foreach ($dir in $launcher.KeroseneDirs) {
        $src = Join-Path $dir $From
        if ((Test-Path -LiteralPath $src) -and !(Test-Path -LiteralPath (Join-Path $dir $To))) {
            Rename-Item -LiteralPath $src -NewName $To
        }
    }
}

# On Darner, game\mods can hold other mods too, so only this pack's loader is switched.
# Without it the game reads its stock archives.
$loaderOff = "$($launcher.LoaderPath).disabled"
if ($launcher.Type -eq 'Darner' -and (Test-Path -LiteralPath $launcher.LoaderPath)) {
    Move-Item -LiteralPath $launcher.LoaderPath -Destination $loaderOff -Force
    Rename-KeroseneList $KeroseneList "$KeroseneList.real-vehicles-off"
    Write-Host '157-vehicle pack is now OFF (stock GTA VI vehicles restored).' -ForegroundColor Yellow
} elseif ($launcher.Type -eq 'Darner' -and (Test-Path -LiteralPath $loaderOff)) {
    Rename-Item -LiteralPath $loaderOff -NewName $LoaderName
    Rename-KeroseneList "$KeroseneList.real-vehicles-off" $KeroseneList
    Write-Host '157-vehicle pack is now ON.' -ForegroundColor Green
} elseif ($launcher.Type -eq 'Darner' -and (Test-Path -LiteralPath $modsOn)) {
    throw "The pack isn't installed for Darner yet. Run install.bat first."
} elseif ((Test-Path -LiteralPath $modsOn) -and (Test-Path -LiteralPath $modsOff)) {
    throw "Both $modsOn and $modsOff exist. Remove or rename the one you don't want, then try again."
} elseif (Test-Path -LiteralPath $modsOn) {
    Rename-Item -LiteralPath $modsOn -NewName 'mods.real-vehicles-off'
    Rename-KeroseneList $KeroseneList "$KeroseneList.real-vehicles-off"
    Write-Host '157-vehicle pack is now OFF (stock GTA VI vehicles restored).' -ForegroundColor Yellow
} elseif (Test-Path -LiteralPath $modsOff) {
    Rename-Item -LiteralPath $modsOff -NewName 'mods'
    Rename-KeroseneList "$KeroseneList.real-vehicles-off" $KeroseneList
    Write-Host '157-vehicle pack is now ON.' -ForegroundColor Green
} else {
    throw "Neither $modsOn nor $modsOff was found."
}
