$ErrorActionPreference = 'Stop'

if (Get-Process -Name 'vodka','game_scarlett_master','larp','victory-suspect','victory-suspect-znver5' -ErrorAction SilentlyContinue) {
    throw 'GTA VI is currently running. Close the game first before uninstalling.'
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

foreach ($dir in @('mods', 'mods.real-vehicles-off')) {
    $p = Join-Path $game $dir
    if (Test-Path -LiteralPath $p) {
        Remove-Item -LiteralPath $p -Recurse -Force
        Write-Host "Removed $p" -ForegroundColor Yellow
    }
}

$vodka = $null
foreach ($candidate in @((Join-Path $env:LOCALAPPDATA 'VODKA'), (Join-Path $game 'vodka'))) {
    if ($candidate -and (Test-Path -LiteralPath (Join-Path $candidate 'vodka.exe'))) {
        $vodka = $candidate
        break
    }
}

# Restore most recent backup created by install.ps1 if present
$backups = Get-ChildItem -LiteralPath $game -Directory -Filter 'mods-backup-*' -ErrorAction SilentlyContinue | Sort-Object Name -Descending
if ($backups -and $vodka) {
    $latest = $backups[0].FullName
    foreach ($rel in @('xinput1_4.dll', 'mods\Kerosene\vehicles_captured.txt')) {
        $src = Join-Path $latest $rel
        if (!(Test-Path -LiteralPath $src)) { $src = Join-Path $latest "vodka\$rel" }
        if (Test-Path -LiteralPath $src) {
            Copy-Item -LiteralPath $src -Destination (Join-Path $vodka $rel) -Force
            Write-Host "Restored $rel from $latest" -ForegroundColor Green
        }
    }
} else {
    Write-Host 'No install backup folder found. If you use Kerosene, you may want to re-run Kerosene install.bat to restore its xinput1_4.dll.' -ForegroundColor DarkYellow
}

Write-Host 'Uninstall complete.' -ForegroundColor Green
