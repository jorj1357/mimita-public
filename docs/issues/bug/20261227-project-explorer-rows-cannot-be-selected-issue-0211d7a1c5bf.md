# issue-0211d7a1c5bf: Project explorer rows cannot be selected

## Human report (verbatim, immutable)

> can u make it so i can select all things here, all get the slect thing liek blue box, bc i cant for the scritps in severrscriptsreveice
> 
> also mouse is over it = a 2px  configurable color border around it, so that is what it knows ur hovering over and u know that ur hovering over it


## Attempt

### 2026-12-27T05:15:22.309Z — codex-object-selection

Source: build (build-request-7b52eb77b1f4:requested)
Hypothesis: Verify project explorer selection and hover
Result: unknown
Files: src/mapeditor/map-editor.cpp, config/gui/map-editor.json
Build: build-request-7b52eb77b1f4 generation=0
Run: 
Next: wait for build approval and publish

## Agent suggestion

### 2026-12-27T05:18:39.203Z — codex-object-selection

Build request build-request-7b52eb77b1f4 published generation 1630. Attempt game-dll-20261227T051627137354Z-911784 took 113.645 s, map-editor.cpp compile 85.755 s, link 15.223 s, seal-to-start 65.202 s. Largest measured cost was changed-source preflight/compilation; retain one-TU scope. Postmortem .dev/build-timings/game-dll-20261227T051627137354Z-911784.json. Runtime selection and hover verification pending.

## Agent suggestion

### 2026-12-27T05:21:04.437Z — codex-object-selection

Runtime proof: isolated headless run 20261227_051859 pinned generation 1630, DLL SHA 0283f58624e21d5f3f75f74339f89621b026c5fdc4bb53710c6a56f0753235a2. Client journal logs/2026-12-27/20261227_051859/client-01/events.jsonl seq 10076 hovered script attach_child_26d175de4a24cdd28835a97385ef20ce, seq 10478 selected=true count=1 for that script, seq 12642 hover key empty on exit, seq 13186 selected server service. The run was stopped after proof. Visual appearance and human acceptance remain unverified.
