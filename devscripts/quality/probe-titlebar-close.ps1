# Sends the same WM_CLOSE the titlebar X sends to a MiMITA client window,
# then measures how long the process takes to exit and whether the window
# is ever reported as hung. Read-only with respect to game files.
param(
    [Parameter(Mandatory = $true)][int]$ProcessId,
    [int]$TimeoutSeconds = 20
)

Add-Type -Namespace Win32 -Name User32 -MemberDefinition @'
[DllImport("user32.dll")] public static extern bool PostMessage(IntPtr hWnd, uint Msg, IntPtr wParam, IntPtr lParam);
[DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr hWnd);
[DllImport("user32.dll")] public static extern bool IsHungAppWindow(IntPtr hWnd);
'@

$WM_CLOSE = 0x0010
$proc = Get-Process -Id $ProcessId -ErrorAction Stop
$deadline = (Get-Date).AddSeconds($TimeoutSeconds)
$hwnd = $proc.MainWindowHandle
while ($hwnd -eq [IntPtr]::Zero -and (Get-Date) -lt $deadline -and -not $proc.HasExited) {
    Start-Sleep -Milliseconds 200
    $proc.Refresh()
    $hwnd = $proc.MainWindowHandle
}
if ($proc.HasExited) {
    [pscustomobject]@{ result = "already-exited"; pid = $ProcessId; handle = 0 } | ConvertTo-Json -Compress
    exit 0
}
if ($hwnd -eq [IntPtr]::Zero) {
    [pscustomobject]@{ result = "no-window"; pid = $ProcessId } | ConvertTo-Json -Compress
    exit 2
}

$visibleBefore = [Win32.User32]::IsWindowVisible($hwnd)
$start = [System.Diagnostics.Stopwatch]::StartNew()
[void][Win32.User32]::PostMessage($hwnd, $WM_CLOSE, [IntPtr]::Zero, [IntPtr]::Zero)

$windowGoneMs = -1
$hung = $false
while ($start.Elapsed.TotalSeconds -lt $TimeoutSeconds) {
    Start-Sleep -Milliseconds 50
    $proc.Refresh()
    if ($windowGoneMs -lt 0 -and -not [Win32.User32]::IsWindowVisible($hwnd)) {
        $windowGoneMs = [int]$start.Elapsed.TotalMilliseconds
    }
    if (-not $proc.HasExited -and [Win32.User32]::IsHungAppWindow($hwnd)) {
        $hung = $true
    }
    if ($proc.HasExited) { break }
}

$exitMs = if ($proc.HasExited) { [int]$start.Elapsed.TotalMilliseconds } else { -1 }
[pscustomobject]@{
    result = if ($proc.HasExited) { "exited" } else { "still-running" }
    pid = $ProcessId
    handle = [int64]$hwnd
    visible_before = $visibleBefore
    window_gone_ms = $windowGoneMs
    exit_ms = $exitMs
    ever_not_responding = $hung
    exit_code = if ($proc.HasExited) { $proc.ExitCode } else { $null }
} | ConvertTo-Json -Compress
