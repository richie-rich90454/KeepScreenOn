param([Parameter(Mandatory = $true)][string]$Executable)

$ErrorActionPreference = 'Stop'
$executablePath = [System.IO.Path]::GetFullPath($Executable)
if (-not (Test-Path -LiteralPath $executablePath)) {
    throw "Tray-unavailable test executable is missing: $executablePath"
}

Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
using System.Text;
public static class TrayUnavailableNative {
    [DllImport("user32.dll")] public static extern IntPtr GetDlgItem(IntPtr window, int id);
    [DllImport("user32.dll")] public static extern IntPtr SendMessage(IntPtr window, uint message, IntPtr wParam, IntPtr lParam);
    [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr window, uint message, IntPtr wParam, IntPtr lParam);
    [DllImport("user32.dll", CharSet=CharSet.Ansi)] public static extern int GetWindowText(IntPtr window, StringBuilder text, int count);
    public static string Text(IntPtr window) {
        var text = new StringBuilder(256);
        GetWindowText(window, text, text.Capacity);
        return text.ToString();
    }
}
'@

$process = Start-Process -FilePath $executablePath -PassThru
try {
    $deadline = [DateTime]::UtcNow.AddSeconds(8)
    do {
        $process.Refresh()
        if ($process.HasExited) { throw "Test GUI exited during startup with code $($process.ExitCode)." }
        $window = [IntPtr]$process.MainWindowHandle
        if ($window -ne [IntPtr]::Zero) { break }
        Start-Sleep -Milliseconds 50
    } while ([DateTime]::UtcNow -lt $deadline)
    if ($window -eq [IntPtr]::Zero) { throw 'Test GUI did not create a main window.' }

    $tray = [TrayUnavailableNative]::GetDlgItem($window, 16)
    $status = [TrayUnavailableNative]::GetDlgItem($window, 2)
    if ($tray -eq [IntPtr]::Zero -or $status -eq [IntPtr]::Zero) {
        throw 'Test GUI did not create its tray checkbox and status controls.'
    }
    [TrayUnavailableNative]::SendMessage($tray, 0x00F1, [IntPtr]1, [IntPtr]::Zero) | Out-Null
    [TrayUnavailableNative]::PostMessage($window, 0x0111, [IntPtr]16, [IntPtr]::Zero) | Out-Null

    $deadline = [DateTime]::UtcNow.AddSeconds(3)
    do {
        $message = [TrayUnavailableNative]::Text($status)
        if ($message.Contains('The system tray is unavailable.')) { break }
        Start-Sleep -Milliseconds 25
    } while ([DateTime]::UtcNow -lt $deadline)
    if (-not $message.Contains('The system tray is unavailable.')) {
        throw "Missing unavailable-tray status; received '$message'."
    }
    $checkState = [TrayUnavailableNative]::SendMessage($tray, 0x00F0, [IntPtr]::Zero, [IntPtr]::Zero).ToInt32()
    if ($checkState -ne 0) {
        throw "Unavailable tray left its checkbox checked (state=$checkState)."
    }
    Write-Output 'Tray unavailable test passed: the UI reports unavailability and leaves the checkbox unchecked.'
} finally {
    if (-not $process.HasExited) {
        [TrayUnavailableNative]::PostMessage([IntPtr]$process.MainWindowHandle, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero) | Out-Null
        if (-not $process.WaitForExit(5000)) { Stop-Process -Id $process.Id -Force -ErrorAction SilentlyContinue }
    }
    $process.Dispose()
}
