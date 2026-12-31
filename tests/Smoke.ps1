param(
    [string]$BuildDirectory = (Join-Path $PSScriptRoot '..\build\release'),
    [int]$TimedWaitSeconds = 70
)

$ErrorActionPreference = 'Stop'
$buildRoot = [System.IO.Path]::GetFullPath($BuildDirectory)
$tempRoot = Join-Path $buildRoot 'test-output'
New-Item -ItemType Directory -Force -Path $tempRoot | Out-Null

Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
public static class KeepScreenOnNativeTest {
    [DllImport("user32.dll", CharSet=CharSet.Ansi)] public static extern IntPtr GetDlgItem(IntPtr window, int id);
    [DllImport("user32.dll", CharSet=CharSet.Ansi)] public static extern IntPtr SendMessage(IntPtr window, uint message, IntPtr wParam, IntPtr lParam);
    [DllImport("user32.dll", CharSet=CharSet.Ansi)] public static extern bool PostMessage(IntPtr window, uint message, IntPtr wParam, IntPtr lParam);
    [DllImport("user32.dll", CharSet=CharSet.Ansi)] public static extern int GetWindowText(IntPtr window, System.Text.StringBuilder text, int count);
    [DllImport("user32.dll", CharSet=CharSet.Ansi)] public static extern bool GetWindowRect(IntPtr window, out RECT rect);
    [DllImport("user32.dll", CharSet=CharSet.Ansi)] public static extern bool GetClientRect(IntPtr window, out RECT rect);
    [DllImport("user32.dll", CharSet=CharSet.Ansi)] public static extern int GetWindowLong(IntPtr window, int index);
    [DllImport("user32.dll", CharSet=CharSet.Ansi)] public static extern bool SetWindowPos(IntPtr window, IntPtr after, int x, int y, int width, int height, uint flags);
    [DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr window, int command);
    [StructLayout(LayoutKind.Sequential)] public struct RECT { public int Left; public int Top; public int Right; public int Bottom; }
    public static string Text(IntPtr window) {
        var text = new System.Text.StringBuilder(256);
        GetWindowText(window, text, text.Capacity);
        return text.ToString();
    }
}
'@

function Assert-True([bool]$Condition, [string]$Message) {
    if (-not $Condition) { throw $Message }
}

function Invoke-Cli([string]$Executable, [string[]]$Arguments, [int]$TimeoutSeconds = 15) {
    $stem = [guid]::NewGuid().ToString('N')
    $stdout = Join-Path $tempRoot "$stem.out"
    $stderr = Join-Path $tempRoot "$stem.err"
    $process = Start-Process -FilePath $Executable -ArgumentList $Arguments -RedirectStandardOutput $stdout -RedirectStandardError $stderr -PassThru
    if (-not $process.WaitForExit($TimeoutSeconds * 1000)) {
        Stop-Process -Id $process.Id -Force -ErrorAction SilentlyContinue
        throw "CLI timed out: $($Arguments -join ' ')"
    }
    $process.Refresh()
    [pscustomobject]@{
        ExitCode = $process.ExitCode
        Output = if (Test-Path -LiteralPath $stdout) { Get-Content -Raw -LiteralPath $stdout } else { '' }
        Error = if (Test-Path -LiteralPath $stderr) { Get-Content -Raw -LiteralPath $stderr } else { '' }
        Id = $process.Id
    }
}

function Start-Gui([string]$Executable) {
    $process = Start-Process -FilePath $Executable -PassThru
    $deadline = [DateTime]::UtcNow.AddSeconds(8)
    do {
        $process.Refresh()
        if ($process.HasExited) { throw "GUI exited during startup: $Executable ($($process.ExitCode))" }
        if ($process.MainWindowHandle -ne 0) { return $process }
        Start-Sleep -Milliseconds 100
    } while ([DateTime]::UtcNow -lt $deadline)
    Stop-Process -Id $process.Id -Force -ErrorAction SilentlyContinue
    throw "No main window appeared: $Executable"
}

