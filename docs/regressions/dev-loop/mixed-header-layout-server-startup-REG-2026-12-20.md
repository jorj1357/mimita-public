# Server startup crashes with mixed cached header layouts

- Issue `issue-84b3d602c5ba`
- Rules `R-BUILD-HEADER-IDENTITY-01`, `R-NET-JOIN-STARTUP-01`
- Status reproduced, runtime verification pending

## Evidence

Run `20261220_195518` on game generation 1434 exited with
`0xC0000374` before the client launched. The last startup output was
map-config block `b1`. See the run's dev-loop journal.

The crash report from run `20261220_193943` contains a stack in
`AuthoredBlock::~AuthoredBlock` and `MapObjectiveConfig::operator=`.
Resolving generation 1434's symbols with MinGW addr2line showed the
destructor came from the 16:56 build snapshot and the move from the
19:30 snapshot. The header contents differ between those snapshots.
The exact heap write that corrupted memory was not captured.

## Prevention

Cached objects now record a signature of the repository header hashes in
their compiler dependency files. Missing or changed signatures invalidate
the object. Legacy objects are rebuilt once. Run
`server-join-regression` with launch mode 83 through the root dev-loop to
check startup, join, map readiness, spawn and snapshots.
