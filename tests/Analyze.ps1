param([string]$OutputDirectory = (Join-Path $PSScriptRoot '..\build\analysis'))

$ErrorActionPreference = 'Stop'
$projectRoot = [System.IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$outputRoot = [System.IO.Path]::GetFullPath($OutputDirectory)
$clang = (Get-Command clang -ErrorAction Stop).Source
$sdkRoot = Join-Path ([Environment]::GetEnvironmentVariable('ProgramFiles(x86)')) 'Windows Kits\10\Include'
$sdkVersion = Get-ChildItem -LiteralPath $sdkRoot -Directory |
    Where-Object { $_.Name -match '^\d+\.\d+\.\d+\.\d+$' } |
    Sort-Object { [version]$_.Name } -Descending |
    Select-Object -First 1 -ExpandProperty Name
$includeRoot = Join-Path $sdkRoot $sdkVersion
New-Item -ItemType Directory -Force -Path $outputRoot | Out-Null

foreach ($edition in @('Lite', 'Full')) {
    foreach ($architecture in @('x86', 'x64')) {
        $target = if ($architecture -eq 'x86') { 'i686-pc-windows-msvc' } else { 'x86_64-pc-windows-msvc' }
        $liteFlag = if ($edition -eq 'Lite') { 1 } else { 0 }
        $fullFlag = if ($edition -eq 'Full') { 1 } else { 0 }
        $report = Join-Path $outputRoot "KeepScreenOn-$edition-$architecture.plist"
        $arguments = @(
            '--analyze', "--target=$target", '-Werror',
            '-D_WIN32_WINNT=0x0400', '-D_WINVER=0x0400', '-D_WIN32_IE=0x0400',
            "-DKEEPSCREENON_LITE=$liteFlag", "-DKEEPSCREENON_FULL=$fullFlag",
            "-I$(Join-Path $includeRoot 'um')",
            "-I$(Join-Path $includeRoot 'shared')",
            "-I$(Join-Path $includeRoot 'ucrt')",
            '-Xanalyzer', '-analyzer-output=text',
            '-o', $report,
            (Join-Path $projectRoot 'KeepScreenOn.c')
        )
        & $clang @arguments
        if ($LASTEXITCODE -ne 0) { throw "Clang static analysis failed for $edition $architecture." }
        Write-Output "PASS Clang static analysis: $edition $architecture"
    }
}

& (Join-Path $PSScriptRoot 'LegacyAbi.ps1')
