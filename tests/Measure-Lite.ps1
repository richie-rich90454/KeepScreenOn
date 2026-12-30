param(
    [string]$BuildDirectory = (Join-Path $PSScriptRoot '..\build\release'),
    [string]$UntrimmedDirectory = (Join-Path $PSScriptRoot '..\build\untrimmed'),
    [string]$OutputDirectory = (Join-Path $PSScriptRoot '..\build\memory'),
    [int]$Trials = 10,
    [int]$CpuSampleMilliseconds = 1000
)

$ErrorActionPreference = 'Stop'
$root = [System.IO.Path]::GetFullPath((Join-Path $PSScriptRoot '..'))
$buildRoot = [System.IO.Path]::GetFullPath($BuildDirectory)
$untrimmedRoot = [System.IO.Path]::GetFullPath($UntrimmedDirectory)
$outputRoot = [System.IO.Path]::GetFullPath($OutputDirectory)
New-Item -ItemType Directory -Force -Path $outputRoot | Out-Null

Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
using System.Text;
public static class KeepScreenOnMeasureNative {
    [StructLayout(LayoutKind.Sequential)]
    public struct MemoryCounters {
        public uint Cb;
        public uint PageFaultCount;
        public UIntPtr PeakWorkingSetSize;
        public UIntPtr WorkingSetSize;
        public UIntPtr QuotaPeakPagedPoolUsage;
        public UIntPtr QuotaPagedPoolUsage;
        public UIntPtr QuotaPeakNonPagedPoolUsage;
        public UIntPtr QuotaNonPagedPoolUsage;
        public UIntPtr PagefileUsage;
        public UIntPtr PeakPagefileUsage;
    }
    [DllImport("psapi.dll", SetLastError=true)] public static extern bool GetProcessMemoryInfo(IntPtr process, out MemoryCounters counters, uint cb);
    [DllImport("user32.dll")] public static extern uint GetGuiResources(IntPtr process, uint flag);
    [DllImport("user32.dll")] public static extern IntPtr GetDlgItem(IntPtr window, int id);
    [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr window, uint message, IntPtr wParam, IntPtr lParam);
    [DllImport("user32.dll", CharSet=CharSet.Ansi)] public static extern int GetWindowText(IntPtr window, StringBuilder text, int count);
    [DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr window, int command);
    public static string Text(IntPtr window) {
        var text = new StringBuilder(256);
        GetWindowText(window, text, text.Capacity);
        return text.ToString();
    }
}
'@

function Get-ProcessCounters([System.Diagnostics.Process]$Process) {
    $Process.Refresh()
    $memory = New-Object KeepScreenOnMeasureNative+MemoryCounters
    $memory.Cb = [uint32][Runtime.InteropServices.Marshal]::SizeOf($memory)
    if (-not [KeepScreenOnMeasureNative]::GetProcessMemoryInfo($Process.Handle, [ref]$memory, $memory.Cb)) {
        throw "GetProcessMemoryInfo failed for process $($Process.Id)."
    }
    [pscustomobject]@{
        PrivateBytes = [uint64]$memory.PagefileUsage.ToUInt64()
        WorkingSetBytes = [uint64]$memory.WorkingSetSize.ToUInt64()
        PeakPrivateBytes = [uint64]$memory.PeakPagefileUsage.ToUInt64()
        PeakWorkingSetBytes = [uint64]$memory.PeakWorkingSetSize.ToUInt64()
        PageFaultCount = [uint64]$memory.PageFaultCount
        ProcessorTimeMilliseconds = $Process.TotalProcessorTime.TotalMilliseconds
        ThreadCount = $Process.Threads.Count
        HandleCount = $Process.HandleCount
        GdiObjects = [KeepScreenOnMeasureNative]::GetGuiResources($Process.Handle, 0)
        UserObjects = [KeepScreenOnMeasureNative]::GetGuiResources($Process.Handle, 1)
    }
}

function Measure-State([System.Diagnostics.Process]$Process, [int]$CpuMilliseconds) {
    $first = Get-ProcessCounters $Process
    Start-Sleep -Milliseconds $CpuMilliseconds
    $second = Get-ProcessCounters $Process
    $metrics = [ordered]@{}
    foreach ($metric in @('PrivateBytes', 'WorkingSetBytes', 'PeakPrivateBytes', 'PeakWorkingSetBytes', 'PageFaultCount', 'ThreadCount', 'HandleCount', 'GdiObjects', 'UserObjects')) {
        $values = @([double]$first.$metric, [double]$second.$metric)
        $metrics[$metric] = Get-Median $values
    }
    $cpuDelta = $second.ProcessorTimeMilliseconds - $first.ProcessorTimeMilliseconds
    $metrics.CpuPercent = [math]::Round(100.0 * $cpuDelta / $CpuMilliseconds / [Environment]::ProcessorCount, 4)
    [pscustomobject]@{ Metrics = [pscustomobject]$metrics; Samples = @($first, $second) }
}

