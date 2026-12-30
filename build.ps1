param(
    [string]$OutputDirectory = "build\lite"
)

$ErrorActionPreference = "Stop"
$projectRoot = $PSScriptRoot
$outputRoot = [System.IO.Path]::GetFullPath((Join-Path $projectRoot $OutputDirectory))
$programFilesX86 = [Environment]::GetEnvironmentVariable("ProgramFiles(x86)")
$kitsRoot = Join-Path $programFilesX86 "Windows Kits\10"
$sdkRoot = Join-Path $kitsRoot "Include"
$sdkVersion = Get-ChildItem -LiteralPath $sdkRoot -Directory |
    Sort-Object { [version]$_.Name } -Descending |
    Select-Object -First 1 -ExpandProperty Name

$compiler = (Get-Command clang-cl -ErrorAction Stop).Source
$linker = (Get-Command lld-link -ErrorAction Stop).Source
$includeRoot = Join-Path $sdkRoot $sdkVersion
$libRoot = Join-Path $kitsRoot "Lib\$sdkVersion\um"
$includeArgs = @(
    "/I$(Join-Path $includeRoot 'um')",
    "/I$(Join-Path $includeRoot 'shared')",
    "/I$(Join-Path $includeRoot 'ucrt')"
)

New-Item -ItemType Directory -Force -Path $outputRoot | Out-Null

function Invoke-CheckedTool {
    param(
        [string]$Path,
        [string[]]$Arguments
    )

    & $Path @Arguments
    if ($LASTEXITCODE -ne 0) {
        throw "Tool failed with exit code ${LASTEXITCODE}: $Path"
    }
}

function Build-Target {
    param(
        [string]$Architecture,
        [string]$Target,
        [string]$Machine,
        [string]$Subsystem,
        [string]$March
    )

    $objectPath = Join-Path $outputRoot "KeepScreenOn-$Architecture.obj"
    $executablePath = Join-Path $outputRoot "KeepScreenOn-Lite-$Architecture.exe"
    $compileArgs = @(
        "--target=$Target",
        "/nologo",
        "/c",
        "/TC",
        "/O1",
        "/GS-",
        "/Zl",
        "/W4"
    ) + $includeArgs + @("/Fo$objectPath")

    if ($March) {
        $compileArgs += "/clang:-march=$March"
    }
    $compileArgs += "KeepScreenOn.c"
    Invoke-CheckedTool $compiler $compileArgs

    $architectureLibRoot = Join-Path $libRoot $Machine
    $linkArgs = @(
        "/nologo",
        "/machine:$Machine",
        "/subsystem:windows,$Subsystem",
        "/osversion:$Subsystem",
        "/entry:WinMainCRTStartup",
        "/stack:8192",
        "/nodefaultlib",
        "/Brepro",
        "/out:$executablePath",
        $objectPath,
        (Join-Path $architectureLibRoot "kernel32.lib"),
        (Join-Path $architectureLibRoot "user32.lib"),
        (Join-Path $architectureLibRoot "gdi32.lib")
    )

    if ($Machine -eq "x86") {
        $linkArgs += @("/dynamicbase:no", "/nxcompat:no", "/safeseh:no")
    }
    Invoke-CheckedTool $linker $linkArgs
}

Build-Target "x86" "i686-pc-windows-msvc" "x86" "4.0" "i386"
Build-Target "x64" "x86_64-pc-windows-msvc" "x64" "5.2" ""

foreach ($architecture in @("x86", "x64")) {
    $executablePath = Join-Path $outputRoot "KeepScreenOn-Lite-$architecture.exe"
    $file = Get-Item -LiteralPath $executablePath
    $hash = Get-FileHash -Algorithm SHA256 -LiteralPath $executablePath
    [pscustomobject]@{
        Name = $file.Name
        Length = $file.Length
        SHA256 = $hash.Hash
    }
}
