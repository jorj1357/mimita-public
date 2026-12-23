# Explain native hot reload latency and header work

- Task: hot-reload-analysis
- Issue: issue-196c3045b4cb

# Decision record

- Evidence. Generation 1530 took 109.754 s to build. Changed-source
  preflight compiled sources in 89.138 s, later compilation took 1.349 s,
  and linking took 3.815 s. See
  `.dev/build-timings/game-dll-20261223T051603218618Z-50c5fb.json`.
- Automatic removal of includes was rejected because lexical matches do not
  resolve C++ type and macro dependencies.
- The chosen recommendation is measured header reduction followed by
  investigation of smaller native link boundaries. PImpl can reduce dependent
  compiles while preserving public interfaces.
- Why this option: it addresses both measured compilation and link costs.
- Falsifiable check: compare dependent counts, compile/link times and pinned
  save-to-visible latency before and after a bounded change.
- Decision log: [Agent subagents](../../specs/dev-loop/agent-subagents.md)
  records the user's preference for delegated independent passes.

# Findings

- Current graph reports 258 sources affected by player.h and 25 stale records.
- Candidate declaration-only headers are void-death.h, physics-freeze.h and
  death-system.h. Audit includes and rebuild before claiming savings.
- Player render/model storage is a PImpl candidate. Check copy/move semantics
  and hot-reload state compatibility before changing ownership.
- No C++ changes, builds or runtime tests were performed in this session.
- Two bounded read-only subagents investigated reload and header ownership.
