# Server join build investigation and handoff

Issue `issue-84b3d602c5ba`, context `ctx-38345902283b`.

## Decision record

### Problem and evidence

The server crashed before a client could join. Pinned runs 1434 and 1435 failed.
Symbolization identified mixed header snapshots in the first crash and a host
logger stack in the second. The replacement DLL is rebuilding 789 translation
units under memory pressure and has yet to publish.

### Options considered

- Accept old objects based on timestamps. Rejected because separate source
  snapshots can contain different layouts despite newer object timestamps.
- Force more compiler jobs. Rejected because the measured free memory often
  falls below the configured reserve, increasing paging and failure risk.
- Retain the header signatures and hand off the active build. This preserves
  cache correctness and the single root build authority.

### Chosen decision

Keep the `R-BUILD-HEADER-IDENTITY-01` content checks and use the existing
`R-NET-JOIN-STARTUP-01` regression profile. Record the build identity and
remaining runtime proof in `docs/handoffs/2026-12-20-server-join-crash-handoff.md`.
The check is falsifiable when a coherent published build fails the pinned
server and client run or reuses an object with a mismatched header signature.
The durable decision is in `docs/specs/dev-loop/build-time-observability.md`.

## Verification

- Focused header identity tests passed in the preceding work. A full snapshot
  test encountered a Windows junction permission error in the sandbox.
- Run `20261220_204141` failed before logger startup with `0xC0000005`.
- Build `game-dll-20261220T201101458206Z-e73e59` remained active at handoff.
  Runtime join success is unproven. The handoff records resource measurements,
  recovery commands and the remaining acceptance checks.