function Wait-GuiText([IntPtr]$Window, [int]$ControlId, [string]$Expected, [int]$TimeoutSeconds = 3) {
    $control = [KeepScreenOnNativeTest]::GetDlgItem($Window, $ControlId)
    $deadline = [DateTime]::UtcNow.AddSeconds($TimeoutSeconds)
    do {
        $actual = [KeepScreenOnNativeTest]::Text($control)
        if ($actual.Contains($Expected)) { return $actual }
        Start-Sleep -Milliseconds 50
    } while ([DateTime]::UtcNow -lt $deadline)
    throw "Control $ControlId did not show '$Expected'; actual text was '$actual'."
}

function Assert-LiteCredit([IntPtr]$Window, [string]$State) {
    $credit = [KeepScreenOnNativeTest]::GetDlgItem($Window, 3)
    $style = [KeepScreenOnNativeTest]::GetWindowLong($credit, -16)
    Assert-True ($credit -ne [IntPtr]::Zero) "Lite credit control disappeared in $State."
    Assert-True (($style -band 0x10000000) -ne 0) "Lite credit is not visible in $State."
    Assert-True ([KeepScreenOnNativeTest]::Text($credit) -eq 'KeepScreenOn by richie-rich90454 written in 2026') "Lite credit text changed in $State."
}

function Click-Action([IntPtr]$Window) {
    # Post WM_COMMAND so a timed or indefinite request can enter its nested
    # message-aware wait without blocking the test process in SendMessage.
    Post-Command $Window 1
}

function Post-Command([IntPtr]$Window, [int]$ControlId) {
    [KeepScreenOnNativeTest]::PostMessage($Window, 0x0111, [IntPtr]$ControlId, [IntPtr]::Zero) | Out-Null
}

function Test-GuiPair([string]$Name, [string]$FirstPath, [string]$SecondPath) {
    $instances = [System.Collections.Generic.List[object]]::new()
    try {
        $first = Start-Gui $FirstPath
        $instances.Add($first)
        $second = Start-Gui $SecondPath
        $instances.Add($second)
        $firstWindow = [IntPtr]$first.MainWindowHandle
        $secondWindow = [IntPtr]$second.MainWindowHandle
        Wait-GuiText $firstWindow 2 'Status: Off' | Out-Null
        Wait-GuiText $secondWindow 2 'Status: Off' | Out-Null

        Click-Action $firstWindow
        Wait-GuiText $firstWindow 2 $(if ($FirstPath -like '*Full*') { 'Display and system awake' } else { 'Status: On' }) | Out-Null
        Wait-GuiText $secondWindow 2 'Status: On (another instance)' | Out-Null
        Click-Action $secondWindow
        Wait-GuiText $firstWindow 2 'Status: Off' | Out-Null
        Wait-GuiText $secondWindow 2 'Status: Off' | Out-Null

        Click-Action $secondWindow
        Wait-GuiText $secondWindow 2 $(if ($SecondPath -like '*Full*') { 'Display and system awake' } else { 'Status: On' }) | Out-Null
        Wait-GuiText $firstWindow 2 'Status: On (another instance)' | Out-Null
        Click-Action $firstWindow
        Wait-GuiText $firstWindow 2 'Status: Off' | Out-Null
        Wait-GuiText $secondWindow 2 'Status: Off' | Out-Null

        Click-Action $firstWindow
        Wait-GuiText $firstWindow 2 $(if ($FirstPath -like '*Full*') { 'Display and system awake' } else { 'Status: On' }) | Out-Null
        $second.CloseMainWindow() | Out-Null
        Assert-True ($second.WaitForExit(5000)) "$Name remote peer did not close cleanly."
        $second.Refresh()
        Assert-True ($second.ExitCode -eq 0) "$Name remote peer returned a failure exit code."
        $instances.Remove($second) | Out-Null

        $second = Start-Gui $SecondPath
        $instances.Add($second)
        $secondWindow = [IntPtr]$second.MainWindowHandle
        Wait-GuiText $secondWindow 2 'Status: On (another instance)' | Out-Null
        Click-Action $secondWindow
        Wait-GuiText $firstWindow 2 'Status: Off' | Out-Null
        Wait-GuiText $secondWindow 2 'Status: Off' | Out-Null

        $passed.Add("$Name shared state, forwarded toggles, and late-join sync")
    } finally {
        foreach ($instance in $instances) {
            if (-not $instance.HasExited) {
                $window = [IntPtr]$instance.MainWindowHandle
                if ($window -ne [IntPtr]::Zero) {
                    [KeepScreenOnNativeTest]::PostMessage($window, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero) | Out-Null
                }
                if (-not $instance.WaitForExit(5000)) {
                    Stop-Process -Id $instance.Id -Force -ErrorAction SilentlyContinue
                }
            }
        }
    }
}

