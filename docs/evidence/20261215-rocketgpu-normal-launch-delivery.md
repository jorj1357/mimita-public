# RocketGPU normal dev-loop delivery regression evidence (2026-12-15)

Issue: `issue-30da01e20757` (linked `issue-baec8078b934`).

## Request and launch path

- Test command (no backend environment override):
  `Remove-Item Env:MIMITA_RL_PHYSICS_BACKEND; python devscripts/check-dashboard-launch.py --force --json`
- Check request: `dashboard-check-1d0bcbb666`
- Launch report: `.dev/launch-reports/2026-12-15T01-24-30.635Z/launch.json`
- Runtime run: `20261215_012430`
- Manifest: `logs/2026-12-15/20261215_012430/run.json`
- Published game current: `build/game/current.json` generation `1268`,
  `build\game\generation-1268\game-g1268.dll`, SHA-256
  `8a89d526822456da846a1df377a2a2ab6d1494f16aeebeb7f5277c341c215409`,
  revision `2665ab8cef9c88b168d02eae38a0dcedf367e466ca6554d62afa3cb01c28046d`.
- Client PID `10340`, server PID `20224` (retained server reused and hot-swapped
  to generation 1268 at `2026-12-15T01:23:03.134Z`).
- Window: `mimita.exe`, visible `true`.

## Check result

```json
{
  "launch_id": "2026-12-15T01:24:30.635Z",
  "request_id": "dashboard-check-1d0bcbb666",
  "result": "succeeded",
  "failure_code": "",
  "failure_stage": "",
  "failure_detail": "",
  "report_path": "C:\\mimita-v9\\.dev\\launch-reports\\2026-12-15T01-24-30.635Z",
  "manifest_path": "C:\\mimita-v9\\logs\\2026-12-15\\20261215_012430\\run.json",
  "daemon_pid": 12240,
  "daemon_rpc_ok": true,
  "server_pid": 20224,
  "client_pid": 10340,
  "server_alive": true,
  "client_alive": true,
  "client_journal": "C:\\mimita-v9\\logs\\2026-12-15\\20261215_012430\\client-01\\events.jsonl",
  "journal_ages_s": {
    "server_journal_age_s": -0.0,
    "client_journal_age_s": 0.0,
    "manifest_age_s": 0.4
  },
  "snapshots": 4,
  "window_title": "mimita.exe",
  "window_visible": true,
  "physics": {
    "required": true,
    "published_generation": 1268,
    "client_loaded_generation": 1268,
    "server_generation": 1268,
    "client_backend": "rocketgpu",
    "server_backend": "rocketgpu",
    "client_selection_source": "default",
    "server_selection_source": "default",
    "ball_server_driven": true,
    "soft_correct_count": 0,
    "gameplay_probe_ok": true
  },
  "failures": [],
  "passed": true
}
```

## Journal evidence

