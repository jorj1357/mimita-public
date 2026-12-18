# issue-85df829f545c: P0 human regression: generation 1366 video editor crash in GFW event polling

## Human report (verbatim, immutable)

> The video editor crashed during normal usage.


## Agent suggestion

### 2026-12-17T23:01:14.998Z — human-usability-wave

2026-12-17 wave status: no fix yet for invalid GLFW window pointer; build symbol/PDB diagnostics still open. Evidence documented and crash dump preserved.

## Wave 2 verification update — 2026-12-17T19:45:00-05:00

Agent: `human-usability-wave`. Wave 2 added owner-thread/lifetime Renderer GLFW guard (`foreign_thread_poll_rejected`), link map flags for host/game, and fixed lld demangled-symbol parsing in `devscripts/symbolize_crash.py` (synthetic gen1380 `+0x595cf4` -> `Terminal::registerCommand(ConsoleCommand const&, CommandCategory)`). Host `build/mimita-exe.map` will be emitted on next host link. Exact invalid HWND lifecycle still requires new crash symbols; not claimed fixed.
