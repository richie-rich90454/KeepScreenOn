param(
    [Parameter(Mandatory = $true)][string]$Executable
)

$ErrorActionPreference = 'Stop'
foreach ($case in @('off', 'local', 'remote')) {
    $process = Start-Process -FilePath $Executable -ArgumentList @($case) -PassThru -Wait
    if ($process.ExitCode -ne 0) {
        throw "Tray menu state '$case' returned $($process.ExitCode); expected 0."
    }
    $process.Dispose()
}
Write-Output 'Tray menu state test passed: state labels, toggle labels, and remote configuration controls are coherent.'