- Client (`logs/2026-12-15/20261215_012430/client-01/events.jsonl`):
  - `game.host.probe.started` at `2026-12-15T01:24:32.991Z`:
    `dll=build\game\generation-1268\game-g1268.dll`.
  - `vehicle.prediction.disabled` at `2026-12-15T01:24:37.836Z`:
    `reason=rocketgpu_server_authoritative`, `mp_active=true`,
    `chassis_network_id=1003`, `vehicle_id=2`.
  - `vehicle.physics.backend.selected` at `2026-12-15T01:24:38.013Z`:
    `backend=rocketgpu`, `selection_source=default`, `explicit_override=false`,
    `client_role=authoritative_snapshot_mirror`, `local_solver=false`,
    `engine_version=1.4.1`,
    `reference_revision=506bb8ab02909beedaab4cf6e510e1b59254e197`,
    `library_sha256=d924d66f187b577bd17afedbfb8e762fcfc9e6e8a976e60d9652465c7fbb8e47`,
    `cache_key=fe4704ac41c0e2404568f7acda84f27558555eca6735ff792244a4e53385b24d`,
    `geometry_hash=5741b495fee13f0cb486d64b3ef250f684c0679a4075729366c3a70e709a7f6c`,
    `arena_manifest_sha256=5741b495fee13f0cb486d64b3ef250f684c0679a4075729366c3a70e709a7f6c`,
    `collision_triangle_count=8020`, `tick_rate_hz=120`.
  - `arena.ball.state`: 501 samples, latest at `2026-12-15T01:25:07.516Z`
    with `serverDriven=true`, `serverSimulated=false`.
  - `arena.ball.soft_correct`: 0.
  - `vehicle.physics.backend.regression_probe` at `2026-12-15T01:24:43.335Z`:
    `backend=rocketgpu`, `ok=true`, `mapping_ok=true`,
    `input_directions_ok=true`, `infinite_boost_ok=true`, 28/28 input cases
    pass, 2/2 boost cases pass, `boost_min_while_infinite=100.0`,
    `boost_max_observed=100.0`, `boost_after_disable_hold=83.34992218017578`,
    `error=""`.
  - No `vehicle.physics.backend.failed`, `init_failed`, or
    `ownership_conflict` on the client.

- Retained server (`logs/2026-12-14/20261214_192338/server-01/events.jsonl`):
  - `game.generation.new_init` at `2026-12-15T01:23:03.134Z`:
    `generation=1268`, `dll=build\game\generation-1268\game-g1268.dll`.
  - `vehicle.server.runtime_restored` at `01:23:03.319Z`:
    `reason=generation_swap_reset_server_process`, `config_loaded=true`,
    `fallback=false`.
  - `vehicle.server.spawned` at `01:23:03.348Z` (`blue_car`, vehicle 1,
    chassis 1002) and `01:23:03.349Z` (`orange_car`, vehicle 2, chassis 1003).
  - `arena.ball.spawned` at `01:23:03.349Z` (`network_id=3`, `map=rl_arena`).
  - `vehicle.physics.backend.selected` at `01:23:03.357Z`:
    `backend=rocketgpu`, `selection_source=default`, `explicit_override=false`,
    matching accepted solver/arena identity fields above.
  - `vehicle.auto_seat` at `01:24:37.643Z`: player `4` seated in vehicle `2`
    (`distance=0.179889`), confirming authored cars were live for the launch.
  - `game.hotness.summary` latest generation `1268`, `server_path=dll`,
    `server_failures=0`.
  - No `vehicle.physics.backend.failed`, `init_failed`, or
    `ownership_conflict` after generation 1268 activation.

## Build and test evidence

- Configuration source: `config/reference/rocketgpu-accepted-baseline.json`
  solver `1.4.1` / revision `506bb8ab02909beedaab4cf6e510e1b59254e197` /
  library `d924d66f...` / cache key `fe4704ac...` / tick `120`; arena manifest
  `5741b495...` / `8020` triangles. No solver or arena config changed.
- Delivery regression unit contract:
  `python -m unittest devscripts.quality.test_check_dashboard_launch -v`:
  29/29 pass.
- Builds: request `build-request-35b931d7abfd` published generation `1266`
  (default RocketGPU selection, mirror identity, fail-visible init);
  request `build-request-fe1a295098f0` published generation `1268` with build
  note `87dcac21d21f` (hot-swap server runtime/vehicle/ball restore). Atlas
  changelog for the delivery test and hot-swap patch:
  `docs/changelog/2026-12-15/20261215_0128-normal-launch-rocketgpu-regression-and-hotswap-restore.md`.
- Prior failed launch attempt `20261215_012352` was unrelated process
  reconciliation (`client_reconciliation` killed stray runtime client PID
  `25588` from `lab-human`); the immediate rerun above succeeded.

## Human acceptance boundary

This is automated normal-launch, journal, and probe evidence. Human visual or
feel acceptance of the launched window was not claimed here.
