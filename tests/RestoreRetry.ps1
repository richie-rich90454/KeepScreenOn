param(
    [string]$BuildDirectory = (Join-Path $PSScriptRoot '..\build\restore-test')
)

$ErrorActionPreference = 'Stop'
$buildRoot = [System.IO.Path]::GetFullPath($BuildDirectory)
$executable = Join-Path $buildRoot 'KeepScreenOn-Full-x64.exe'
$outputRoot = Join-Path $buildRoot 'test-output'
New-Item -ItemType Directory -Force -Path $outputRoot | Out-Null
if (-not (Test-Path -LiteralPath $executable)) {
    throw "Restore-failure test executable is missing: $executable"
}

function Invoke-CLI([string[]]$Arguments) {
    $output = & $executable @Arguments 2>&1 | Out-String
    [pscustomobject]@{ ExitCode = $LASTEXITCODE; Output = $output }
}

$ownerOutput = Join-Path $outputRoot 'restore-owner.out'
$owner = Start-Process -FilePath $executable -ArgumentList @('--on', '--test-restore-failures', '3') `
    -RedirectStandardOutput $ownerOutput -WindowStyle Hidden -PassThru
try {
    $activeDeadline = [DateTime]::UtcNow.AddSeconds(8)
    do {
        Start-Sleep -Milliseconds 100
        $status = Invoke-CLI -Arguments @('--status')
        if ($status.Output.Contains('request is active')) { break }
    } while ([DateTime]::UtcNow -lt $activeDeadline)
    if (-not $status.Output.Contains('request is active')) {
        throw "The test CLI owner did not become active: $($status.Output)"
    }

    $cancel = Invoke-CLI -Arguments @('--off')
    if ($cancel.ExitCode -ne 0 -or -not $cancel.Output.Contains('Cancellation requested')) {
        throw "Initial cancellation failed: $($cancel.Output)"
    }

    $retryDeadline = [DateTime]::UtcNow.AddSeconds(4)
    do {
        Start-Sleep -Milliseconds 50
        $ownerText = if (Test-Path -LiteralPath $ownerOutput) { Get-Content -Raw -LiteralPath $ownerOutput } else { '' }
        if ($ownerText.Contains('restoration failed; retrying once per second')) { break }
    } while ([DateTime]::UtcNow -lt $retryDeadline)
    if (-not $ownerText.Contains('restoration failed; retrying once per second')) {
        throw "The owner did not enter its restore retry loop. Output: $ownerText"
    }

    $duringRetry = Invoke-CLI -Arguments @('--off')
    if ($duringRetry.ExitCode -ne 0 -or -not $duringRetry.Output.Contains('keeps retrying')) {
        throw "Cancellation during restore retry was not explained: $($duringRetry.Output)"
    }
    if (-not $owner.WaitForExit(6000)) {
        throw 'The owner did not exit after the injected failures were exhausted.'
    }
    $owner.Refresh()
    if ($owner.ExitCode -ne 0) {
        throw "Owner returned $($owner.ExitCode) after restoration succeeded."
    }
    $ownerText = Get-Content -Raw -LiteralPath $ownerOutput
    if (-not $ownerText.Contains('restoration failed; retrying once per second')) {
        throw 'Owner output did not record the temporary restoration failure.'
    }
    $status = Invoke-CLI -Arguments @('--status')
    if (-not $status.Output.Contains('No Full CLI request is active')) {
        throw "CLI owner state remained after successful restoration: $($status.Output)"
    }
    $reportPath = Join-Path $outputRoot 'restore-retry-report.json'
    @{
        TimestampUtc = [DateTime]::UtcNow.ToString('o')
        Host = [Environment]::OSVersion.VersionString
        Executable = $executable
        ExecutableSHA256 = (Get-FileHash -Algorithm SHA256 -LiteralPath $executable).Hash
        InjectedRestoreFailures = 3
        CancellationDuringRetry = $true
        OwnerExitCode = $owner.ExitCode
        RequestReleased = $true
        Result = 'PASS'
    } | ConvertTo-Json -Depth 4 | Set-Content -Encoding UTF8 -LiteralPath $reportPath
    Write-Output "Restore retry test passed: three injected failures, cancellation during retry, successful cleanup, and owner release. Report: $reportPath"
} finally {
    if (-not $owner.HasExited) {
        Stop-Process -Id $owner.Id -Force -ErrorAction SilentlyContinue
    }
    $owner.Dispose()
}
