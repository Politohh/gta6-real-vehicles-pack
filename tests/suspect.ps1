# Windows PowerShell, offline. No game, real launcher config or executable code in the fixture.
param([ValidateSet('v2.0.0','v2.0.1')][string]$Version = 'v2.0.1')
$ErrorActionPreference = 'Stop'
$root = Join-Path ([IO.Path]::GetTempPath()) ('vehicles-test-' + [guid]::NewGuid().ToString('N'))
$script = Join-Path $PSScriptRoot '..\scripts\suspect.ps1'
$oldHome = $env:VICTORY_SUSPECT_HOME
$env:VICTORY_SUSPECT_HOME = Join-Path $root 'Test Home'
$bin = Join-Path $env:VICTORY_SUSPECT_HOME "versions\$Version"
$other = if ($Version -eq 'v2.0.1') { 'v2.0.0' } else { 'v2.0.1' }
$otherBin = Join-Path $env:VICTORY_SUSPECT_HOME "versions\$other"
$fixtureGame = Join-Path $root 'Game folder'
$cfgFile = Join-Path $env:VICTORY_SUSPECT_HOME 'launcher\config.json'
$fixture = Join-Path $root 'fixture'
$release = Join-Path $root 'release'
$proxy = Join-Path $bin 'xinput1_4.dll'
function Assert-Test($ok, $what) { if (!$ok) { throw "Failed: $what" } }
function Expect-Error($action, $pattern) {
    try { & $script -Action $action } catch { if ($_.Exception.Message -like $pattern) { return }; throw }
    throw "Expected $pattern"
}
function curl.exe {
    $outFile = $args[($args.IndexOf('-o') + 1)]
    Copy-Item -LiteralPath (Join-Path $release (Split-Path -Leaf $outFile)) -Destination $outFile
    $global:LASTEXITCODE = 0
}
function Write-Config($menu, $selected = $Version) {
    @{game_dir=$fixtureGame;selected=$selected;mod_menu=$menu} | ConvertTo-Json | Set-Content -LiteralPath $cfgFile -Encoding UTF8
}
try {
    [IO.Directory]::CreateDirectory($otherBin) | Out-Null
    [IO.File]::WriteAllText("$otherBin\victory-suspect.exe",'untouched')
    foreach ($dir in $bin,"$bin\community","$fixtureGame\mods",(Split-Path $cfgFile),"$fixture\mods","$fixture\vodka",$release) {
        [IO.Directory]::CreateDirectory($dir) | Out-Null
    }
    foreach ($f in "$bin\victory-suspect.exe","$fixtureGame\game_scarlett_master.exe","$fixtureGame\levels.rpf","$fixtureGame\packs.rpf","$fixtureGame\mods\other.txt","$bin\community\vise.disabled") {
        [IO.File]::WriteAllText($f,'untouched')
    }
    Write-Config $true
    Expect-Error Install '*Turn off SUSPECT Menu*'
    Write-Config $false
    [IO.File]::WriteAllText($proxy,'existing')
    Expect-Error Install '*Another loader*'
    Assert-Test ([IO.File]::ReadAllText($proxy) -eq 'existing') 'existing loader'
    [IO.File]::Move($proxy, "$proxy.saved")
    & $script -Action Check
    foreach ($f in 'levels.o6meta','packs.o6meta','packs.o6tail','opensix-lite.txt','e60.engine') {
        [IO.File]::WriteAllText("$fixture\mods\$f",('X' * 168))
    }
    [IO.File]::WriteAllText("$fixture\vodka\xinput1_4.dll",'fake')
    [IO.File]::WriteAllText("$release\levels.o6tail.part1",'A')
    [IO.File]::WriteAllText("$release\levels.o6tail.part2",'B')
    [IO.File]::WriteAllText("$release\levels.o6tail",'AB')
    Compress-Archive -Path "$fixture\*" -DestinationPath "$release\pack-extras.zip"
    foreach ($folder in $fixture,$release) {
        Get-ChildItem -LiteralPath $folder -File -Recurse | ForEach-Object {
            $rel = $_.FullName.Substring($folder.Length + 1).Replace('\','/')
            "$( (Get-FileHash -LiteralPath $_.FullName).Hash )  $rel" | Add-Content -LiteralPath "$release\SHA256SUMS.txt" -Encoding ASCII
        }
    }
    [IO.File]::WriteAllText("$release\levels.o6tail.part1",'bad')
    Expect-Error Install '*Checksum mismatch*'
    Assert-Test (!(Test-Path -LiteralPath $proxy)) 'no partial install'
    [IO.File]::WriteAllText("$release\levels.o6tail.part1",'A')
    & $script -Action Install
    & $script -Action Check
    Write-Config $false $other
    foreach ($action in 'Toggle','Uninstall') {
        Expect-Error $action '*Select the original SUSPECT version*'
    }
    Assert-Test (!(Test-Path -LiteralPath "$otherBin\xinput1_4.dll")) 'other version untouched'
    Assert-Test ([IO.File]::ReadAllText($proxy) -eq 'fake') 'original loader still installed'
    Write-Config $false
    & $script -Action Check
    function Read-Host { return $fixtureGame }
    foreach ($entry in 'install','toggle','uninstall') {
        try {
            & "$PSScriptRoot\..\scripts\$entry.ps1"
            throw 'Legacy script should have refused a SUSPECT pack'
        } catch {
            if ($_.Exception.Message -notlike '*Use suspect.bat*') { throw }
        }
    }
    Assert-Test ([IO.File]::ReadAllText("$fixtureGame\mods\levels.o6tail") -eq 'AB') 'joined parts'
    $time = [BitConverter]::ToInt64([IO.File]::ReadAllBytes("$fixtureGame\mods\levels.o6meta"),16)
    Assert-Test ($time -eq [IO.File]::GetLastWriteTimeUtc("$fixtureGame\levels.rpf").ToFileTimeUtc()) 'metadata'
    & $script -Action Toggle
    Assert-Test (!(Test-Path -LiteralPath $proxy)) 'toggle off'
    Write-Config $true
    Expect-Error Toggle '*Turn off SUSPECT Menu*'
    Write-Config $false
    & $script -Action Toggle
    [IO.File]::WriteAllText($proxy,'changed')
    Expect-Error Uninstall '*Checksum mismatch*'
    [IO.File]::WriteAllText($proxy,'fake')
    & $script -Action Uninstall
    & $script -Action Install
    & $script -Action Toggle
    [IO.File]::WriteAllText($proxy,'replacement')
    & $script -Action Uninstall
    Assert-Test ([IO.File]::ReadAllText($proxy) -eq 'replacement') 'replacement loader'
    foreach ($f in "$fixtureGame\mods\other.txt","$bin\community\vise.disabled","$fixtureGame\levels.rpf","$fixtureGame\packs.rpf") {
        Assert-Test ([IO.File]::ReadAllText($f) -eq 'untouched') "preserved $f"
    }
    Assert-Test (@(Get-ChildItem -LiteralPath "$fixtureGame\mods").Count -eq 1) 'only unrelated mod remains'
    # Exercise the original Vodka installation path in a separate mock tree.
    $mock = Join-Path $root 'legacy'
    $vodkaDir = Join-Path $fixtureGame 'vodka'
    [IO.Directory]::CreateDirectory("$mock\scripts") | Out-Null
    [IO.Directory]::CreateDirectory($vodkaDir) | Out-Null
    [IO.File]::WriteAllText("$vodkaDir\vodka.exe",'fixture')
    foreach ($file in 'install.ps1','payload.ps1') {
        Copy-Item -LiteralPath "$PSScriptRoot\..\scripts\$file" -Destination "$mock\scripts"
    }
    function Read-Host([string]$prompt) {
        if ($prompt -like '*Vodka*') { return $vodkaDir }
        return $fixtureGame
    }
    & "$mock\scripts\install.ps1"
    Assert-Test ([IO.File]::ReadAllText("$vodkaDir\xinput1_4.dll") -eq 'fake') 'Vodka installation'
    Write-Host 'PASS: offline SUSPECT lifecycle and Vodka installation'
} finally {
    $env:VICTORY_SUSPECT_HOME = $oldHome
    if ([IO.Path]::GetDirectoryName($root) -eq [IO.Path]::GetTempPath().TrimEnd('\') -and [IO.Path]::GetFileName($root) -match '^vehicles-test-[a-f0-9]{32}$') {
        Remove-Item -LiteralPath $root -Recurse -Force
    }
}
