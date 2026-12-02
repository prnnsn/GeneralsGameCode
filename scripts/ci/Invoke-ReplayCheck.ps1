# Run under a disposable Windows account or runner.
# Keep logs separate from staged files so only diagnostics can be uploaded.
[CmdletBinding()]
param(
    [Parameter(Mandatory)] [ValidateSet('Generals', 'GeneralsMD')] [string] $Game,
    [Parameter(Mandatory)] [ValidateSet('win32', 'win32-releaselog')] [string] $Preset,
    [Parameter(Mandatory)] [string] $ArtifactDirectory,
    [Parameter(Mandatory)] [string] $GameDataRoot,
    [Parameter(Mandatory)] [string] $OutputDirectory,
    [ValidateSet('CI', 'Local')] [string] $DataProfile = 'Local',
    [string] $FixtureRoot = (Join-Path $PSScriptRoot '../../GeneralsReplays'),
    [ValidateRange(1, 600)] [int] $TimeoutSeconds = 600
)

$ErrorActionPreference = 'Stop'
$manifest = Get-Content -LiteralPath (Join-Path $PSScriptRoot 'replay-fixtures.json') -Raw | ConvertFrom-Json -AsHashtable
$gameManifest = $manifest.games[$Game]
if (Test-Path -LiteralPath $OutputDirectory) {
    throw "DATA_ARTIFACT: The output directory must be new: $OutputDirectory"
}
$results = New-Item -ItemType Directory -Path $OutputDirectory
$logs = New-Item -ItemType Directory -Path (Join-Path $results.FullName 'logs')
$runtime = New-Item -ItemType Directory -Path (Join-Path $results.FullName 'runtime')

function Copy-InputFiles($Source, $Destination, $Entries) {
    foreach ($entry in $Entries) {
        $inputFile = Join-Path $Source $entry.path
        if (!(Test-Path -LiteralPath $inputFile -PathType Leaf) -or (Get-Item -LiteralPath $inputFile).Length -eq 0) {
            throw "DATA_ARTIFACT: Missing or empty input $($entry.path)"
        }
        $outputFile = Join-Path $Destination $entry.path
        [void][IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($outputFile))
        Copy-Item -LiteralPath $inputFile -Destination $outputFile
        $hash = (Get-FileHash -LiteralPath $outputFile -Algorithm SHA256).Hash
        if ($entry.sha256 -and $hash -ne $entry.sha256) {
            throw "DATA_ARTIFACT: Incorrect SHA-256 for $($entry.path)"
        }
        [pscustomobject]@{ path = $entry.path; sha256 = $hash }
    }
}

$registry = [Microsoft.Win32.RegistryKey]::OpenBaseKey('CurrentUser', 'Registry32')
$registryValues = [System.Collections.Generic.List[object]]::new()
function Set-ReplayRegistryValue($SubKey, $Name, $Value) {
    $key = $registry.CreateSubKey($SubKey)
    $oldKind = if ($Name -in $key.GetValueNames()) { $key.GetValueKind($Name) }
    $oldValue = $key.GetValue($Name, $null, 'DoNotExpandEnvironmentNames')
    $registryValues.Add(@{ key = $key; name = $Name; kind = $oldKind; value = $oldValue })
    $key.SetValue($Name, $Value, 'String')
}