function Wait-GuiGroupStatus([IntPtr[]]$Windows, [string[]]$Expected, [string]$Stage) {
    $deadline = [DateTime]::UtcNow.AddSeconds(5)
    $stableSince = $null
    do {
        $actual = @($Windows | ForEach-Object {
            $control = [KeepScreenOnNativeTest]::GetDlgItem($_, 2)
            [KeepScreenOnNativeTest]::Text($control)
        })
        $matches = $true
        for ($i = 0; $i -lt $Expected.Length; $i++) {
            if ($actual[$i] -ne $Expected[$i]) { $matches = $false; break }
        }
        if ($matches) {
            if ($null -eq $stableSince) { $stableSince = [DateTime]::UtcNow }
            elseif (([DateTime]::UtcNow - $stableSince).TotalMilliseconds -ge 200) { return }
        } else { $stableSince = $null }
        Start-Sleep -Milliseconds 30
    } while ([DateTime]::UtcNow -lt $deadline)
    throw "$Stage failed. Expected=[$($Expected -join '; ')]; actual=[$($actual -join '; ')]"
}

function Test-GuiGroup([string]$Name, [string[]]$Paths) {
    $instances = [System.Collections.Generic.List[object]]::new()
    try {
        foreach ($path in $Paths) { $instances.Add((Start-Gui $path)) }
        $windows = @($instances | ForEach-Object { [IntPtr]$_.MainWindowHandle })
        $off = @('Status: Off') * $windows.Count
        Wait-GuiGroupStatus $windows $off "$Name initial Off state"

        for ($owner = 0; $owner -lt $windows.Count; $owner++) {
            $remote = ($owner + 1) % $windows.Count
            $active = @('Status: On (another instance)') * $windows.Count
            $active[$owner] = if ($Paths[$owner] -like '*Full*') { 'Status: Display and system awake' } else { 'Status: On' }
            Click-Action $windows[$owner]
            Wait-GuiGroupStatus $windows $active "$Name owner $owner activation"
            Click-Action $windows[$remote]
            Wait-GuiGroupStatus $windows $off "$Name forwarded toggle from instance $remote"
        }
        $passed.Add("$Name four-way shared status and forwarded toggles")
    } finally {
        foreach ($instance in $instances) {
            if (-not $instance.HasExited) {
                $window = [IntPtr]$instance.MainWindowHandle
                if ($window -ne [IntPtr]::Zero) {
                    [KeepScreenOnNativeTest]::PostMessage($window, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero) | Out-Null
                }
                if (-not $instance.WaitForExit(5000)) {
                    Stop-Process -Id $instance.Id -Force -ErrorAction SilentlyContinue
                }
            }
        }
    }
}

$passed = [System.Collections.Generic.List[string]]::new()
$liteX86 = Join-Path $buildRoot 'KeepScreenOn-Lite-x86.exe'
$liteX64 = Join-Path $buildRoot 'KeepScreenOn-Lite-x64.exe'
$fullX86 = Join-Path $buildRoot 'KeepScreenOn-Full-x86.exe'
$fullX64 = Join-Path $buildRoot 'KeepScreenOn-Full-x64.exe'
foreach ($path in @($liteX86, $liteX64, $fullX86, $fullX64)) {
    Assert-True (Test-Path -LiteralPath $path) "Missing executable: $path"
}

