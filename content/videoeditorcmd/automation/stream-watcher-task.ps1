# R-STREAM-HIGHLIGHTS-01. Manage the current user's logon watcher task.
[CmdletBinding()]
param(
    [switch]$Install,
    [switch]$Remove,
    [switch]$ConfigureSecrets,
    [switch]$Run,
    [string]$Python = (Get-Command python -ErrorAction Stop).Source
)
$ErrorActionPreference = 'Stop'
$taskName = 'MiMITA Stream Highlights'
$ownerMarker = 'MiMITA ClipForge stream highlights watcher'
$root = (Resolve-Path (Join-Path $PSScriptRoot '../../..')).Path
$entry = Join-Path $root 'content/videoeditorcmd/main_stream.py'
$data = Join-Path $env:LOCALAPPDATA 'MiMITA/stream-highlights'
$secretFile = Join-Path $data 'watch-secrets.json'
$secretNames = @('METRICOOL_USER_TOKEN', 'METRICOOL_USER_ID', 'METRICOOL_BRAND_ID',
    'MIMITA_MEDIA_TOKEN', 'MIMITA_SOCIAL_EVENTS_URL', 'MIMITA_SOCIAL_EVENTS_SECRET')
if ($Run) {
    New-Item -ItemType Directory -Force -Path $data | Out-Null
    if (Test-Path -LiteralPath $secretFile) {
        $encrypted = Get-Content -LiteralPath $secretFile -Raw | ConvertFrom-Json
        foreach ($name in $secretNames) {
            $value = $encrypted.$name
            if ($value) {
                $secure = ConvertTo-SecureString $value
                $credential = New-Object System.Management.Automation.PSCredential($name, $secure)
                [Environment]::SetEnvironmentVariable($name, $credential.GetNetworkCredential().Password, 'Process')
            }
        }
    }
    Push-Location $root
    try {
        & $Python $entry watch --port 8765 *>> (Join-Path $data 'watch-task.log')
        exit $LASTEXITCODE
    } finally { Pop-Location }
}
$existing = Get-ScheduledTask -TaskName $taskName -ErrorAction SilentlyContinue
if ($ConfigureSecrets) {
    if ($Install -or $Remove) { throw 'Configure secrets separately from task registration.' }
    New-Item -ItemType Directory -Force -Path $data | Out-Null
    $values = @{}
    if (Test-Path -LiteralPath $secretFile) {
        $old = Get-Content -LiteralPath $secretFile -Raw | ConvertFrom-Json
        foreach ($name in $secretNames) { if ($old.$name) { $values[$name] = $old.$name } }
    }
    foreach ($name in $secretNames) {
        $value = Read-Host "$name (Enter keeps current value)" -AsSecureString
        if ($value.Length) { $values[$name] = ConvertFrom-SecureString $value }
    }
    $values | ConvertTo-Json | Set-Content -LiteralPath $secretFile -Encoding UTF8
    Write-Output 'Saved values with Windows user encryption. Restart the task to apply them.'
    return
}
if ($existing -and $existing.Description -ne $ownerMarker) {
    throw 'A different task already uses this name. It was left unchanged.'
}
if ($Install -and $Remove) { throw 'Choose either -Install or -Remove.' }
if ($Remove) {
    if ($existing) {
        Stop-ScheduledTask -TaskName $taskName
        Unregister-ScheduledTask -TaskName $taskName -Confirm:$false
    }
    return
}
if ($Install) {
    $pythonPath = (Resolve-Path $Python).Path
    $shell = Join-Path $env:WINDIR 'System32/WindowsPowerShell/v1.0/powershell.exe'
    $arguments = '-NoProfile -NonInteractive -WindowStyle Hidden -ExecutionPolicy Bypass -File "' +
        $PSCommandPath + '" -Run -Python "' + $pythonPath + '"'
    $action = New-ScheduledTaskAction -Execute $shell -Argument $arguments -WorkingDirectory $root
    $trigger = New-ScheduledTaskTrigger -AtLogOn -User ([System.Security.Principal.WindowsIdentity]::GetCurrent().Name)
    $principal = New-ScheduledTaskPrincipal -UserId ([System.Security.Principal.WindowsIdentity]::GetCurrent().Name) -LogonType Interactive -RunLevel Limited
    $settings = New-ScheduledTaskSettingsSet -ExecutionTimeLimit ([TimeSpan]::Zero) -RestartCount 999 -RestartInterval (New-TimeSpan -Minutes 1) -AllowStartIfOnBatteries -DontStopIfGoingOnBatteries -StartWhenAvailable -MultipleInstances IgnoreNew
    Register-ScheduledTask -TaskName $taskName -Action $action -Trigger $trigger -Principal $principal -Settings $settings -Description $ownerMarker -Force | Out-Null
}
Get-ScheduledTask -TaskName $taskName -ErrorAction SilentlyContinue | Select-Object TaskName, State
