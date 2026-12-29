# Shared by install.ps1, toggle.ps1 and uninstall.ps1.
# Knows the supported launchers:
#   Darner darner.exe, normally inside the game folder
#   LMB    LarpMoreBetter: larp-launcher.exe + bin\larp*.exe
#   Vodka  vodka.exe

# LMB loads every .asi / .dll in its mods\ folder before the game opens its archives.
# bin\xinput1_4.dll belongs to VISE there, so the OpenSix Lite loader goes in mods\ under this name.
# Darner does the same with the mods\ folder beside darner.exe.
$LoaderName    = 'OpenSixLite.asi'
$GameDirFile   = @{ LMB = 'bin\game-dir.txt'; Darner = 'game-dir.txt' }
$KeroseneList  = 'vehicles_captured.txt'
$PackFiles     = @('levels.o6tail', 'levels.o6tail.original', 'packs.o6tail', 'packs.o6tail.original', 'levels.o6meta', 'packs.o6meta', 'opensix-lite.txt', 'e60.engine')
$LauncherHint  = 'Darner (darner.exe), LarpMoreBetter (larp-launcher.exe) or Vodka (vodka.exe)'

function Assert-GameClosed {
    # larp-znver5 is the build LMB runs on Zen 5 CPUs. larp-launcher itself may stay open.
    if (Get-Process -Name 'vodka', 'game_scarlett_master', 'larp', 'larp-znver5', 'darner', 'darner-native' -ErrorAction SilentlyContinue) {
        throw 'GTA VI is currently running. Close the game first (the launcher window can stay open).'
    }
}

function Read-Answer([string]$Prompt) {
    $answer = Read-Host $Prompt
    if ($null -eq $answer) { return '' }
    return $answer.Trim().Trim('"').Trim()
}

function Get-DarnerHome {
    if ($env:DARNER_HOME)  { return $env:DARNER_HOME }
    if ($env:LOCALAPPDATA) { return (Join-Path $env:LOCALAPPDATA 'darner') }
    return 'darner'
}

function Get-DarnerGameDir {
    # Darner writes the game folder it used at the top of each log, with the user name masked.
    $logs = Join-Path (Get-DarnerHome) 'logs'
    if (!(Test-Path -LiteralPath $logs)) { return }
    foreach ($log in Get-ChildItem -LiteralPath $logs -Filter 'darner-play-*.log' | Sort-Object LastWriteTime -Descending | Select-Object -First 10) {
        $hit = Select-String -LiteralPath $log.FullName -Pattern "the game's files: (.+?); the player's" -Encoding UTF8 | Select-Object -First 1
        if ($hit) { return $hit.Matches[0].Groups[1].Value.Replace('<user>', $env:USERNAME) }
    }
}

function Get-Launcher([string]$Dir) {
    # Describes the launcher in $Dir, or returns nothing if there is none.
    if ([string]::IsNullOrWhiteSpace($Dir) -or !(Test-Path -LiteralPath $Dir -PathType Container)) { return }
    $full = (Get-Item -LiteralPath $Dir -Force).FullName

    foreach ($root in @($full, (Split-Path -Parent $full))) {   # accepts LMB's bin\ folder too
        if ($root -and (Test-Path -LiteralPath (Join-Path $root 'larp-launcher.exe')) -and
            (Test-Path -LiteralPath (Join-Path $root 'bin\larp.exe'))) {
            return [pscustomobject]@{
                Type         = 'LMB'
                Name         = 'LarpMoreBetter'
                Dir          = $root
                LoaderPath   = Join-Path $root "mods\$LoaderName"
                KeroseneDirs = @((Join-Path $root 'bin\plugins\Kerosene'), (Join-Path $root 'mods\Kerosene'))
            }
        }
    }
    # Darner builds a second darner.exe in native\; the mods folder is beside the first one.
    $root = $full
    if ((Split-Path -Leaf $full) -eq 'native') { $root = Split-Path -Parent $full }
    if (Test-Path -LiteralPath (Join-Path $root 'darner.exe')) {
        return [pscustomobject]@{
            Type         = 'Darner'
            Name         = 'Darner'
            Dir          = $root
            LoaderPath   = Join-Path $root "mods\$LoaderName"
            KeroseneDirs = @((Join-Path $root 'mods\Kerosene'), (Join-Path (Get-DarnerHome) 'mods\Kerosene'))
        }
    }
    if (Test-Path -LiteralPath (Join-Path $full 'vodka.exe')) {
        return [pscustomobject]@{
            Type         = 'Vodka'
            Name         = 'Vodka'
            Dir          = $full
            LoaderPath   = Join-Path $full 'xinput1_4.dll'
            KeroseneDirs = @(Join-Path $full 'mods\Kerosene')
        }
    }
}