function Get-WindowStatus([IntPtr]$Window) {
    $status = [KeepScreenOnMeasureNative]::GetDlgItem($Window, 2)
    return [KeepScreenOnMeasureNative]::Text($status)
}

function Invoke-Click([IntPtr]$Window) {
    [KeepScreenOnMeasureNative]::PostMessage($Window, 0x0111, [IntPtr]1, [IntPtr]::Zero) | Out-Null
}

function Measure-One([string]$Label, [string]$Architecture, [string]$Path, [int]$Trial) {
    $process = Start-Process -FilePath $Path -PassThru
    try {
        $window = [IntPtr]::Zero
        $deadline = [DateTime]::UtcNow.AddSeconds(8)
        do {
            $process.Refresh()
            if ($process.HasExited) { throw "$Label exited during startup." }
            $window = [IntPtr]$process.MainWindowHandle
            if ($window -ne [IntPtr]::Zero) { break }
            Start-Sleep -Milliseconds 50
        } while ([DateTime]::UtcNow -lt $deadline)
        if ($window -eq [IntPtr]::Zero) { throw "$Label did not create a main window." }
        [KeepScreenOnMeasureNative]::ShowWindow($window, 6) | Out-Null
        Start-Sleep -Seconds 2
        $idle = Measure-State $process $CpuSampleMilliseconds
        Invoke-Click $window
        $deadline = [DateTime]::UtcNow.AddSeconds(4)
        do {
            $status = Get-WindowStatus $window
            if ($status.Contains('On')) { break }
            Start-Sleep -Milliseconds 25
        } while ([DateTime]::UtcNow -lt $deadline)
        if (-not $status.Contains('On')) { throw "$Label did not report activation; got '$status'." }
        $active = Measure-State $process $CpuSampleMilliseconds
        Invoke-Click $window
        $deadline = [DateTime]::UtcNow.AddSeconds(4)
        do {
            $status = Get-WindowStatus $window
            if ($status.Contains('Off')) { break }
            Start-Sleep -Milliseconds 25
        } while ([DateTime]::UtcNow -lt $deadline)
        if (-not $status.Contains('Off')) { throw "$Label did not restore the Off state; got '$status'." }
        [pscustomobject]@{ Label = $Label; Architecture = $Architecture; Trial = $Trial; State = 'Idle'; Metrics = $idle.Metrics; Samples = $idle.Samples }
        [pscustomobject]@{ Label = $Label; Architecture = $Architecture; Trial = $Trial; State = 'Active'; Metrics = $active.Metrics; Samples = $active.Samples }
    } finally {
        if (-not $process.HasExited) {
            [KeepScreenOnMeasureNative]::PostMessage([IntPtr]$process.MainWindowHandle, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero) | Out-Null
            if (-not $process.WaitForExit(5000)) { Stop-Process -Id $process.Id -Force -ErrorAction SilentlyContinue }
        }
        $process.Dispose()
    }
}

function Get-Median([double[]]$Values) {
    $sorted = @($Values | Sort-Object)
    $middle = [int][math]::Floor($sorted.Count / 2)
    if (($sorted.Count % 2) -eq 1) { return [double]$sorted[$middle] }
    return ([double]$sorted[$middle - 1] + [double]$sorted[$middle]) / 2.0
}

