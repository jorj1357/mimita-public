# Dashboard Progress First, Resource Tip Always

## Requested behavior

Show compile progress as `N/N` and a percentage before the resource tip, and
keep the resource tip visible in every queue state.

## Changes

- The progress bar now leads with resolved source units and the percentage. It
  then shows actual compiled and reused object counts so cache skips are not
  mislabeled as new compiles. Completed builds retain their final `N/N · 100%`
  progress display.
- The progress bar displays two lines: progress first, then `RESOURCE TIP`. The
  tip covers normal memory capacity, host pressure, CPU warm-up, and sampler
  failure.
- Increased the bar height to fit both lines and wrapped the text to the panel.
- Updated the dashboard contract.
- Centralized the compile-job capacity calculation so the worker and dashboard
  use the same RAM reserve, per-job allowance, one-job minimum, and ten-job cap.
- Builds now keep one compiler job running below the RAM formula's normal
  reserve. Below 512 MB free, the dashboard explicitly labels the one-job
  critical fallback. If RAM sampling fails, the worker uses one conservative
  job and the dashboard marks capacity unknown. The ten-job cap still requires
  enough RAM and CPU headroom; at the current 1,024 MB reserve and 384 MB per
  job, ten jobs start at 4,864 MB free and 11 logical CPUs, leaving one logical
  CPU free.
- Updated admission, resource-budget, and dashboard specifications. The
  normal 2 GB free-memory target remains; continuing below 512 MB can still
  exhaust system memory.

## Validation

- Active build progress at edit time reported 592/657 resolved units (5 newly
  compiled, 587 reused), confirming why `completed` and `compiled` must remain
  distinct. The active build belonged to existing shared work and was left alone.
- After reloading only the dashboard GUI, its live queue displayed `up to 7
  compile jobs (10 max)`, host CPU 83%, and 3,788 MB free at 2026-11-29
  20:18:57 UTC. The build was in code generation, so this confirms the shared
  capacity display loaded, not compiler-job selection.
- The low-memory fallback and ten-job ceiling are source changes only. No
  build was started by this task and no low-memory stress test was run, so
  worker behavior below 512 MB remains unproven.
- Specification/behavior review found the worker had blocked below one
  memory-funded job despite the admission spec's hard minimum of one. The
  implementation and specs are now aligned with the user's clarified request.
- This is Python tooling code. The concurrent build and isolated run belonged
  to another agent and were preserved. Host responsiveness under 512 MB
  remains unverified.
- Python AST parsing passed for the changed modules, and `git diff --check`
  passed on the changed files. No runtime or memory stress test was run.
- Review skill: `docs/skills/spec-behavior-review-v1.md`.
- Tracking issue: `issue-1dca0dec4cde`.
