# Infinite World movement-first presentation and high-speed generation

- Timestamp: `2026-12-09T02:27Z`
- Agent: `infinite-world-movement`
- Issue: `issue-9badc87f2ef9`
- Result: filed the user's request as a complete issue and appended source/spec findings. No source/config edits, build, test run, or runtime proof.

The existing Infinite XXITY target specifies 1,000 m/s, while this report asks for 100,000 m/s. Source inspection found that `InfiniteWorldRuntime::tick` orders grid cells by distance from the current cell and installs them through a per-frame count/time budget. The inspected path has no velocity-direction lookahead. Its `world-stream.update` event also lacks the `travel_speed_mps` and `lookahead_distance_m` fields named by the spec. This is a source/spec observation only; `evidence-watch list --json` found no running MiMITA processes.

Decision: track the combined UI and streaming goal in one issue, because the existing procedural-world spec owns both world presentation and streamed traversal. Do not begin behavior edits until the presentation intent and a 100,000 m/s event/coverage contract are explicit. The issue proposes movement-first world cards as the default UI direction and asks for measured 1,000 m/s baseline coverage before selecting a bounded predictive/near-mid-far strategy for the 100,000 m/s target.

Falsifiable check: a pinned runtime run must demonstrate player speed, generated/visible/collision-ready coverage ahead, queue behavior, server tick rate, and client frame timing at the declared traversal speed. Human review must confirm the actual mode-selection presentation.