$baselineNames = @{
    x86 = @{ Name = 'KeepScreenOn32.exe'; Hash = 'FB533C2892A495A38B98D21D8CC3A9D8AB1462B0A0A80589F6D93206587AD1F7' }
    x64 = @{ Name = 'KeepScreenOn64.exe'; Hash = '4E52F46577DE8A016FB2E039DECFB39411E46A6B046412CB77871CF852991AE7' }
}
$measurements = [System.Collections.Generic.List[object]]::new()
foreach ($architecture in @('x86', 'x64')) {
    $baseline = Join-Path $root $baselineNames[$architecture].Name
    $current = Join-Path $buildRoot "KeepScreenOn-Lite-$architecture.exe"
    if (-not (Test-Path -LiteralPath $baseline)) { throw "Original baseline executable is missing: $baseline" }
    if ((Get-FileHash -Algorithm SHA256 $baseline).Hash -ne $baselineNames[$architecture].Hash) {
        throw "Original baseline executable hash does not match BASELINE.md: $baseline"
    }
    if (-not (Test-Path -LiteralPath $current)) { throw "Current Lite executable is missing: $current" }
    $variants = @(@{ Label = 'Original'; Path = $baseline }, @{ Label = 'Lite'; Path = $current })
    $untrimmed = Join-Path $untrimmedRoot "KeepScreenOn-Lite-$architecture.exe"
    if (Test-Path -LiteralPath $untrimmed) { $variants += @{ Label = 'Lite-untrimmed'; Path = $untrimmed } }
    for ($trial = 1; $trial -le $Trials; ++$trial) {
        if (($trial % 2) -eq 0) { [array]::Reverse($variants) }
        foreach ($variant in $variants) {
            foreach ($row in (Measure-One $variant.Label $architecture $variant.Path $trial)) { $measurements.Add($row) }
        }
        if (($trial % 2) -eq 0) { [array]::Reverse($variants) }
    }
}

$metricNames = @('PrivateBytes', 'WorkingSetBytes', 'PeakPrivateBytes', 'PeakWorkingSetBytes', 'PageFaultCount', 'CpuPercent', 'ThreadCount', 'HandleCount', 'GdiObjects', 'UserObjects')
$summary = [System.Collections.Generic.List[object]]::new()
foreach ($group in ($measurements | Group-Object Label, Architecture, State)) {
    $first = $group.Group[0]
    $record = [ordered]@{ Label = $first.Label; Architecture = $first.Architecture; State = $first.State; Trials = $group.Count }
    foreach ($metric in $metricNames) {
        $values = @($group.Group | ForEach-Object { [double]$_.Metrics.$metric })
        $record["${metric}Median"] = Get-Median $values
        $record["${metric}Min"] = ($values | Measure-Object -Minimum).Minimum
        $record["${metric}Max"] = ($values | Measure-Object -Maximum).Maximum
    }
    $summary.Add([pscustomobject]$record)
}

$comparison = [System.Collections.Generic.List[object]]::new()
foreach ($architecture in @('x86', 'x64')) {
    foreach ($state in @('Idle', 'Active')) {
        $baselineRow = $summary | Where-Object { $_.Architecture -eq $architecture -and $_.Label -eq 'Original' -and $_.State -eq $state } | Select-Object -First 1
        $currentRow = $summary | Where-Object { $_.Architecture -eq $architecture -and $_.Label -eq 'Lite' -and $_.State -eq $state } | Select-Object -First 1
        foreach ($metric in $metricNames) {
            $baselineMax = [double]$baselineRow."${metric}Max"
            $currentMax = [double]$currentRow."${metric}Max"
            $comparison.Add([pscustomobject]@{
                Architecture = $architecture
                State = $state
                Metric = $metric
                OriginalMedian = $baselineRow."${metric}Median"
                OriginalMin = $baselineRow."${metric}Min"
                OriginalMax = $baselineMax
                LiteMedian = $currentRow."${metric}Median"
                LiteMin = $currentRow."${metric}Min"
                LiteMax = $currentMax
                WithinOriginalObservedMaximum = $currentMax -le $baselineMax
            })
        }
    }
}

$result = [pscustomobject]@{
    TimestampUtc = [DateTime]::UtcNow.ToString('o')
    Host = [Environment]::OSVersion.VersionString
    LogicalProcessors = [Environment]::ProcessorCount
    TrialsPerVariantAndArchitecture = $Trials
    CpuSampleMilliseconds = $CpuSampleMilliseconds
    Baseline = $baselineNames
    Summary = @($summary)
    Comparison = @($comparison)
    Raw = @($measurements)
}
$result | ConvertTo-Json -Depth 8 | Set-Content -Encoding UTF8 -LiteralPath (Join-Path $outputRoot 'lite-measurements.json')
$summary | Format-Table -AutoSize
$comparison | Where-Object { $_.Metric -in @('PrivateBytes', 'WorkingSetBytes', 'PeakPrivateBytes', 'PeakWorkingSetBytes', 'CpuPercent') } | Format-Table -AutoSize
Write-Output "Report: $(Join-Path $outputRoot 'lite-measurements.json')"