$compiler = (Get-Command clang-cl -ErrorAction Stop).Source
$linker = (Get-Command lld-link -ErrorAction Stop).Source
$sdkRoot = Join-Path ([Environment]::GetEnvironmentVariable('ProgramFiles(x86)')) 'Windows Kits\10\Include'
$sdkVersion = Get-ChildItem -LiteralPath $sdkRoot -Directory | Where-Object { $_.Name -match '^\d+\.\d+\.\d+\.\d+$' } | Sort-Object { [version]$_.Name } -Descending | Select-Object -First 1 -ExpandProperty Name
$targetObject = Join-Path $tempRoot 'KeepScreenOnTestTarget.obj'
$targetExecutable = Join-Path $tempRoot 'KeepScreenOnTestTarget.exe'
$targetCompile = @(
    '--target=x86_64-pc-windows-msvc', '/nologo', '/c', '/TC', '/O1', '/GS-', '/Zl', '/W4', '/WX',
    "/I$(Join-Path $sdkRoot "$sdkVersion\um")", "/I$(Join-Path $sdkRoot "$sdkVersion\shared")", "/I$(Join-Path $sdkRoot "$sdkVersion\ucrt")",
    "/Fo$targetObject", (Join-Path $PSScriptRoot 'ProcessTarget.c')
)
& $compiler @targetCompile
if ($LASTEXITCODE -ne 0) { throw 'Failed to compile the process-target test helper.' }
$kitsLibRoot = Join-Path ([Environment]::GetEnvironmentVariable('ProgramFiles(x86)')) 'Windows Kits\10\Lib'
$kernel32Lib = Join-Path $kitsLibRoot "$sdkVersion\um\x64\kernel32.lib"
$targetLink = @('/nologo', '/machine:x64', '/subsystem:windows,5.2', '/osversion:5.2', '/entry:KeepScreenOnTestTargetStartup', '/nodefaultlib', "/out:$targetExecutable", $targetObject, $kernel32Lib)
& $linker @targetLink
if ($LASTEXITCODE -ne 0) { throw 'Failed to link the process-target test helper.' }

$help = Invoke-Cli $fullX64 @('--help')
Assert-True ($help.ExitCode -eq 0 -and $help.Output.Contains('--process-name')) 'Full --help failed.'
$passed.Add('Full CLI help')
$helpX86 = Invoke-Cli $fullX86 @('--help')
Assert-True ($helpX86.ExitCode -eq 0 -and $helpX86.Output.Contains('--process-name')) 'Full x86 --help failed.'
$passed.Add('Full x86 CLI startup')

$status = Invoke-Cli $fullX64 @('--status')
Assert-True ($status.ExitCode -eq 0 -and $status.Output.Contains('No Full CLI request')) 'Inactive CLI status failed.'
$passed.Add('Full CLI status')

$bad = Invoke-Cli $fullX64 @('--on', '--minutes', '0')
Assert-True ($bad.ExitCode -eq 2 -and $bad.Output.Contains('--minutes')) 'Invalid CLI duration was not rejected.'
$passed.Add('CLI validation and exit code')

$invalidPid = Invoke-Cli $fullX64 @('--on', '--pid', '4294967295')
Assert-True ($invalidPid.ExitCode -eq 5) 'Invalid process ID was not rejected.'
$passed.Add('Invalid process ID')
$missingName = Invoke-Cli $fullX64 @('--on', '--process-name', 'KeepScreenOnMissingProcess.exe')
Assert-True ($missingName.ExitCode -eq 5 -and $missingName.Output.Contains('No matching process')) 'A missing process name was not rejected clearly.'
$passed.Add('Missing process name')

$ownerOut = Join-Path $tempRoot 'cli-owner.out'
$owner = Start-Process -FilePath $fullX64 -ArgumentList @('--on') -RedirectStandardOutput $ownerOut -PassThru
Start-Sleep -Milliseconds 400
$status = Invoke-Cli $fullX64 @('--status')
Assert-True ($status.Output.Contains('request is active')) 'CLI status did not find the active owner.'
$cancel = Invoke-Cli $fullX64 @('--off')
Assert-True ($cancel.ExitCode -eq 0 -and $cancel.Output.Contains('Cancellation requested')) 'CLI --off failed.'
Assert-True ($owner.WaitForExit(5000)) 'CLI owner did not exit after --off.'
$owner.Refresh()
Assert-True ($owner.ExitCode -eq 0) 'CLI owner exited unsuccessfully after cancellation.'
$passed.Add('CLI activation, status, and cancellation')

