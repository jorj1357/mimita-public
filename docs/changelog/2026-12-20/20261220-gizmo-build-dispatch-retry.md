# Gizmo build dispatch retry

- Owner: codex-gizmo-dispatch
- Issue: issue-59e539d742ba
- Status: blocked

# Decision record

The approved build remained queued. The root control endpoint timed out while the daemon heartbeat remained fresh.

1. Starting a second daemon was rejected because the existing daemon still reports alive.
2. Retrying the same approved request was chosen to avoid duplicate builds.

The check is a build attempt ID and published generation linked to the request.

# Verification

The retry returned notification pending. Batch seal reported an unreachable endpoint. No build attempt was observed. The recurrence is recorded in issue-2791810bc8df.
