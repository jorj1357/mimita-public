# Build queue verification and startup blocker

Date: 2026-12-05 (UTC)
Issue: `issue-9e89c73e5209`
Related animation request: `build-request-d5f2df9f5147`
User context: `ctx-4a795e57728d`

## Verification

- The focused queue tests passed 6/6, including healthy-sample hysteresis.
- `py_compile` passed for the dev-loop, resource admission module, and focused
  test file.
- The approved animation request remains durably queued in the coordination
  brain. It has not reached `building` or a terminal state.
- The root dev-loop state repeatedly showed `status=starting`, `pid=null`, and
  `game_build=idle`. Watchdog attempts exited after reporting another
  dev-loop process, PID 23928. Subsequent native process-identity checks found
  no live process for that PID or for the reported daemon PIDs. No process was
  killed and no compiler was invoked outside the root dev-loop.
- A status sample reported about 81% CPU and 2124 MiB free RAM, but without a
  live daemon this is not proof that the build admission gate has two healthy
  samples or has started a worker.
- Another agent's diagnostic change in
  `src/effects/effect-part-render.cpp` was saved before the build snapshot. The
  agent was told the build had not started and its queued build note should be
  retained for the eventual shared build.

## Outcome and remaining work

The queue implementation is source- and test-verified, but automatic dispatch
and the animation build are not runtime-verified. Resolve the dev-loop identity
conflict, let the root daemon rehydrate the queued request, observe its resource
admission and build start, read the build postmortem, then launch and exercise
the exact published runtime before claiming the animation behavior works.
