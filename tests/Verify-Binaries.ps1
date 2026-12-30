param(
    [Parameter(Mandatory = $true)][string]$BuildDirectory,
    [string[]]$Editions = @('Lite', 'Full'),
    [string[]]$Architectures = @('x86', 'x64')
)

$ErrorActionPreference = 'Stop'
$root = [System.IO.Path]::GetFullPath($BuildDirectory)
$readobj = (Get-Command llvm-readobj -ErrorAction Stop).Source
$report = [System.Collections.Generic.List[object]]::new()

function Assert-Pe([bool]$condition, [string]$message) {
    if (-not $condition) { throw $message }
}

foreach ($edition in $Editions) {
    foreach ($architecture in $Architectures) {
        $name = "KeepScreenOn-$edition-$architecture.exe"
        $path = Join-Path $root $name
        Assert-Pe (Test-Path -LiteralPath $path) "Missing executable $path"
        $inspection = & $readobj --file-headers --sections --coff-imports $path 2>&1 | Out-String
        if ($LASTEXITCODE -ne 0) { throw "llvm-readobj failed for $name.`n$inspection" }

        $expectedMachine = if ($architecture -eq 'x86') { 'IMAGE_FILE_MACHINE_I386' } else { 'IMAGE_FILE_MACHINE_AMD64' }
        $expectedOs = if ($architecture -eq 'x86') { '4.0' } else { '5.2' }
        $expectedStack = if ($edition -eq 'Lite') { 8192 } else { 65536 }
        $expectedMagic = if ($architecture -eq 'x86') { '0x10B' } else { '0x20B' }
        $machine = [regex]::Match($inspection, 'Machine:\s+(IMAGE_FILE_MACHINE_[A-Z0-9_]+)').Groups[1].Value
        $magic = [regex]::Match($inspection, 'Magic:\s+(0x[0-9A-Fa-f]+)').Groups[1].Value
        $entry = [regex]::Match($inspection, 'AddressOfEntryPoint:\s+0x([0-9A-Fa-f]+)').Groups[1].Value
        $osMajor = [regex]::Match($inspection, 'MajorOperatingSystemVersion:\s+(\d+)').Groups[1].Value
        $osMinor = [regex]::Match($inspection, 'MinorOperatingSystemVersion:\s+(\d+)').Groups[1].Value
        $subMajor = [regex]::Match($inspection, 'MajorSubsystemVersion:\s+(\d+)').Groups[1].Value
        $subMinor = [regex]::Match($inspection, 'MinorSubsystemVersion:\s+(\d+)').Groups[1].Value
        $subsystem = [regex]::Match($inspection, 'Subsystem:\s+(IMAGE_SUBSYSTEM_[A-Z0-9_]+)').Groups[1].Value
        $stack = [regex]::Match($inspection, 'SizeOfStackReserve:\s+(\d+)').Groups[1].Value
        Assert-Pe ($machine -eq $expectedMachine) "$name has unexpected PE machine $machine."
        Assert-Pe ($magic -eq $expectedMagic) "$name has optional-header magic $magic, expected $expectedMagic."
        Assert-Pe ($entry -and [Convert]::ToInt64($entry, 16) -gt 0) "$name has no executable entry point."
        Assert-Pe ($subsystem -eq 'IMAGE_SUBSYSTEM_WINDOWS_GUI') "$name is not a GUI-subsystem executable."
        Assert-Pe ("$osMajor.$osMinor" -eq $expectedOs) "$name has OS version $osMajor.$osMinor, expected $expectedOs."
        Assert-Pe ("$subMajor.$subMinor" -eq $expectedOs) "$name has subsystem version $subMajor.$subMinor, expected $expectedOs."
        Assert-Pe ([int]$stack -eq $expectedStack) "$name has stack reserve $stack, expected $expectedStack."

        $importBlocks = @([regex]::Matches($inspection, '(?ms)^Import \{(.*?)^\}'))
        $imports = @($importBlocks | ForEach-Object { [regex]::Match($_.Groups[1].Value, '(?m)^\s*Name:\s+([^\s]+)').Groups[1].Value.ToLowerInvariant() } | Sort-Object -Unique)
        $importSymbols = @($importBlocks | ForEach-Object { [regex]::Matches($_.Groups[1].Value, '(?m)^\s*Symbol:\s+([^\s]+)') } | ForEach-Object { $_.Groups[1].Value } | Sort-Object -Unique)
        $sections = @([regex]::Matches($inspection, '(?m)^\s*Name:\s+(\.[A-Za-z0-9_]+)(?:\s|$)') | ForEach-Object { $_.Groups[1].Value } | Sort-Object -Unique)
        foreach ($dll in $imports) {
            Assert-Pe (@('kernel32.dll', 'user32.dll') -contains $dll) "$name unexpectedly imports $dll."
        }
        Assert-Pe ($imports -contains 'kernel32.dll' -and $imports -contains 'user32.dll') "$name is missing a core Win32 DLL import."
        Assert-Pe ($inspection -notmatch '(?i)(msvcrt|ucrtbase|vcruntime|msvcp|mscoree|clr\.dll)') "$name imports a CRT or managed runtime."
        foreach ($optionalApi in @('SetThreadExecutionState', 'GetSystemPowerStatus', 'CreateToolhelp32Snapshot', 'Process32First', 'Process32Next', 'Shell_NotifyIconA', 'QueryFullProcessImageNameA', 'GetModuleBaseNameA', 'AttachConsole', 'AllocConsole')) {
            Assert-Pe (-not ($importSymbols | Where-Object { $_ -ieq $optionalApi })) "$name statically imports optional API $optionalApi; it must be resolved dynamically."
        }
        if ($edition -eq 'Full') {
            Assert-Pe ($sections -contains '.rsrc') "$name is missing the application resource section."
            $resources = & $readobj --coff-resources $path 2>&1 | Out-String
            if ($LASTEXITCODE -ne 0) { throw "Resource inspection failed for $name.`n$resources" }
            Assert-Pe ($resources -match '(?m)^\s*Type: ICON \(ID 3\)') "$name does not contain an RT_ICON resource."
            Assert-Pe ($resources -match '(?m)^\s*Type: GROUP_ICON \(ID 14\)') "$name does not contain an RT_GROUP_ICON resource."
        } else {
            Assert-Pe (-not ($sections -contains '.rsrc')) "$name retained the unused Full icon resource in the Lite image."
        }

        $bytes = [System.IO.File]::ReadAllBytes($path)
        $ascii = [System.Text.Encoding]::ASCII.GetString($bytes)
        if ($edition -eq 'Lite') {
            $usesCustomIcon = @($importSymbols | Where-Object { $_ -ieq 'LoadIconA' }).Count -gt 0
            Assert-Pe (-not $usesCustomIcon) "$name loads the custom icon in the memory-limited Lite UI."
            foreach ($fullOnly in @('--on', '--process-name', 'Shell_NotifyIconA', 'CreateToolhelp32Snapshot', 'Custom minutes', 'QueryFullProcessImageNameA', 'GetModuleBaseNameA')) {
                Assert-Pe (-not $ascii.Contains($fullOnly)) "$name retained Full-only string '$fullOnly'."
            }
        } else {
            $usesCustomIcon = @($importSymbols | Where-Object { $_ -ieq 'LoadIconA' }).Count -gt 0
            Assert-Pe $usesCustomIcon "$name is missing the Full edition's native application icon."
            foreach ($required in @('--on', '--process-name', 'Shell_NotifyIconA', 'CreateToolhelp32Snapshot', 'Custom minutes', 'QueryFullProcessImageNameA', 'GetModuleBaseNameA')) {
                Assert-Pe ($ascii.Contains($required)) "$name is missing expected Full string '$required'."
            }
        }

        $file = Get-Item -LiteralPath $path
        $hash = Get-FileHash -Algorithm SHA256 -LiteralPath $path
        $record = [pscustomobject]@{
            Name = $name
            Edition = $edition
            Architecture = $architecture
            Machine = $machine
            OptionalHeaderMagic = $magic
            OperatingSystemVersion = "$osMajor.$osMinor"
            SubsystemVersion = "$subMajor.$subMinor"
            Subsystem = $subsystem
            StackReserveBytes = [int]$stack
            EntryPointRva = "0x$entry"
            Imports = $imports
            ImportedFunctions = $importSymbols
            Sections = $sections
            SizeBytes = $file.Length
            SHA256 = $hash.Hash
        }
        $report.Add($record)
        Write-Output "PASS $name PE/import/string validation ($($file.Length) bytes, $($hash.Hash))"
    }
}

$report | ConvertTo-Json -Depth 5 | Set-Content -Encoding UTF8 -LiteralPath (Join-Path $root 'pe-validation.json')
