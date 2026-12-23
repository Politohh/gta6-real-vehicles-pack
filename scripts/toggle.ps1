$ErrorActionPreference = 'Stop'

if (Get-Process -Name 'vodka','game_scarlett_master','larp','victory-suspect','victory-suspect-znver5' -ErrorAction SilentlyContinue) {
    throw 'GTA VI is currently running. Close the game first before toggling the mod.'
}

$defaultGame = 'C:\Games\Grand Theft Auto VI\game'
$inputPath = if (Test-Path -LiteralPath "$defaultGame\levels.rpf") {
    Read-Host "GTA VI 'game' folder [Press Enter for $defaultGame]"
} else {
    Read-Host "Enter path to your GTA VI 'game' folder"
}
$game = if ([string]::IsNullOrWhiteSpace($inputPath)) { $defaultGame } else { $inputPath.Trim().Trim('"') }
if (Test-Path -LiteralPath (Join-Path $game '.real-vehicles-suspect.json')) {
    throw 'This game folder has a SUSPECT pack. Use suspect.bat to manage or remove it first.'
}

$vodka = $null
foreach ($candidate in @((Join-Path $env:LOCALAPPDATA 'VODKA'), (Join-Path $game 'vodka'))) {
    if ($candidate -and (Test-Path -LiteralPath (Join-Path $candidate 'vodka.exe'))) {
        $vodka = $candidate
        break
    }
}

$modsOn   = Join-Path $game 'mods'
$modsOff  = Join-Path $game 'mods.real-vehicles-off'
$aliasOn  = if ($vodka) { Join-Path $vodka 'mods\Kerosene\vehicles_captured.txt' } else { $null }
$aliasOff = if ($vodka) { Join-Path $vodka 'mods\Kerosene\vehicles_captured.txt.real-vehicles-off' } else { $null }

if (Test-Path -LiteralPath $modsOn) {
    Rename-Item -LiteralPath $modsOn -NewName 'mods.real-vehicles-off'
    if ($aliasOn -and (Test-Path -LiteralPath $aliasOn)) { Rename-Item -LiteralPath $aliasOn -NewName 'vehicles_captured.txt.real-vehicles-off' }
    Write-Host '157-vehicle pack is now OFF (stock GTA VI vehicles restored).' -ForegroundColor Yellow
} elseif (Test-Path -LiteralPath $modsOff) {
    Rename-Item -LiteralPath $modsOff -NewName 'mods'
    if ($aliasOff -and (Test-Path -LiteralPath $aliasOff)) { Rename-Item -LiteralPath $aliasOff -NewName 'vehicles_captured.txt' }
    Write-Host '157-vehicle pack is now ON.' -ForegroundColor Green
} else {
    throw "Neither $modsOn nor $modsOff was found."
}
