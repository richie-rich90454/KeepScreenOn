param(
    [string]$BuildDirectory = (Join-Path $PSScriptRoot '..\build\release'),
    [string]$OutputDirectory = (Join-Path $PSScriptRoot '..\build\packages'),
    [string]$Version = (Get-Content -Raw -LiteralPath (Join-Path $PSScriptRoot '..\VERSION')).Trim()
)

$ErrorActionPreference = 'Stop'
$buildRoot = [System.IO.Path]::GetFullPath($BuildDirectory)
$outputRoot = [System.IO.Path]::GetFullPath($OutputDirectory)
New-Item -ItemType Directory -Force -Path $outputRoot | Out-Null
& (Join-Path $PSScriptRoot 'Verify-Binaries.ps1') -BuildDirectory $buildRoot
Add-Type -AssemblyName System.IO.Compression.FileSystem
$artifacts = [System.Collections.Generic.List[object]]::new()

foreach ($edition in @('Lite', 'Full')) {
    foreach ($architecture in @('x86', 'x64')) {
        $executableName = "KeepScreenOn-$edition-$architecture.exe"
        $executable = Join-Path $buildRoot $executableName
        $binaryText = [System.Text.Encoding]::ASCII.GetString([System.IO.File]::ReadAllBytes($executable))
        if ($binaryText.Contains('--test-restore-failures')) {
            throw "Refusing to package an instrumented restore-test executable: $executableName"
        }
        $zipName = "KeepScreenOn-$edition-$architecture-v$Version.zip"
        $zipPath = Join-Path $outputRoot $zipName
        if (Test-Path -LiteralPath $zipPath) { Remove-Item -LiteralPath $zipPath }
        Compress-Archive -LiteralPath $executable -DestinationPath $zipPath -CompressionLevel Optimal

        $archive = [System.IO.Compression.ZipFile]::OpenRead($zipPath)
        try {
            $entries = @($archive.Entries)
            if ($entries.Count -ne 1 -or $entries[0].Name -ne $executableName) {
                throw "Unexpected contents in $zipName."
            }
            $roundTrip = Join-Path $outputRoot "$executableName.roundtrip"
            [System.IO.Compression.ZipFileExtensions]::ExtractToFile($entries[0], $roundTrip, $true)
            $sourceHash = (Get-FileHash -Algorithm SHA256 -LiteralPath $executable).Hash
            $roundTripHash = (Get-FileHash -Algorithm SHA256 -LiteralPath $roundTrip).Hash
            Remove-Item -LiteralPath $roundTrip
            if ($sourceHash -ne $roundTripHash) { throw "ZIP validation failed for $zipName." }
        } finally {
            $archive.Dispose()
        }

        $zipFile = Get-Item -LiteralPath $zipPath
        $artifacts.Add([pscustomobject]@{
            Name = $zipName
            Edition = $edition
            Architecture = $architecture
            SizeBytes = $zipFile.Length
            SHA256 = (Get-FileHash -Algorithm SHA256 -LiteralPath $zipPath).Hash
            ExecutableName = $executableName
            ExecutableSHA256 = $sourceHash
        })
    }
}

$artifacts | ConvertTo-Json -Depth 4 | Set-Content -Encoding UTF8 -LiteralPath (Join-Path $outputRoot 'release-package.json')
$checksumLines = foreach ($item in $artifacts) {
    "$($item.ExecutableSHA256)  $($item.ExecutableName)"
    "$($item.SHA256)  $($item.Name)"
}
$checksumLines | Set-Content -Encoding ascii -LiteralPath (Join-Path $outputRoot 'SHA256SUMS.txt')
$artifacts | Format-Table -AutoSize
