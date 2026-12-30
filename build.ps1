param(
    [ValidateSet("All", "Lite", "Full")]
    [string]$Edition = "All",
    [ValidateSet("All", "x86", "x64")]
    [string]$Architecture = "All",
    [switch]$SkipLiteWorkingSetTrim,
    [switch]$TestRestoreFailures,
    [string]$OutputDirectory = "build\release"
)

$ErrorActionPreference = "Stop"
$projectRoot = $PSScriptRoot
$outputRoot = [System.IO.Path]::GetFullPath((Join-Path $projectRoot $OutputDirectory))
$releaseRoot = [System.IO.Path]::GetFullPath((Join-Path $projectRoot "build\release"))
$releasePrefix = $releaseRoot.TrimEnd([System.IO.Path]::DirectorySeparatorChar) + [System.IO.Path]::DirectorySeparatorChar
$buildRoot = Join-Path $projectRoot "build\cmake\build-script"
$releaseOutputRoot = if ($TestRestoreFailures) { Join-Path $buildRoot "release" } else { $outputRoot }

if ($TestRestoreFailures) {
    if ($Edition -ne "Full" -or $Architecture -notin @("All", "x64")) {
        throw "The restore-failure test target is Full x64 only. Use -Edition Full -Architecture x64."
    }
    if ($outputRoot.Equals($releaseRoot, [System.StringComparison]::OrdinalIgnoreCase) -or
        $outputRoot.StartsWith($releasePrefix, [System.StringComparison]::OrdinalIgnoreCase)) {
        throw "The restore-failure test build cannot write into build\release or its subdirectories."
    }
}

$cmake = (Get-Command cmake -ErrorAction Stop).Source
Get-Command ninja -ErrorAction Stop | Out-Null
Get-Command clang-cl -ErrorAction Stop | Out-Null
if ($Edition -ne "Lite") { Get-Command llvm-rc -ErrorAction Stop | Out-Null }

$restoreTest = if ($TestRestoreFailures) { "ON" } else { "OFF" }
$trimLite = if ($SkipLiteWorkingSetTrim) { "ON" } else { "OFF" }
$buildLite = if ($Edition -eq "Full") { "OFF" } else { "ON" }
$buildFull = if ($Edition -eq "Lite") { "OFF" } else { "ON" }
$configureArgs = @(
    "-S", $projectRoot,
    "-B", $buildRoot,
    "-G", "Ninja",
    "-DCMAKE_BUILD_TYPE=Release",
    "-DCMAKE_C_COMPILER=clang-cl",
    "-DBUILD_TESTING=OFF",
    "-DKSO_BUILD_LITE=$buildLite",
    "-DKSO_BUILD_FULL=$buildFull",
    "-DKSO_BUILD_RESTORE_TEST=$restoreTest",
    "-DKSO_SKIP_LITE_WORKING_SET_TRIM=$trimLite",
    "-DKSO_OUTPUT_DIRECTORY=$releaseOutputRoot",
    "-DKSO_RESTORE_OUTPUT_DIRECTORY=$outputRoot"
)
& $cmake @configureArgs
if ($LASTEXITCODE -ne 0) { throw "CMake configuration failed with exit code $LASTEXITCODE." }

if ($TestRestoreFailures) {
    $targets = @("KeepScreenOn-Full-x64-RestoreTest")
} else {
    $editions = if ($Edition -eq "All") { @("Lite", "Full") } else { @($Edition) }
    $architectures = if ($Architecture -eq "All") { @("x86", "x64") } else { @($Architecture) }
    $targets = foreach ($buildEdition in $editions) {
        foreach ($buildArchitecture in $architectures) {
            "KeepScreenOn-$buildEdition-$buildArchitecture"
        }
    }
}

$buildArgs = @("--build", $buildRoot, "--target") + @($targets) + @("--config", "Release", "--parallel")
& $cmake @buildArgs
if ($LASTEXITCODE -ne 0) { throw "CMake build failed with exit code $LASTEXITCODE." }

if (-not $TestRestoreFailures) {
    & (Join-Path $projectRoot "tests\Verify-Binaries.ps1") `
        -BuildDirectory $outputRoot -Editions $editions -Architectures $architectures
    if ($LASTEXITCODE -ne 0) { throw "PE validation failed." }
}

$artifacts = foreach ($target in $targets) {
    $name = if ($TestRestoreFailures) { "KeepScreenOn-Full-x64.exe" } else { "$target.exe" }
    $path = Join-Path $outputRoot $name
    if (-not (Test-Path -LiteralPath $path)) { throw "CMake did not produce $path." }
    $file = Get-Item -LiteralPath $path
    [pscustomobject]@{
        Name = $name
        Length = $file.Length
        SHA256 = (Get-FileHash -Algorithm SHA256 -LiteralPath $path).Hash
    }
}

$artifacts | Format-Table -AutoSize
@{
    Version = (Get-Content -Raw -LiteralPath (Join-Path $projectRoot "VERSION")).Trim()
    CMake = (& $cmake --version | Select-Object -First 1)
    Compiler = (& (Get-Command clang-cl).Source --version | Select-Object -First 1)
    Linker = (& (Get-Command lld-link).Source --version | Select-Object -First 1)
    Configuration = "Release"
    LiteWorkingSetTrim = -not $SkipLiteWorkingSetTrim
    RestoreFailureTestBuild = [bool]$TestRestoreFailures
    Artifacts = @($artifacts)
} | ConvertTo-Json -Depth 4 | Set-Content -Encoding UTF8 -LiteralPath (Join-Path $outputRoot "build-manifest.json")