$systemOwnerOut = Join-Path $tempRoot 'cli-system-only.out'
$systemOwner = Start-Process -FilePath $fullX64 -ArgumentList @('--on', '--system-only') -RedirectStandardOutput $systemOwnerOut -PassThru
Start-Sleep -Milliseconds 400
$systemCancel = Invoke-Cli $fullX64 @('--off')
Assert-True ($systemCancel.ExitCode -eq 0 -and $systemOwner.WaitForExit(5000)) 'System-only CLI request did not cancel cleanly.'
$passed.Add('CLI system-only mode')

$acOwnerOut = Join-Path $tempRoot 'cli-ac.out'
$acOwner = Start-Process -FilePath $fullX64 -ArgumentList @('--on', '--ac') -RedirectStandardOutput $acOwnerOut -PassThru
Start-Sleep -Milliseconds 500
$acStatus = Invoke-Cli $fullX64 @('--status')
if ($acOwner.HasExited) {
    $acOwner.Refresh()
    Assert-True ($acOwner.ExitCode -eq 3) 'AC-aware request failed for an unexpected reason.'
    Assert-True ((Get-Content -Raw $acOwnerOut).Contains('AC-aware mode is unavailable')) 'AC-aware failure was not explained.'
    $passed.Add('AC-aware mode reports unavailable/unknown host state')
} else {
    Assert-True ($acStatus.Output.Contains('request is active')) 'AC-aware CLI request did not stay active.'
    $acCancel = Invoke-Cli $fullX64 @('--off')
    Assert-True ($acCancel.ExitCode -eq 0 -and $acOwner.WaitForExit(5000)) 'AC-aware CLI request did not cancel cleanly.'
    $passed.Add('AC-aware request activation on the host power source')
}

$target = Start-Process -FilePath $targetExecutable -ArgumentList @('--delay=2000') -PassThru
$bound = Invoke-Cli $fullX64 @('--on', '--pid', [string]$target.Id) 10
Assert-True ($bound.ExitCode -eq 0 -and $bound.Output.Contains('request active') -and $bound.Output.Contains('request ended')) 'PID-bound request did not end with its target.'
$passed.Add('PID-bound process termination')

$nameTargetOne = Start-Process -FilePath $targetExecutable -ArgumentList @('--delay=2000') -PassThru
$nameTargetTwo = Start-Process -FilePath $targetExecutable -ArgumentList @('--delay=5000') -PassThru
$nameTimer = [Diagnostics.Stopwatch]::StartNew()
$nameBound = Invoke-Cli $fullX64 @('--on', '--process-name', 'KeepScreenOnTestTarget.exe') 12
$nameTimer.Stop()
Assert-True ($nameBound.ExitCode -eq 0 -and $nameBound.Output.Contains('request ended')) 'Process-name monitoring did not wait for the captured matches.'
Assert-True ($nameTimer.Elapsed.TotalSeconds -ge 4) 'Process-name monitoring ended before its last matching process exited.'
$passed.Add('Process-name monitoring with multiple matches')
$x86NameTarget = Start-Process -FilePath $targetExecutable -ArgumentList @('--delay=1200') -PassThru
$x86NameBound = Invoke-Cli $fullX86 @('--on', '--process-name', 'KeepScreenOnTestTarget.exe') 8
Assert-True ($x86NameBound.ExitCode -eq 0 -and $x86NameBound.Output.Contains('request ended')) 'Full x86 process-name monitoring failed.'
$passed.Add('Full x86 process-name monitoring')

