# Pressure-aware automatic build queue

Date: 2026-12-05 (UTC)
Issue: `issue-9e89c73e5209`
User context: `ctx-4a795e57728d`

## Work completed

- Added asynchronous host-resource admission to the root dev-loop. It requires
  two consecutive samples at or below 90% CPU and at or above 1024 MiB
  available RAM; missing readings keep work queued.
- Agent game-DLL requests submitted to the loop stay in durable `queued`
  status until the worker actually starts. The loop rehydrates queued requests
  from the coordination brain after daemon restart.
- Updated the build queue and dev-loop specifications with the automatic
  dispatch behavior, status ordering, good/bad events, and decision record.
- Moved approved request `build-request-d5f2df9f5147` to durable `queued`
  status with wait reason `dev_loop_queue_waiting_for_startup`.

## Evidence and limits

- `python -m unittest devscripts.quality.test_build_coordinator`: 6 tests pass,
  including the two-healthy-sample admission behavior.
- `python -m py_compile devscripts/dev-loop.py
  devscripts/dev_loop/build_resource_sampler.py
  devscripts/quality/test_build_coordinator.py`: passed.
- The dev-loop daemon is stopped and `--ensure-running --no-dashboard` did not
  complete startup in this session. The request is durably queued for daemon
  rehydration, but no live dev-loop accepted it, no build worker started, and
  no resource-pressure auto-dispatch was observed end to end.
- No compiler or runtime proof was run. The animation edits remain unbuilt.