function Find-Launchers([string]$GameDir) {
    # Every launcher found in the usual places: Darner, then LMB, then Vodka.
    # (Join-Path fails on a drive that doesn't exist, so check the folder before using it.)
    if ($GameDir -and !(Test-Path -LiteralPath $GameDir -PathType Container)) { $GameDir = '' }
    $places = New-Object System.Collections.Generic.List[string]
    foreach ($p in Get-Process -Name 'larp-launcher' -ErrorAction SilentlyContinue) {
        if ($p.Path) { $places.Add((Split-Path -Parent $p.Path)) }
    }

    $bases = @((Split-Path -Parent (Split-Path -Parent $PSScriptRoot)))
    $bases += [Environment]::GetFolderPath('Desktop')
    $bases += [Environment]::GetFolderPath('MyDocuments')
    if ($env:USERPROFILE)  { $bases += (Join-Path $env:USERPROFILE 'Downloads') }
    if ($env:LOCALAPPDATA) { $bases += $env:LOCALAPPDATA }
    if ($GameDir) { $bases += $GameDir; $bases += (Split-Path -Parent $GameDir) }

    foreach ($base in $bases) {
        if (!$base -or !(Test-Path -LiteralPath $base -PathType Container)) { continue }
        $places.Add($base)
        # Newest first, so the latest LMB release is the default choice.
        $children = @(Get-ChildItem -LiteralPath $base -Directory -ErrorAction SilentlyContinue | Sort-Object LastWriteTime -Descending)
        foreach ($child in $children) {
            $places.Add($child.FullName)
            if ($child.Name -like 'LarpMoreBetter*') {   # zip extracted into a folder of the same name
                foreach ($inner in Get-ChildItem -LiteralPath $child.FullName -Directory -Filter 'LarpMoreBetter*' -ErrorAction SilentlyContinue) {
                    $places.Add($inner.FullName)
                }
            }
        }
    }
    if ($env:LOCALAPPDATA) { $places.Add((Join-Path $env:LOCALAPPDATA 'VODKA')) }
    if ($GameDir) { $places.Add((Join-Path $GameDir 'vodka')) }

    $seen = @{}
    $found = foreach ($place in $places) {
        $launcher = Get-Launcher $place
        if ($launcher -and !$seen.ContainsKey($launcher.Dir.ToLowerInvariant())) {
            $seen[$launcher.Dir.ToLowerInvariant()] = $true
            $launcher
        }
    }
    # Darner sits in the game folder, which its own log and LMB's settings both name.
    $gameDirs = @((Get-DarnerGameDir)) + @($found | Where-Object { $_.Type -eq 'LMB' } | ForEach-Object { Get-LmbGameDir $_.Dir }) + @($GameDir)
    $found = @($found) + @(foreach ($dir in $gameDirs) {
        $launcher = Get-Launcher $dir
        if ($launcher -and !$seen.ContainsKey($launcher.Dir.ToLowerInvariant())) {
            $seen[$launcher.Dir.ToLowerInvariant()] = $true
            $launcher
        }
    })
    @($found | Where-Object { $_.Type -eq 'Darner' }) + @($found | Where-Object { $_.Type -eq 'LMB' }) + @($found | Where-Object { $_.Type -eq 'Vodka' })
}

function Select-Launcher([string]$LauncherDir) {
    if ($LauncherDir) {
        $launcher = Get-Launcher $LauncherDir
        if (!$launcher) { throw "$LauncherHint not found in: $LauncherDir" }
        return $launcher
    }

    $found = @(Find-Launchers 'C:\Games\Grand Theft Auto VI\game')
    if ($found.Count -gt 0) {
        Write-Host 'Launchers found:' -ForegroundColor Cyan
        for ($i = 0; $i -lt $found.Count; $i++) { Write-Host ("  [{0}] {1}  {2}" -f ($i + 1), $found[$i].Name, $found[$i].Dir) }
        $answer = Read-Answer 'Launcher number, or a folder path [Press Enter for 1]'
        if (!$answer) { return $found[0] }
        $number = 0
        if ([int]::TryParse($answer, [ref]$number)) {
            if ($number -lt 1 -or $number -gt $found.Count) { throw "There is no launcher number $number in the list." }
            return $found[$number - 1]
        }
    } else {
        $answer = Read-Answer "Enter the folder of $LauncherHint"
    }
    $launcher = Get-Launcher $answer
    if (!$launcher) { throw "$LauncherHint not found in: $answer" }
    return $launcher
}

function Get-LmbGameDir([string]$LmbDir) {
    # game_dir from lmb.toml: "A:\\Games\\..." (escaped) or 'A:\Games\...' (literal).
    $toml = Join-Path $LmbDir 'lmb.toml'
    if (!(Test-Path -LiteralPath $toml)) { return }
    foreach ($line in [IO.File]::ReadAllLines($toml)) {
        if ($line -match '^\s*game_dir\s*=\s*"((?:[^"\\]|\\.)*)"') { return $Matches[1].Replace('\\', '\').Replace('\"', '"') }
        if ($line -match "^\s*game_dir\s*=\s*'([^']*)'") { return $Matches[1] }
    }
}

function Test-GameDir([string]$Dir) {
    return [bool]($Dir -and (Test-Path -LiteralPath $Dir -PathType Container) -and (Test-Path -LiteralPath (Join-Path $Dir 'levels.rpf')) -and (Test-Path -LiteralPath (Join-Path $Dir 'packs.rpf')))
}

function Select-GameDir([string]$GameDir, $Launcher) {
    if (!$GameDir) {
        $default = $null
        $candidates = @()
        if ($Launcher -and $Launcher.Type -eq 'LMB') { $candidates += Get-LmbGameDir $Launcher.Dir }
        if ($Launcher -and $Launcher.Type -eq 'Darner') { $candidates += $Launcher.Dir; $candidates += Get-DarnerGameDir }
        if ($Launcher -and $Launcher.Type -eq 'Vodka') { $candidates += Split-Path -Parent $Launcher.Dir }
        $candidates += 'C:\Games\Grand Theft Auto VI\game'
        foreach ($candidate in $candidates) {
            if (Test-GameDir $candidate) { $default = $candidate; break }
        }
        if ($default) {
            $GameDir = Read-Answer "GTA VI 'game' folder [Press Enter for $default]"
            if (!$GameDir) { $GameDir = $default }
        } else {
            $GameDir = Read-Answer "Enter path to your GTA VI 'game' folder (the folder containing levels.rpf)"
        }
    }
    if (!(Test-GameDir $GameDir)) { throw "Could not find levels.rpf and packs.rpf inside: $GameDir" }
    return (Get-Item -LiteralPath $GameDir).FullName
}