foreach ($testCase in @(
    @{ Name = 'Lite x86'; Path = $liteX86; Full = $false },
    @{ Name = 'Lite x64'; Path = $liteX64; Full = $false },
    @{ Name = 'Full x86'; Path = $fullX86; Full = $true },
    @{ Name = 'Full x64'; Path = $fullX64; Full = $true }
)) {
    $process = Start-Gui $testCase.Path
    $window = [IntPtr]$process.MainWindowHandle
    $button = [KeepScreenOnNativeTest]::GetDlgItem($window, 1)
    $statusControl = [KeepScreenOnNativeTest]::GetDlgItem($window, 2)
    Assert-True ([KeepScreenOnNativeTest]::Text($button) -eq 'Turn On') "$($testCase.Name) did not start Off."
    if (-not $testCase.Full) {
        $credit = [KeepScreenOnNativeTest]::GetDlgItem($window, 3)
        Assert-True (([KeepScreenOnNativeTest]::GetWindowLong($statusControl, -16) -band 1) -ne 0) 'Lite status text is not centered.'
        Assert-True (([KeepScreenOnNativeTest]::GetWindowLong($statusControl, -16) -band 0x200) -ne 0) 'Lite status text is not vertically centered.'
        Assert-True (([KeepScreenOnNativeTest]::GetWindowLong($credit, -16) -band 1) -ne 0) 'Lite credit text is not centered.'
        Assert-True (([KeepScreenOnNativeTest]::GetWindowLong($credit, -16) -band 0x200) -ne 0) 'Lite credit text is not vertically centered.'
        Assert-LiteCredit $window 'startup'
        $passed.Add('Lite centered status and always-visible 2026 credit')
    }
    if ($testCase.Full) {
        $duration = [KeepScreenOnNativeTest]::GetDlgItem($window, 11)
        $customMinutes = [KeepScreenOnNativeTest]::GetDlgItem($window, 12)
        [KeepScreenOnNativeTest]::SendMessage($customMinutes, 0x00B1, [IntPtr]::Zero, [IntPtr](-1)) | Out-Null
        [KeepScreenOnNativeTest]::SendMessage($customMinutes, 0x0102, [IntPtr][int][char]'7', [IntPtr]1) | Out-Null
        [KeepScreenOnNativeTest]::SendMessage($duration, 0x014E, [IntPtr]7, [IntPtr]::Zero) | Out-Null
        Click-Action $window
        Wait-GuiText $window 2 '7 min left' | Out-Null
        Click-Action $window
        Wait-GuiText $window 2 'Status: Off' | Out-Null
        [KeepScreenOnNativeTest]::SendMessage($duration, 0x014E, [IntPtr]0, [IntPtr]::Zero) | Out-Null
    }
    Click-Action $window
    if ($testCase.Full) {
        Wait-GuiText $window 2 'Display and system awake' | Out-Null
        Click-Action $window
        Wait-GuiText $window 2 'Status: Off' | Out-Null
        $mode = [KeepScreenOnNativeTest]::GetDlgItem($window, 10)
        [KeepScreenOnNativeTest]::SendMessage($mode, 0x014E, [IntPtr]1, [IntPtr]::Zero) | Out-Null
        Click-Action $window
        Wait-GuiText $window 2 'System awake; display may sleep' | Out-Null
    } else {
        Wait-GuiText $window 2 'Status: On' | Out-Null
        Assert-LiteCredit $window 'On'
    }
    Click-Action $window
    Wait-GuiText $window 2 'Status: Off' | Out-Null
    if (-not $testCase.Full) { Assert-LiteCredit $window 'Off' }
    Click-Action $window
    if ($testCase.Full) { Wait-GuiText $window 2 'System awake' | Out-Null }
    else { Wait-GuiText $window 2 'Status: On' | Out-Null }
    if ($testCase.Full) {
        $tray = [KeepScreenOnNativeTest]::GetDlgItem($window, 16)
        [KeepScreenOnNativeTest]::SendMessage($tray, 0x00F1, [IntPtr]1, [IntPtr]::Zero) | Out-Null
        Post-Command $window 16
        Start-Sleep -Milliseconds 200
        Assert-True (-not $process.HasExited) 'Full exited while enabling the tray icon.'
        $trayState = [KeepScreenOnNativeTest]::SendMessage($tray, 0x00F0, [IntPtr]::Zero, [IntPtr]::Zero).ToInt32()
        $trayStatus = [KeepScreenOnNativeTest]::Text($statusControl)
        if ($trayState -eq 0) {
            Assert-True ($trayStatus.Contains('The system tray is unavailable.') -or $trayStatus.Contains('The system tray rejected the icon.')) 'Full unchecked the tray option without explaining the failure.'
        } else {
            Assert-True ($trayState -eq 1) 'Full tray checkbox entered an invalid state.'
            Assert-True (-not $trayStatus.Contains('The system tray is unavailable.') -and -not $trayStatus.Contains('The system tray rejected the icon.')) 'Full reported tray failure while leaving the option checked.'
        }
        [KeepScreenOnNativeTest]::SendMessage($tray, 0x00F1, [IntPtr]0, [IntPtr]::Zero) | Out-Null
        Post-Command $window 16
        Start-Sleep -Milliseconds 100
        Assert-True ([KeepScreenOnNativeTest]::SendMessage($tray, 0x00F0, [IntPtr]::Zero, [IntPtr]::Zero).ToInt32() -eq 0) 'Full did not clear the tray checkbox when disabling the icon.'
        $passed.Add('Full optional tray toggle and shutdown path')
    }
    [KeepScreenOnNativeTest]::SetWindowPos($window, [IntPtr]::Zero, 100, 100, 690, 480, 0x0014) | Out-Null
    $client = New-Object KeepScreenOnNativeTest+RECT
    $buttonRect = New-Object KeepScreenOnNativeTest+RECT
    [KeepScreenOnNativeTest]::GetClientRect($window, [ref]$client) | Out-Null
    [KeepScreenOnNativeTest]::GetWindowRect($button, [ref]$buttonRect) | Out-Null
    Assert-True (($buttonRect.Right - $buttonRect.Left) -gt 250) "$($testCase.Name) action control did not resize."
    [KeepScreenOnNativeTest]::ShowWindow($window, 6) | Out-Null
    Start-Sleep -Milliseconds 100
    [KeepScreenOnNativeTest]::ShowWindow($window, 9) | Out-Null
    if (-not $testCase.Full) { Assert-LiteCredit $window 'after restore' }
    [KeepScreenOnNativeTest]::PostMessage($window, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero) | Out-Null
    Assert-True ($process.WaitForExit(5000)) "$($testCase.Name) did not close."
    $process.Refresh()
    Assert-True ($process.ExitCode -eq 0) "$($testCase.Name) returned a failure exit code."
    $passed.Add("$($testCase.Name) launch, toggle, resize, minimize, restore, close")
}

Test-GuiPair 'Lite x86 + Lite x64' $liteX86 $liteX64
Test-GuiPair 'Full x64 + Full x86' $fullX64 $fullX86
Test-GuiPair 'Lite x64 + Full x86' $liteX64 $fullX86
Test-GuiGroup 'Lite/Full x86/x64' @($liteX86, $liteX64, $fullX86, $fullX64)

$timedOut = Start-Process -FilePath $fullX64 -ArgumentList @('--on', '--minutes', '1') -RedirectStandardOutput (Join-Path $tempRoot 'timer.out') -PassThru
Assert-True ($timedOut.WaitForExit($TimedWaitSeconds * 1000)) 'One-minute CLI request did not expire.'
$timedOut.Refresh()
Assert-True ($timedOut.ExitCode -eq 0) 'Timed CLI request returned a failure exit code.'
$passed.Add('One-minute monotonic timed expiry')

@{
    TimestampUtc = [DateTime]::UtcNow.ToString('o')
    Host = [Environment]::OSVersion.VersionString
    Results = @($passed)
} | ConvertTo-Json -Depth 4 | Set-Content -Encoding UTF8 -LiteralPath (Join-Path $tempRoot 'smoke-report.json')
$passed | ForEach-Object { "PASS $_" }
