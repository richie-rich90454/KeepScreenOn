param(
    [string]$BuildDirectory = (Join-Path $PSScriptRoot '..\build\release'),
    [string]$OutputDirectory = (Join-Path $PSScriptRoot '..\assets\screenshots')
)

$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing
Add-Type -AssemblyName System.Windows.Forms
Add-Type -TypeDefinition @'
using System;
using System.Runtime.InteropServices;
using System.Text;
public static class KeepScreenOnCaptureNative {
    [StructLayout(LayoutKind.Sequential)]
    public struct RECT { public int Left, Top, Right, Bottom; }
    [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr window, out RECT rect);
    [DllImport("user32.dll")] public static extern bool SetWindowPos(IntPtr window, IntPtr insertAfter, int x, int y, int width, int height, uint flags);
    [DllImport("user32.dll")] public static extern bool SetForegroundWindow(IntPtr window);
    [DllImport("user32.dll")] public static extern bool ShowWindow(IntPtr window, int command);
    [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr window, IntPtr deviceContext, uint flags);
    [DllImport("user32.dll")] public static extern IntPtr GetDlgItem(IntPtr window, int id);
    [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr window, uint message, IntPtr wParam, IntPtr lParam);
    [DllImport("user32.dll", CharSet=CharSet.Ansi)] public static extern int GetWindowText(IntPtr window, StringBuilder text, int count);
    public static string Text(IntPtr window) {
        var text = new StringBuilder(256);
        GetWindowText(window, text, text.Capacity);
        return text.ToString();
    }
}
'@

$buildRoot = [System.IO.Path]::GetFullPath($BuildDirectory)
$outputRoot = [System.IO.Path]::GetFullPath($OutputDirectory)
New-Item -ItemType Directory -Force -Path $outputRoot | Out-Null

function Wait-Status([IntPtr]$Window, [string]$Expected) {
    $deadline = [DateTime]::UtcNow.AddSeconds(5)
    do {
        $statusHandle = [KeepScreenOnCaptureNative]::GetDlgItem($Window, 2)
        $status = [KeepScreenOnCaptureNative]::Text($statusHandle)
        if ($status.Contains($Expected)) { return }
        Start-Sleep -Milliseconds 50
    } while ([DateTime]::UtcNow -lt $deadline)
    throw "Expected status '$Expected', got '$status'."
}

function Save-WindowImage([IntPtr]$Window, [string]$Path) {
    $rect = New-Object KeepScreenOnCaptureNative+RECT
    if (-not [KeepScreenOnCaptureNative]::GetWindowRect($Window, [ref]$rect)) { throw 'Could not read the app window bounds.' }
    $width = $rect.Right - $rect.Left
    $height = $rect.Bottom - $rect.Top
    if ($width -lt 300 -or $height -lt 150) {
        throw "App window has an unexpected size: $width x $height."
    }
    $bitmap = [System.Drawing.Bitmap]::new($width, $height)
    try {
        $graphics = [System.Drawing.Graphics]::FromImage($bitmap)
        try {
            $hdc = $graphics.GetHdc()
            try {
                $rendered = [KeepScreenOnCaptureNative]::PrintWindow($Window, $hdc, 0)
                if (-not $rendered) { $rendered = [KeepScreenOnCaptureNative]::PrintWindow($Window, $hdc, 2) }
                if (-not $rendered) { throw 'PrintWindow could not render the application window.' }
            } finally { $graphics.ReleaseHdc($hdc) }
        } finally { $graphics.Dispose() }
        $bitmap.Save($Path, [System.Drawing.Imaging.ImageFormat]::Png)
    } finally { $bitmap.Dispose() }
}

foreach ($edition in @('Lite', 'Full')) {
    $path = Join-Path $buildRoot "KeepScreenOn-$edition-x64.exe"
    if (-not (Test-Path -LiteralPath $path)) { throw "Missing $path" }
    $process = Start-Process -FilePath $path -PassThru
    try {
        $deadline = [DateTime]::UtcNow.AddSeconds(10)
        do {
            $process.Refresh()
            if ($process.HasExited) { throw "$edition exited during startup." }
            $window = [IntPtr]$process.MainWindowHandle
            if ($window -ne [IntPtr]::Zero) { break }
            Start-Sleep -Milliseconds 50
        } while ([DateTime]::UtcNow -lt $deadline)
        if ($window -eq [IntPtr]::Zero) { throw "$edition did not create a window." }

        $size = if ($edition -eq 'Lite') { [System.Drawing.Size]::new(440, 205) } else { [System.Drawing.Size]::new(620, 365) }
        $screen = [System.Windows.Forms.Screen]::PrimaryScreen.WorkingArea
        $left = [int](($screen.Width - $size.Width) / 2)
        $top = [int](($screen.Height - $size.Height) / 3)
        [KeepScreenOnCaptureNative]::SetWindowPos($window, [IntPtr]::Zero, $left, $top, $size.Width, $size.Height, 0x0014) | Out-Null
        [KeepScreenOnCaptureNative]::ShowWindow($window, 9) | Out-Null
        [KeepScreenOnCaptureNative]::SetForegroundWindow($window) | Out-Null
        Wait-Status $window 'Off'
        Start-Sleep -Milliseconds 200
        Save-WindowImage $window (Join-Path $outputRoot "$($edition.ToLowerInvariant())-off.png")

        [KeepScreenOnCaptureNative]::PostMessage($window, 0x0111, [IntPtr]1, [IntPtr]::Zero) | Out-Null
        if ($edition -eq 'Lite') { Wait-Status $window 'On' }
        else { Wait-Status $window 'Display and system awake' }
        Start-Sleep -Milliseconds 200
        Save-WindowImage $window (Join-Path $outputRoot "$($edition.ToLowerInvariant())-on.png")
        Write-Output "Captured real $edition Off and On window states."
    } finally {
        if (-not $process.HasExited) {
            [KeepScreenOnCaptureNative]::PostMessage([IntPtr]$process.MainWindowHandle, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero) | Out-Null
            if (-not $process.WaitForExit(5000)) { Stop-Process -Id $process.Id -Force -ErrorAction SilentlyContinue }
        }
        $process.Dispose()
    }
}
