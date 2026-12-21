# Community Browser server journal

Issue `issue-84b3d602c5ba`, context `ctx-15f965db0e88`, rule
`R-NET-JOIN-STARTUP-01`.

## Decision record

The GUI preset run `20261220_221054` on generation 1437 started a server
that reached local gameplay readiness. The GUI launch event had empty journal
paths and instance ID, and the GUI stalled after 20,003 ms with the server
alive. The game DLL logger bridge has a no-op initializer and an independent
empty path. Earlier runs also recorded heap-corruption exits, so the journal
defect does not establish the cause of every reported crash.

Keeping the bridge getter would continue to return empty values. Adding a
host capability would expand the ABI for data already exported to the process
environment. The GUI now reads the host's Win32 environment, gives the child
a separate journal, and restores the parent environment. It refuses launch
when the host journal identity is unavailable. The decision is recorded in
`docs/specs/networking/networking.md`.

The check is to launch the GUI preset and observe nonempty journal paths,
server readiness in the server journal, GUI readiness and a playable join.

## Verification

- Direct-connect regression `20261220_220710` passed on generation 1437.
  It bypassed the GUI launch path.
- GUI baseline `20261220_221054` reproduced the stall. Its journal is
  `logs/2026-12-20/20261220_221054/client-01/events.jsonl`.
- `git diff --check` passed for the touched files.
- Shared attempt `6c78e6` included the GUI fix but failed on an unrelated
  undeclared `installFunction` in `src/luau/luau-runtime.cpp:239`.
  Replaced the call with the existing Luau C function registration pattern.
- Approved request `build-request-5bba11ec6e27` is queued through the root
  dev-loop. Publication and the GUI-path test remain to be verified.
