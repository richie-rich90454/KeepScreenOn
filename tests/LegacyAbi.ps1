param([string]$OutputDirectory = (Join-Path $PSScriptRoot '..\build\abi'))

$ErrorActionPreference = 'Stop'
$projectRoot = [System.IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$outputRoot = [System.IO.Path]::GetFullPath($OutputDirectory)
$compiler = (Get-Command clang-cl -ErrorAction Stop).Source
$sdkRoot = Join-Path ([Environment]::GetEnvironmentVariable('ProgramFiles(x86)')) 'Windows Kits\10\Include'
$sdkVersion = Get-ChildItem -LiteralPath $sdkRoot -Directory |
    Where-Object { $_.Name -match '^\d+\.\d+\.\d+\.\d+$' } |
    Sort-Object { [version]$_.Name } -Descending |
    Select-Object -First 1 -ExpandProperty Name
if (-not $sdkVersion) { throw "No installed Windows SDK headers were found under $sdkRoot." }
$includeRoot = Join-Path $sdkRoot $sdkVersion
New-Item -ItemType Directory -Force -Path $outputRoot | Out-Null

$results = [System.Collections.Generic.List[object]]::new()
foreach ($architecture in @('x86', 'x64')) {
    $target = if ($architecture -eq 'x86') { 'i686-pc-windows-msvc' } else { 'x86_64-pc-windows-msvc' }
    $object = Join-Path $outputRoot "ProcessEntryAbi-$architecture.obj"
    $arguments = @(
        "--target=$target", '/nologo', '/c', '/TC', '/W4', '/WX', '/Zl',
        '/D_WIN32_WINNT=0x0400', '/D_WINVER=0x0400',
        "/I$(Join-Path $includeRoot 'um')",
        "/I$(Join-Path $includeRoot 'shared')",
        "/I$(Join-Path $includeRoot 'ucrt')",
        "/Fo$object", (Join-Path $PSScriptRoot 'ProcessEntryAbi.c')
    )
    & $compiler @arguments
    if ($LASTEXITCODE -ne 0) { throw "PROCESSENTRY32A ABI compile failed for $architecture." }
    $file = Get-Item -LiteralPath $object
    $results.Add([pscustomobject]@{
        Architecture = $architecture
        Target = $target
        ObjectBytes = $file.Length
        SHA256 = (Get-FileHash -Algorithm SHA256 -LiteralPath $object).Hash
    })
    Write-Output "PASS PROCESSENTRY32A layout and WINAPI type compile: $architecture"
}

foreach ($flags in @(@(0, 0), @(1, 1))) {
    $arguments = @(
        '--target=x86_64-pc-windows-msvc', '/nologo', '/TC', '/Zs',
        '/D_WIN32_WINNT=0x0400', '/D_WINVER=0x0400',
        "/DKEEPSCREENON_LITE=$($flags[0])", "/DKEEPSCREENON_FULL=$($flags[1])",
        "/I$(Join-Path $includeRoot 'um')",
        "/I$(Join-Path $includeRoot 'shared')",
        "/I$(Join-Path $includeRoot 'ucrt')",
        (Join-Path $projectRoot 'KeepScreenOn.c')
    )
    $diagnostic = & $compiler @arguments 2>&1 | Out-String
    $exitCode = $LASTEXITCODE
    if ($exitCode -eq 0 -or $diagnostic -notmatch 'Define exactly one of KEEPSCREENON_LITE=1 or KEEPSCREENON_FULL=1') {
        throw "Mutually exclusive edition flags were not rejected for Lite=$($flags[0]), Full=$($flags[1]).`n$diagnostic"
    }
}
Write-Output 'PASS mutually exclusive edition flag checks'

$manifest = [pscustomobject]@{
    Compiler = (& $compiler --version | Select-Object -First 1)
    WindowsSdk = $sdkVersion
    Results = @($results)
    EditionFlagExclusivity = 'Both disabled and both enabled were rejected at compile time.'
}
$manifest | ConvertTo-Json -Depth 4 | Set-Content -Encoding UTF8 -LiteralPath (Join-Path $outputRoot 'legacy-abi-validation.json')