$process = $null
$userData = $null
$exitCode = $null
$timedOut = $false
$stdoutFile = Join-Path $logs.FullName 'stdout.log'
$stderrFile = Join-Path $logs.FullName 'stderr.log'
$arguments = '-jobs 4 -headless -replay *.rep'
$workerPattern = '(?ms)^(\d+)/(\d+) (.*?)(?=^\d+/\d+ |^Simulation of all replays completed\.|\z)'
$status = 'Replay Check did not complete.'
try {
    $sourceSHA = git -C $PSScriptRoot rev-parse HEAD
    if ($LASTEXITCODE -ne 0) { throw 'DATA_ARTIFACT: Cannot determine source SHA.' }
    $exeName = if ($Game -eq 'Generals') { 'generalsv.exe' } else { 'generalszh.exe' }
    $artifact = (Get-Item -LiteralPath $ArtifactDirectory).FullName
    if (!(Test-Path -LiteralPath (Join-Path $artifact $exeName) -PathType Leaf)) {
        throw "DATA_ARTIFACT: Missing $exeName in $artifact"
    }

    Get-ChildItem -LiteralPath $artifact -File | Where-Object { $_.Extension -in '.exe','.dll','.pdb' } |
        Copy-Item -Destination $runtime.FullName
    $exe = Join-Path $runtime.FullName $exeName
    $exeHash = (Get-FileHash -LiteralPath $exe -Algorithm SHA256).Hash
    [ordered]@{
        source = $sourceSHA
        game = $Game
        preset = $Preset
        arguments = $arguments
        corpus = $manifest.corpusCommit
        dataProfile = $DataProfile
        exeSha256 = $exeHash
    } | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $logs.FullName 'run.json')
    $buildInfo = Join-Path $artifact 'replay-build-info.txt'
    if (Test-Path -LiteralPath $buildInfo -PathType Leaf) {
        Copy-Item -LiteralPath $buildInfo -Destination $logs.FullName
        $provenance = @(Get-Content -LiteralPath $buildInfo)
        foreach ($claim in "commit=$sourceSHA", "game=$Game", "preset=$Preset", "exeSha256=$exeHash") {
            if ($claim -notin $provenance) { throw "DATA_ARTIFACT: Build provenance does not match $claim" }
        }
    } elseif ($DataProfile -eq 'CI') {
        throw 'DATA_ARTIFACT: Missing Replay Check build provenance.'
    }

    $localManifest = Get-Content -LiteralPath (Join-Path $PSScriptRoot 'replay-local-data.json') -Raw | ConvertFrom-Json -AsHashtable
    $dataGames = if ($Game -eq 'GeneralsMD') { @('GeneralsMD', 'Generals') } else { @('Generals') }
    $dataHashes = [ordered]@{}
    $baseInstall = $runtime.FullName
    foreach ($title in $dataGames) {
        $destination = $runtime.FullName
        if ($title -ne $Game) {
            $baseInstall = Join-Path $results.FullName 'base'
            $destination = $baseInstall
        }
        if ($DataProfile -eq 'CI') {
            # The workflow verifies the archive digest before extracting these files.
            $source = Join-Path $GameDataRoot $title
            $entries = $manifest.games[$title].ciArchive.files | ForEach-Object { @{ path = $_; sha256 = $null } }
        } else {
            $source = Join-Path $GameDataRoot $localManifest.games[$title].installDirectory
            $entries = $localManifest.games[$title].files
        }
        $dataHashes[$title] = @(Copy-InputFiles $source $destination $entries)
    }
    $dataHashes | ConvertTo-Json -Depth 5 | Set-Content -LiteralPath (Join-Path $logs.FullName 'game-data.json')

    $fixtureSource = (Resolve-Path -LiteralPath (Join-Path $FixtureRoot $gameManifest.fixturePath)).Path
    $fixtureEntries = @($gameManifest.replays) + @($gameManifest.maps)
    $actual = @(foreach ($subdir in 'Replays', 'Maps') {
        $path = Join-Path $fixtureSource $subdir
        Get-ChildItem -LiteralPath $path -File -Recurse -Force |
            ForEach-Object { [IO.Path]::GetRelativePath($fixtureSource, $_.FullName).Replace('\','/') }
    })
    if ($actual.Count -ne $fixtureEntries.Count -or (Compare-Object $fixtureEntries.path $actual)) {
        throw 'DATA_ARTIFACT: Replay or map file set differs from the pinned manifest.'
    }

    $userLeaf = 'GeneralsReplayCheck-' + [guid]::NewGuid().ToString('N')
    $userData = Join-Path ([Environment]::GetFolderPath('MyDocuments', 'Create')) $userLeaf
    $fixtureHashes = @(Copy-InputFiles $fixtureSource $userData $fixtureEntries)
    $fixtureHashes | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $logs.FullName 'fixtures.json')

    $baseRegistry = 'SOFTWARE\Electronic Arts\EA Games\Generals'
    $titleRegistry = if ($Game -eq 'Generals') { $baseRegistry } else {
        'SOFTWARE\Electronic Arts\EA Games\Command and Conquer Generals Zero Hour'
    }
    Set-ReplayRegistryValue $baseRegistry 'InstallPath' "$baseInstall\"
    if ($Game -ne 'Generals') { Set-ReplayRegistryValue $titleRegistry 'InstallPath' "$($runtime.FullName)\" }
    Set-ReplayRegistryValue $titleRegistry 'UserDataLeafName' $userLeaf

    $launch = @{
        FilePath = $exe
        WorkingDirectory = $runtime.FullName
        ArgumentList = $arguments
        RedirectStandardOutput = $stdoutFile
        RedirectStandardError = $stderrFile
        PassThru = $true
    }
    $process = Start-Process @launch
    if (!$process.WaitForExit($TimeoutSeconds * 1000)) {
        $timedOut = $true
        throw "CRASH_TIMEOUT_WORKER_FAILURE: Process exceeded $TimeoutSeconds seconds."
    }
    $exitCode = $process.ExitCode
    [string] $stdout = Get-Content -LiteralPath $stdoutFile -Raw
    [string] $stderr = Get-Content -LiteralPath $stderrFile -Raw
    $gameLogs = @(Get-ChildItem -LiteralPath $runtime.FullName -File -Filter 'DebugLogFile*.txt')
    $crashLogs = @(Get-ChildItem -LiteralPath $userData -File -Filter 'ReleaseCrashInfo*.txt')
    $debugFailures = @($gameLogs + $crashLogs | Select-String -Pattern 'CRC Mismatch in Frame|ASSERTION FAILURE:|EXE is different:|INIs are different:|Release Crash at ')
    if ((@($stdout, $stderr) -join [Environment]::NewLine) -match 'CRC Mismatch in Frame' -or $debugFailures.Line -match 'CRC Mismatch in Frame') {
        throw 'RUNTIME_CRC_MISMATCH: The engine reported a mismatch.'
    }
    if ($stdout -match 'Cannot open replay|Could not find map' -or $debugFailures.Line -match 'EXE is different:|INIs are different:') {
        throw 'STARTUP_HEADER_REJECT: Replay or map could not be opened, or a header comparison failed.'
    }
    if ($null -eq $exitCode -or $exitCode -ne 0 -or $crashLogs.Count -gt 0 -or $debugFailures.Count -gt 0 -or $stdout -match '(?m)^Error!\s*$') {
        throw "CRASH_TIMEOUT_WORKER_FAILURE: Process exit $exitCode, worker error, crash or assertion."
    }

    $lines = $stdout -replace "\r", ''
    $summary = [regex]::Matches($lines, '(?m)^Simulation of all replays completed\. Errors occurred: (\d+)[ \t]*$')
    $workers = [regex]::Matches($lines, $workerPattern)
    if ($summary.Count -ne 1 -or $summary[0].Groups[1].Value -ne '0' -or
        $workers.Count -ne $gameManifest.replays.Count -or $summary[0].Index -le $workers[-1].Index) {
        throw 'INCOMPLETE: Missing exact worker enumeration or final zero-error summary.'
    }
    $expected = @{}
    foreach ($replay in $gameManifest.replays) {
        $expected[[IO.Path]::GetFileName($replay.path)] = $replay
    }
    $workerEvidence = @(for ($i = 0; $i -lt $workers.Count; $i++) {
        $worker = $workers[$i]
        $workerText = $worker.Groups[3].Value
        $start = [regex]::Matches($workerText, '(?m)^Simulating Replay "([^"]+)"[ \t]*$')
        $times = [regex]::Matches($workerText, '(?m)^Elapsed Time: \d+:\d+ Game Time: (\d+):(\d+)/(\d+):(\d+)[ \t]*$')
        if ([int]$worker.Groups[1].Value -ne $i + 1 -or [int]$worker.Groups[2].Value -ne $workers.Count -or
            $start.Count -ne 1 -or $times.Count -eq 0 -or $times[-1].Index -le $start[0].Index) {
            throw 'INCOMPLETE: Missing worker start or final game-time evidence.'
        }
        $fileName = [IO.Path]::GetFileName($start[0].Groups[1].Value)
        if (!$expected.ContainsKey($fileName)) {
            throw "INCOMPLETE: Unexpected or duplicate replay: $fileName"
        }
        $replay = $expected[$fileName]
        $expected.Remove($fileName)
        $observedSeconds = 60 * [int]$times[-1].Groups[1].Value + [int]$times[-1].Groups[2].Value
        [pscustomobject]@{
            replay = $fileName
            recordedLastCommandFrame = $replay.lastCommandFrame
            reportedElapsedGameSeconds = $observedSeconds
            recordedLastCommandSecond = [math]::Floor($replay.lastCommandFrame / $manifest.logicFramesPerSecond)
        }
    })
    $workerEvidence | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $logs.FullName 'workers.json')
    if ($workerEvidence | Where-Object { $_.reportedElapsedGameSeconds -lt $_.recordedLastCommandSecond }) {
        throw 'INCOMPLETE: At least one worker reported game time before the last command.'
    }

    # Whole seconds cannot prove the exact final frame or distinguish clean EOF from a short read.
    throw 'TERMINAL_UNVERIFIED: All workers reported, but per-replay terminal frame and clean completion are unproven.'
} catch {
    $status = $_.ToString()
    throw
} finally {
    try {
        if ($null -ne $process -and !$process.HasExited) {
            try { $process.Kill($true) }
            catch [InvalidOperationException] { if (!$process.HasExited) { throw } }
            if (!$process.WaitForExit(5000)) { Write-Warning 'Replay process tree did not exit promptly.' }
        }
    } finally {
        try {
            if (Test-Path -LiteralPath $stdoutFile -PathType Leaf) {
                $captured = [string](Get-Content -LiteralPath $stdoutFile -Raw) -replace "\r", ''
                foreach ($worker in [regex]::Matches($captured, $workerPattern)) {
                    $worker.Groups[3].Value | Set-Content -LiteralPath (Join-Path $logs.FullName "worker-$($worker.Groups[1].Value).log") -NoNewline
                }
            }
            Get-ChildItem -LiteralPath $runtime.FullName -File -Filter 'DebugLogFile*.txt' |
                Copy-Item -Destination $logs.FullName
            if ($userData -and (Test-Path -LiteralPath $userData)) {
                Get-ChildItem -LiteralPath $userData -File -Filter 'ReleaseCrashInfo*.txt' |
                    Copy-Item -Destination $logs.FullName
            }
            [ordered]@{ status = $status; processExitCode = $exitCode; timedOut = $timedOut } |
                ConvertTo-Json | Set-Content -LiteralPath (Join-Path $logs.FullName 'result.json')
        } finally {
            for ($i = $registryValues.Count - 1; $i -ge 0; $i--) {
                $saved = $registryValues[$i]
                if ($null -eq $saved.kind) { $saved.key.DeleteValue($saved.name, $false) }
                else { $saved.key.SetValue($saved.name, $saved.value, $saved.kind) }
                $saved.key.Dispose()
            }
            if ($process) { $process.Dispose() }
            $registry.Dispose()
            if ($userData) { Write-Host "Disposable user data: $userData" }
        }
    }
}
