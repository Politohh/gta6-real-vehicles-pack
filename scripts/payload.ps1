# Shared by the Vodka installer and the opt-in SUSPECT installer.
$RepoSlug = 'Politohh/gta6-real-vehicles-pack'
$BaseUrl  = "https://github.com/$RepoSlug/releases/latest/download"

function Get-ReleaseFile([string]$Name, [string]$tmp) {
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

function Get-PackPayload([string]$tmp) {
    $sumsPath = Get-ReleaseFile 'SHA256SUMS.txt' $tmp
    $sums = @{}
    foreach ($line in Get-Content -LiteralPath $sumsPath) {
        if ($line -match '^([0-9A-Fa-f]{64})\s+(.+)$') {
            $sums[$Matches[2].Trim()] = $Matches[1].ToUpper()
        }
    }

    $p1   = Get-ReleaseFile 'levels.o6tail.part1' $tmp
    Confirm-Sha256 $p1 $sums['levels.o6tail.part1']

    $p2   = Get-ReleaseFile 'levels.o6tail.part2' $tmp
    Confirm-Sha256 $p2 $sums['levels.o6tail.part2']

    $zip  = Get-ReleaseFile 'pack-extras.zip' $tmp
    Confirm-Sha256 $zip $sums['pack-extras.zip']
    return $sums
}

function Join-PackTail([string]$tmp, [string]$levelsOut, [hashtable]$sums) {
    $p1 = Join-Path $tmp 'levels.o6tail.part1'
    $p2 = Join-Path $tmp 'levels.o6tail.part2'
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

function Sync-PackMetadata([string]$game, [string]$modsDir) {
    foreach ($name in @('levels', 'packs')) {
        $rpfPath  = Join-Path $game "$name.rpf"
        $metaPath = Join-Path $modsDir "$name.o6meta"
        $ft       = (Get-Item -LiteralPath $rpfPath).LastWriteTimeUtc.ToFileTimeUtc()
        $bytes    = [IO.File]::ReadAllBytes($metaPath)
        [Array]::Copy([BitConverter]::GetBytes([int64]$ft), 0, $bytes, 16, 8)
        [IO.File]::WriteAllBytes($metaPath, $bytes)
    }
}
