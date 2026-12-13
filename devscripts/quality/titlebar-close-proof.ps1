# Proves R-WINDOW-CLOSE-01 end to end on a pinned visible client:
#   1. start an isolated dev-loop test run on the pinned EXE artifact,
#   2. wait for the client window,
#   3. send the same WM_CLOSE the titlebar X sends,
#   4. measure window-gone time, process exit time and Not-Responding state.
param(
    [string]$BuildId = "2026-12-13T18:49:22.592833Z",
    [int]$Generation = 1206,
    [string]$Map = "funworld3",
    [int]$CloseDelaySeconds = 8,
    [int]$StartTimeoutSeconds = 90
)

$ErrorActionPreference = "Stop"
$repo = "C:\mimita-v9"
$before = Get-ChildItem "$repo\logs\2026-12-13" -Directory | ForEach-Object { $_.Name }
$log = Join-Path $env:TEMP "titlebar-close-start.log"

$startArgs = @(
    "devscripts/dev-loop.py", "--start-test-run", "--test-profile", "tdm-validation",
    "--test-launch-mode", "1", "--test-map", $Map,
    "--test-build-id", $BuildId, "--test-game-generation", "$Generation",
    "--coord-agent", "rl-contact-plan"
)
$runner = Start-Process -FilePath "python" -ArgumentList $startArgs -WorkingDirectory $repo `
    -RedirectStandardOutput $log -RedirectStandardError "$log.err" -PassThru -WindowStyle Hidden

$runDir = $null
$deadline = (Get-Date).AddSeconds($StartTimeoutSeconds)
while ((Get-Date) -lt $deadline) {
    $candidates = Get-ChildItem "$repo\logs\2026-12-13" -Directory |
        Where-Object { $before -notcontains $_.Name } | Sort-Object Name
    foreach ($cand in $candidates) {
        $runJson = Join-Path $cand.FullName "run.json"
        if (-not (Test-Path $runJson)) { continue }
        try { $meta = Get-Content $runJson -Raw | ConvertFrom-Json } catch { continue }
        if ("$($meta.build_identity.agent)" -eq "rl-contact-plan") { $runDir = $cand; break }
    }
    if ($runDir) { break }
    Start-Sleep -Milliseconds 400
}
if (-not $runDir) {
    [pscustomobject]@{ result = "no-run"; log = $log } | ConvertTo-Json -Compress
    exit 2
}

$client = $null
while ((Get-Date) -lt $deadline) {
    try { $meta = Get-Content (Join-Path $runDir.FullName "run.json") -Raw | ConvertFrom-Json } catch { Start-Sleep -Milliseconds 400; continue }
    $client = @($meta.instances | Where-Object { $_.instance_id -eq "client-01" }) | Select-Object -First 1
    if ($client -and $client.pid) { break }
    Start-Sleep -Milliseconds 400
}
if (-not $client -or -not $client.pid) {
    [pscustomobject]@{ result = "no-client-pid"; run = $runDir.Name } | ConvertTo-Json -Compress
    exit 3
}

Start-Sleep -Seconds $CloseDelaySeconds
$probe = & pwsh -NoProfile -File "$repo\devscripts\quality\probe-titlebar-close.ps1" -ProcessId ([int]$client.pid) -TimeoutSeconds 20
$events = @()
$journal = Join-Path $runDir.FullName "client-01\events.jsonl"
if (Test-Path $journal) {
    $events = Get-Content $journal | ForEach-Object {
        try { $e = $_ | ConvertFrom-Json } catch { return }
        if ($e.event -match 'close-request|shutdown') {
            [pscustomobject]@{
                event = $e.event
                wall_time = $e.wall_time
                total_ms = $e.fields.total_ms
                budget_ms = $e.fields.budget_ms
                stage = $e.fields.stage
                stage_ms = $e.fields.stage_ms
                deadline_ms = $e.fields.deadline_ms
            }
        }
    }
}
$exe = Join-Path $runDir.FullName "run.json"
$meta = Get-Content $exe -Raw | ConvertFrom-Json

[pscustomobject]@{
    result = "closed"
    run = $runDir.Name
    build_id = $meta.build_id
    artifact_id = $meta.artifact_id
    game_generation = $meta.build_identity.game_generation
    client_pid = $client.pid
    probe = $probe
    events = $events
} | ConvertTo-Json -Depth 6 -Compress
