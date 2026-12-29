param(
    [string]$LauncherDir,
    [string]$GameDir
)
$ErrorActionPreference = 'Stop'
. (Join-Path $PSScriptRoot 'common.ps1')

Assert-GameClosed

$launcher = Select-Launcher $LauncherDir
$game     = Select-GameDir $GameDir $launcher

# Only this pack's files are removed; anything else in game\mods stays.
foreach ($dir in @('mods', 'mods.real-vehicles-off')) {
    $p = Join-Path $game $dir
    if (!(Test-Path -LiteralPath $p)) { continue }
    foreach ($name in $PackFiles + @($LoaderName, "$LoaderName.disabled")) {   # Darner's loader is in game\mods
        $file = Join-Path $p $name
        if (Test-Path -LiteralPath $file) { Remove-Item -LiteralPath $file -Force }
    }
    if (@(Get-ChildItem -LiteralPath $p -Force).Count -eq 0) {
        Remove-Item -LiteralPath $p -Force
        Write-Host "Removed $p" -ForegroundColor Yellow
    } else {
        Write-Host "Removed this pack's files from $p (other files there were kept)" -ForegroundColor Yellow
    }
}

if ($launcher.Type -ne 'Vodka') {
    foreach ($file in @($launcher.LoaderPath, "$($launcher.LoaderPath).disabled", (Join-Path $launcher.Dir $GameDirFile[$launcher.Type]))) {
        if (Test-Path -LiteralPath $file) {
            Remove-Item -LiteralPath $file -Force
            Write-Host "Removed $file" -ForegroundColor Yellow
        }
    }
    foreach ($dir in $launcher.KeroseneDirs) {
        $list     = Join-Path $dir $KeroseneList
        $original = "$list.before-real-vehicles"
        if (Test-Path -LiteralPath "$list.real-vehicles-off") { Remove-Item -LiteralPath "$list.real-vehicles-off" -Force }
        if (Test-Path -LiteralPath $original) {
            Move-Item -LiteralPath $original -Destination $list -Force
            Write-Host "Restored $list" -ForegroundColor Green
        }
    }
} else {
    # Restore most recent backup created by install.ps1 if present
    $backups = @(Get-ChildItem -LiteralPath $game -Directory -Filter 'mods-backup-*' -ErrorAction SilentlyContinue | Sort-Object Name -Descending)
    if ($backups.Count -gt 0) {
        $latest = $backups[0].FullName
        foreach ($rel in @('xinput1_4.dll', 'mods\Kerosene\vehicles_captured.txt')) {
            $src = Join-Path $latest $rel
            if (!(Test-Path -LiteralPath $src)) { $src = Join-Path $latest "vodka\$rel" }
            if (Test-Path -LiteralPath $src) {
                Copy-Item -LiteralPath $src -Destination (Join-Path $launcher.Dir $rel) -Force
                Write-Host "Restored $rel from $latest" -ForegroundColor Green
            }
        }
    } else {
        Write-Host 'No install backup folder found. If you use Kerosene, you may want to re-run Kerosene install.bat to restore its xinput1_4.dll.' -ForegroundColor DarkYellow
    }
}

Write-Host 'Uninstall complete.' -ForegroundColor Green
