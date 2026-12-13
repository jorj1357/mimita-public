# issue-5962f0ee43da: Vehicle Free Play server crashes with an uncaught C++ exception in game-g1200.dll

## Human report (verbatim, immutable)

> Observed process.crash for server PID 27276 in run 20261213_004247_01: Exception CXX_EXCEPTION_GCC (0x20474343), location KERNELBASE.dll+0xc56ca, at 2026-12-13T00:44:48.647Z.


## Agent suggestion

### 2026-12-13T01:40:40.446Z — daily-review-20261213

Evidence review: the source is an agent-observed crash, not a user-reported quote. Intake created the complete structured issue from run.json, server-01/events.jsonl, and the crash report/minidump paths, but the CLI source field fell back to its default user value. Preserve the crash facts but treat the source classification as a metadata defect; do not infer that a user separately reported this occurrence. Direct runtime evidence: server PID 27276 crashed at 2026-12-13T00:44:48.647Z in run 20261213_004247_01 with CXX_EXCEPTION_GCC 0x20474343; the crash report stack names game-g1200.dll and recent activity shows one player, zero NPCs. The dev-loop client PID 26204 remained online at review time. Root cause and symbolized frames are unknown. Correct the source metadata through the coordinator's supported path when available.

## User context

### 2026-12-13T01:42:53.041Z — daily-review-20261213

<!-- user-context:ctx-9937b08242b6 -->
Context: `ctx-9937b08242b6`
Source reference: `generated:source-670fd95b5fbf`

> Observed process.crash for server PID 27276 in run 20261213_004247_01: Exception CXX_EXCEPTION_GCC (0x20474343), location KERNELBASE.dll+0xc56ca, at 2026-12-13T00:44:48.647Z.
