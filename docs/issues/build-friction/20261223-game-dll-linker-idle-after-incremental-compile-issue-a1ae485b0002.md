# issue-a1ae485b0002: Game DLL linker idle after incremental compile

## Human report (verbatim, immutable)

> Attempt game-dll-20261223T201749908876Z-109854: linker PID 20000 reported zero CPU and IO during 1139 sampled seconds after link start.


## Agent suggestion

### 2026-12-23T21:12:16.554Z — build-stop-observer

User reports 49 minutes total and 42 minutes linking. Existing stop control exists in source. Add attempt-scoped persistent progress and stop-context evidence; verify actual linker state before attributing a cause.

## Agent suggestion

### 2026-12-23T21:21:52.922Z — gizmo-depth

2026-12-23: attempt game-dll-20261223T201749908876Z-109854 timed out after 3605.739s in worker, before publish. Link began at 435.36s; ld.lld PID 20000 had zero sampled CPU/IO over 1139 link-phase samples. Peak host CPU 100%, minimum available memory 356 MB. These observations do not establish the root cause. 13 compiled, 779 skipped, 792 scanned. Postmortem .dev/build-timings/game-dll-20261223T201749908876Z-109854.json. Generation 1536 remains published.

## User context

### 2026-12-23T21:22:09.835Z — build-stop-observer

<!-- user-context:ctx-04da3e31e768 -->
Context: `ctx-04da3e31e768`
Source reference: `codex-build-stop-20261223-01`

```text
can u add a stop build button  and then it auto has like a events.jsonl thing that shows teh build progress and etc and the whole context of what was hppening when u stopped it 

bc right now its 49 min stuck on phase link  42 min in liniking 
whys it  stuck  

hwo do we stop ahving issues like this
```

## Agent suggestion

### 2026-12-23T21:22:30.624Z — build-stop-observer

Attempt game-dll-20261223T201749908876Z-109854 terminated at the 3600s whole-attempt deadline. Progress recorded 13 compiled and 779 skipped. The existing report sampled zero linker CPU/IO for 1139s. The cause of the wait remains unknown. Added a 600s configurable linker deadline and per-attempt events.jsonl with stop snapshots. Eight focused tests pass. GUI activation requires the daemon and dashboard to load the changed Python code.
