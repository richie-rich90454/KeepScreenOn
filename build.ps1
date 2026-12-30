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
$objectRoot = Join-Path $projectRoot "build\obj"
$programFilesX86 = [Environment]::GetEnvironmentVariable("ProgramFiles(x86)")
$kitsRoot = Join-Path $programFilesX86 "Windows Kits\10"
$sdkRoot = Join-Path $kitsRoot "Include"
$sdkVersion = Get-ChildItem -LiteralPath $sdkRoot -Directory |
    Where-Object { $_.Name -match '^\d+\.\d+\.\d+\.\d+$' } |
    Sort-Object { [version]$_.Name } -Descending |
    Select-Object -First 1 -ExpandProperty Name

if (-not $sdkVersion) { throw "No installed Windows 10 SDK headers were found under $sdkRoot." }
if ($TestRestoreFailures -and $Edition -ne 'Full') {
    throw "The restore-failure test hook is available only for a Full test build."
}
if ($TestRestoreFailures) {
    $releaseRoot = [System.IO.Path]::GetFullPath((Join-Path $projectRoot 'build\release'))
    $releasePrefix = $releaseRoot.TrimEnd([System.IO.Path]::DirectorySeparatorChar) + [System.IO.Path]::DirectorySeparatorChar
    if ($outputRoot.Equals($releaseRoot, [System.StringComparison]::OrdinalIgnoreCase) -or
        $outputRoot.StartsWith($releasePrefix, [System.StringComparison]::OrdinalIgnoreCase)) {
        throw "The restore-failure test build cannot write into build\release or its subdirectories."
    }
}
$compiler = (Get-Command clang-cl -ErrorAction Stop).Source
$linker = (Get-Command lld-link -ErrorAction Stop).Source
$resourceCompiler = $null
if ($Edition -ne 'Lite') {
    $resourceCompiler = (Get-Command llvm-rc -ErrorAction Stop).Source
}
$includeRoot = Join-Path $sdkRoot $sdkVersion
$libRoot = Join-Path $kitsRoot "Lib\$sdkVersion\um"
$includeArgs = @(
    "/I$(Join-Path $includeRoot 'um')",
    "/I$(Join-Path $includeRoot 'shared')",
    "/I$(Join-Path $includeRoot 'ucrt')"
)

New-Item -ItemType Directory -Force -Path $outputRoot | Out-Null
New-Item -ItemType Directory -Force -Path $objectRoot | Out-Null

function Invoke-CheckedTool {
    param([string]$Path, [string[]]$Arguments)
    & $Path @Arguments
    if ($LASTEXITCODE -ne 0) {
        throw "Tool failed with exit code ${LASTEXITCODE}: $Path"
    }
}

function Build-Target {
    param(
        [ValidateSet("Lite", "Full")][string]$BuildEdition,
        [ValidateSet("x86", "x64")][string]$BuildArchitecture
    )

    if ($BuildArchitecture -eq "x86") {
        $target = "i686-pc-windows-msvc"
        $machine = "x86"
        $subsystem = "4.0"
        $march = "i386"
    } else {
        $target = "x86_64-pc-windows-msvc"
        $machine = "x64"
        $subsystem = "5.2"
        $march = $null
    }
    $editionFlag = if ($BuildEdition -eq "Lite") { 1 } else { 0 }
    $fullFlag = if ($BuildEdition -eq "Full") { 1 } else { 0 }
    $trimFlag = if ($BuildEdition -eq "Lite" -and -not $SkipLiteWorkingSetTrim) { 1 } else { 0 }
    $stem = "KeepScreenOn-$BuildEdition-$BuildArchitecture"
    $objectPath = Join-Path $objectRoot "$stem.obj"
    $resourcePath = Join-Path $objectRoot "$stem.res"
    $executablePath = Join-Path $outputRoot "$stem.exe"
    $compileArgs = @(
        "--target=$target",
        "/nologo",
        "/c",
        "/TC",
        "/clang:-Oz",
        "/GS-",
        "/Zl",
        "/W4",
        "/WX",
        "/D_WIN32_WINNT=0x0400",
        "/D_WINVER=0x0400",
        "/D_WIN32_IE=0x0400",
        "/DKEEPSCREENON_LITE=$editionFlag",
        "/DKEEPSCREENON_FULL=$fullFlag",
        "/DKEEPSCREENON_TRIM_WORKING_SET=$trimFlag"
    ) + $includeArgs + @("/Fo$objectPath")
    if ($march) { $compileArgs += "/clang:-march=$march" }
    if ($TestRestoreFailures) { $compileArgs += "/DKEEPSCREENON_TEST_RESTORE_FAILURES=1" }
    $compileArgs += (Join-Path $projectRoot 'KeepScreenOn.c')
    Invoke-CheckedTool $compiler $compileArgs

    if ($BuildEdition -eq 'Full') {
        Push-Location -LiteralPath $projectRoot
        try {
            Invoke-CheckedTool $resourceCompiler @('/nologo', "/fo$resourcePath", 'KeepScreenOn.rc')
        } finally {
            Pop-Location
        }
    }

    $architectureLibRoot = Join-Path $libRoot $machine
    $stackReserve = if ($BuildEdition -eq "Lite") { 8192 } else { 65536 }
    $linkArgs = @(
        "/nologo",
        "/machine:$machine",
        "/subsystem:windows,$subsystem",
        "/osversion:$subsystem",
        "/entry:WinMainCRTStartup",
        "/stack:$stackReserve",
        "/nodefaultlib",
        "/Brepro",
        "/tsaware:no",
        "/out:$executablePath",
        $objectPath,
        (Join-Path $architectureLibRoot "kernel32.lib"),
        (Join-Path $architectureLibRoot "user32.lib")
    )
    if ($BuildEdition -eq 'Full') { $linkArgs += $resourcePath }
    if ($machine -eq "x86") {
        $linkArgs += @("/dynamicbase:no", "/nxcompat:no", "/safeseh:no")
    }
    Invoke-CheckedTool $linker $linkArgs
}

$editions = if ($Edition -eq "All") { @("Lite", "Full") } else { @($Edition) }
$architectures = if ($Architecture -eq "All") { @("x86", "x64") } else { @($Architecture) }
foreach ($buildEdition in $editions) {
    foreach ($buildArchitecture in $architectures) {
        Build-Target $buildEdition $buildArchitecture
    }
}

$artifacts = foreach ($buildEdition in $editions) {
    foreach ($buildArchitecture in $architectures) {
        $name = "KeepScreenOn-$buildEdition-$buildArchitecture.exe"
        $path = Join-Path $outputRoot $name
        $file = Get-Item -LiteralPath $path
        $hash = Get-FileHash -Algorithm SHA256 -LiteralPath $path
        [pscustomobject]@{
            Name = $name
            Length = $file.Length
            SHA256 = $hash.Hash
        }
    }
}

& (Join-Path $projectRoot "tests\Verify-Binaries.ps1") -BuildDirectory $outputRoot -Editions $editions -Architectures $architectures
if ($LASTEXITCODE -ne 0) { throw "PE validation failed." }

$artifacts | Format-Table -AutoSize
@{
    Compiler = (& $compiler --version | Select-Object -First 1)
    Linker = (& $linker --version | Select-Object -First 1)
    WindowsSdk = $sdkVersion
    LiteWorkingSetTrim = -not $SkipLiteWorkingSetTrim
    TestRestoreFailures = [bool]$TestRestoreFailures
    Artifacts = @($artifacts)
} | ConvertTo-Json -Depth 4 | Set-Content -Encoding UTF8 -LiteralPath (Join-Path $outputRoot "build-manifest.json")
